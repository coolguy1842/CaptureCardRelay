#ifdef ENABLE_PIPEWIRE
#include <application.hpp>
#include <exception>
#include <format>
#include <memory>
#include <string>
#include <utility>

namespace pw = pipewire;

namespace {
std::string extractName(const std::string& value) {
    const auto delim = value.find(':');
    if(delim == std::string::npos) {
        return {};
    }

    const auto start = delim + 2;
    const auto end   = value.rfind('"');

    return value.substr(start, end - start);
}

std::string getNodeName(pipewire::node& node) {
    std::string name = node.props()["node.description"];
    if(name.empty()) {
        name = node.props()["node.nick"];
    }

    if(name.empty()) {
        name = node.props()["node.name"];
    }

    return name;
}
}; // namespace

int Application::onPipewireMetadataProperty(const char* key, const pipewire::metadata_property& property) {
    if(key == nullptr) {
        return 0;
    }

    if(strcmp(key, "default.audio.sink") == 0) {
        m_pipewire.defaultSinkName = extractName(property.value);
        m_shouldUpdatePipewireLink = true;
    }

    return 0;
}

void Application::onPipewireGlobal(const pipewire::global& global) {
    // this can never really be false, but leave it here for clang-tidy
    if(!m_pipewire.registry.has_value()) {
        return;
    }

    if(global.type == pw::metadata::type) {
        auto metadata = m_pipewire.core->wait(m_pipewire.registry->bind<pw::metadata>(global.id));
        if(!metadata) {
            return;
        }

        auto props      = metadata->props();
        auto properties = metadata->properties();
        if(props["metadata.name"] != "default") {
            return;
        }

        m_pipewire.metadata        = std::move(metadata.value());
        m_pipewire.defaultSinkName = extractName(properties["default.audio.sink"].value);
    }

    if(global.type == pw::node::type) {
        auto nodeOpt = m_pipewire.core->wait(m_pipewire.registry->bind<pw::node>(global.id));

        if(!nodeOpt) {
            return;
        }

        pipewire::node node = std::move(nodeOpt.value());
        std::string name    = getNodeName(node);
        if(name.empty()) {
            name = "(null)";
        }

        auto lock = std::unique_lock(m_pipewireDeviceMutex);
        if(node.props()["media.class"] == "Audio/Sink") {
            m_pipewire.sinks.push_back({
                .name = name,
                .id   = node.id(),
                .node = std::move(node),
            });
        }
        else if(node.props()["media.class"] == "Audio/Source") {
            m_pipewire.sources.push_back({
                .name = name,
                .id   = node.id(),
                .node = std::move(node),
            });

            if(m_settings.getSelectedRecordingDevice() == name && m_pipewire.currentSource != nullptr && m_pipewire.currentSource->name != name) {
                m_shouldUpdatePipewireLink = true;
            }
        }
    }

    if(global.type == pw::port::type) {
        auto port = m_pipewire.core->wait(m_pipewire.registry->bind<pw::port>(global.id));
        if(!port) {
            return;
        }

        auto lock = std::unique_lock(m_pipewireDeviceMutex);
        m_pipewire.ports.push_back(std::move(port.value()));
    }
}

void Application::onPipewireGlobalRemoved(uint32_t id) {
    bool removed = false;

    auto lock = std::unique_lock(m_pipewireDeviceMutex);
    for(auto it = m_pipewire.sinks.begin(); it != m_pipewire.sinks.end(); it++) {
        if(it->node.id() == id) {
            m_pipewire.sinks.erase(it);
            removed = true;

            break;
        }
    }

    if(!removed) {
        for(auto it = m_pipewire.sources.begin(); it != m_pipewire.sources.end(); it++) {
            if(it->node.id() == id) {
                m_pipewire.sources.erase(it);
                removed = true;

                break;
            }
        }
    }

    if(!removed) {
        for(auto it = m_pipewire.ports.begin(); it != m_pipewire.ports.end(); it++) {
            if(it->id() == id) {
                m_pipewire.ports.erase(it);
                removed = true;

                break;
            }
        }
    }

    if(m_pipewire.currentSource != nullptr && m_pipewire.currentSource->id == id) {
        m_pipewire.currentSource   = nullptr;
        m_shouldUpdatePipewireLink = true;
    }
    else if(m_pipewire.lastSinkID == id) {
        m_shouldUpdatePipewireLink = true;
    }
}

void Application::initPipewire() {
    try {
        auto loop = pw::main_loop::create();
        if(!loop) {
            SDL_LogError(SDL_LOG_CATEGORY_ERROR, "Failed to create pipewire loop: %s", loop.error().message().c_str());
            return;
        }

        m_pipewire.loop = loop.value();

        auto context = pw::context::create(m_pipewire.loop);
        if(!context) {
            SDL_LogError(SDL_LOG_CATEGORY_ERROR, "Failed to create pipewire context: %s", context.error().message().c_str());
            cleanupPipewire();

            return;
        }

        m_pipewire.context = context.value();

        auto core = pw::core::create(m_pipewire.context);
        if(!core) {
            SDL_LogError(SDL_LOG_CATEGORY_ERROR, "Failed to create pipewire core: %s", core.error().message().c_str());
            cleanupPipewire();

            return;
        }

        m_pipewire.core = core.value();

        auto registry = pw::registry::create(m_pipewire.core);
        if(!registry) {
            SDL_LogError(SDL_LOG_CATEGORY_ERROR, "Failed to create pipewire registry: %s", registry.error().message().c_str());
            cleanupPipewire();

            return;
        }

        m_pipewire.registry         = std::move(registry.value());
        m_pipewire.registryListener = std::make_shared<pipewire::registry_listener>(m_pipewire.registry->get());
        m_pipewire.registryListener->on<pw::registry_event::global>([this](const pipewire::global& global) { this->onPipewireGlobal(global); });
        m_pipewire.registryListener->on<pw::registry_event::global_removed>([this](uint32_t id) { this->onPipewireGlobalRemoved(id); });

        m_pipewire.core->run_once();
        if(m_pipewire.defaultSinkName.empty()) {
            SDL_LogError(SDL_LOG_CATEGORY_ERROR, "Failed to get default playback device, using SDL3");
            cleanupPipewire();

            return;
        }

        if(m_pipewire.metadata) {
            m_pipewire.metadataListener = std::make_unique<pw::metadata_listener>(m_pipewire.metadata.value());
            m_pipewire.metadataListener->on<pw::metadata_event::property>([this](const char* key, const pw::metadata_property& property) { return onPipewireMetadataProperty(key, property); });

            m_pipewire.core->run_once();
        }

        const auto prev_ports = m_pipewire.ports.size();

        auto factoryProps = pw::properties::create();
        factoryProps.set("monitor.channel-volumes", "true");
        factoryProps.set("node.lock-quantum", "true");
        factoryProps.set("node.force-quantum", "32/0");

        auto virtualMic = m_pipewire.core->wait(m_pipewire.core->create(pw::null_factory{
            .type      = pw::null_factory::kind::source,
            .name      = "CaptureCardRelay",
            .positions = { "FL", "FR" },
            .props     = std::move(factoryProps),
        }));

        if(!virtualMic) {
            SDL_LogError(SDL_LOG_CATEGORY_ERROR, "Failed to create null sink");
            cleanupPipewire();

            return;
        }

        m_pipewire.virtualMic.node = std::move(virtualMic.value());
        while(m_pipewire.ports.size() == prev_ports) {
            m_pipewire.core->run_once();
        }

        const std::string virtualMicID = std::to_string(m_pipewire.virtualMic.node->id());
        for(auto it = m_pipewire.ports.begin(); it != m_pipewire.ports.end();) {
            auto& port = *it;
            auto props = port.props();

            if(props["node.id"] != virtualMicID) {
                it++;
                continue;
            }

            const auto channel = props["audio.channel"];
            const auto info    = port.info();

            switch(info.direction) {
            case pw::port_direction::input:
                if(channel == "FL") {
                    m_pipewire.virtualMic.inFL = std::move(port);
                    it                         = m_pipewire.ports.erase(it);

                    continue;
                }
                else if(channel == "FR") {
                    m_pipewire.virtualMic.inFR = std::move(port);
                    it                         = m_pipewire.ports.erase(it);

                    continue;
                }

                break;
            case pw::port_direction::output:
                if(channel == "FL") {
                    m_pipewire.virtualMic.outFL = std::move(port);
                    it                          = m_pipewire.ports.erase(it);

                    continue;
                }
                else if(channel == "FR") {
                    m_pipewire.virtualMic.outFR = std::move(port);
                    it                          = m_pipewire.ports.erase(it);

                    continue;
                }

                break;
            default: break;
            }

            it++;
        }

        if(!m_pipewire.virtualMic.inFL || !m_pipewire.virtualMic.inFR || !m_pipewire.virtualMic.outFL || !m_pipewire.virtualMic.outFR) {
            SDL_LogError(SDL_LOG_CATEGORY_ERROR, "Failed to get all virtual microphone ports, using SDL3");
            cleanupPipewire();

            return;
        }
    }
    catch(const std::exception& e) {
        SDL_LogError(SDL_LOG_CATEGORY_ERROR, "Failed to initialize pipewire, using SDL3:\n%s", e.what());
        cleanupPipewire();

        return;
    }

    m_usingPipewire            = true;
    m_shouldUpdatePipewireLink = true;
}

void Application::cleanupPipewire() {
    auto lock = std::unique_lock(m_pipewireDeviceMutex);

    try {
        // issue with cleanup unless done in this order
        m_pipewire.virtualMic = {};

        m_pipewire.metadataListener.reset();
        m_pipewire.metadata.reset();

        m_pipewire.registryListener.reset();
        m_pipewire.registry = std::nullopt;

        m_pipewire.core.reset();
        m_pipewire.context.reset();

        m_pipewire = {};
    }
    catch(const std::exception& e) {
        SDL_LogError(SDL_LOG_CATEGORY_ERROR, "Error happened while cleaning up pipewire:\n%s", e.what());
    }

    m_usingPipewire = false;
}

void Application::updatePipewireLink() {
    if(!m_usingPipewire || m_pipewire.sinks.empty() || m_pipewire.sources.empty()) {
        return;
    }

    auto lock = std::unique_lock(m_pipewireDeviceMutex);

    m_pipewire.links.clear();
    // unlock around core runs as global, or global remove might get called
    lock.unlock();
    m_pipewire.core->run_once();
    lock.lock();

    std::string sinkName = m_pipewire.sinks[0].name;
    uint32_t sinkNode    = m_pipewire.sinks[0].node.id();

    for(auto& sink : m_pipewire.sinks) {
        if(sink.node.props()["node.name"] == m_pipewire.defaultSinkName) {
            sinkName = sink.name;
            sinkNode = sink.node.id();
        }
    }

    const std::string sourceName = m_settings.getSelectedRecordingDevice();

    m_pipewire.currentSource = m_pipewire.sources.data();
    for(auto& source : m_pipewire.sources) {
        if(source.name == sourceName) {
            m_pipewire.currentSource = &source;
            break;
        }
    }

    if(m_pipewire.currentSource == nullptr) {
        return;
    }

    SDL_Log("Using Pipewire Audio");
    SDL_Log("Using sink: %s", sinkName.c_str());
    SDL_Log("Using source: %s", m_pipewire.currentSource->name.c_str());

    const auto sinkID   = std::to_string(sinkNode);
    const auto sourceID = std::to_string(m_pipewire.currentSource->node.id());

    m_pipewire.lastSinkID = sinkNode;

    for(const pw::port& port : m_pipewire.ports) {
        auto info = port.info();
        if(!info.props.contains("node.id")) {
            continue;
        }

        const auto node    = info.props["node.id"];
        const auto port_id = info.props["port.id"];

        if(port_id != "0" && port_id != "1") {
            continue;
        }

        auto factory = std::optional<pw::link_factory>{};
        if(node == sourceID && info.direction == pipewire::port_direction::output) {
            std::optional<pipewire::port>& inPort = (port_id == "0" ? m_pipewire.virtualMic.inFL : m_pipewire.virtualMic.inFR);
            if(!inPort.has_value()) {
                continue;
            }

            factory = {
                .input  = inPort->id(),
                .output = info.id,
            };
        }

        if(node == sinkID && info.direction == pipewire::port_direction::input) {
            std::optional<pipewire::port>& outPort = (port_id == "0" ? m_pipewire.virtualMic.outFL : m_pipewire.virtualMic.outFR);
            if(!outPort.has_value()) {
                continue;
            }

            factory = {
                .input  = info.id,
                .output = outPort->id(),
            };
        }

        if(!factory) {
            continue;
        }

        auto link = m_pipewire.core->wait(m_pipewire.core->create(factory.value()));
        if(!link) {
            SDL_LogError(SDL_LOG_CATEGORY_ERROR, "Failed to create link (%u -> %u): %s", factory->input, factory->output, link.error().message);
            continue;
        }

        m_pipewire.links.push_back(std::move(link.value()));
    }

    // same reasons as above
    lock.unlock();
    m_pipewire.core->wait(m_pipewire.core->sync());

    _updateVolumePipewire();
}

void Application::setRecordingDevicePipewire(const Application::PipewireDevice& device) {
    m_settings.setSelectedRecordingDevice(device.name);
    m_shouldUpdatePipewireLink = true;

    changeStatus(std::format("Recording Device: {}", device.name), std::chrono::milliseconds(1500));
}

void Application::_updateVolumePipewire() {
    auto lock = std::unique_lock(m_pipewireDeviceMutex);
    if(!m_usingPipewire || !m_pipewire.virtualMic.node.has_value()) {
        return;
    }

    const float volume = getCubicVolume();

    lock.unlock();
    const auto params = m_pipewire.core->wait(m_pipewire.virtualMic.node->params());
    lock.lock();

    for(const auto& [pod_id, pod] : params) {
        auto prop = pod.find_recursive(pipewire::spa::prop::channel_volumes);
        if(!prop) {
            continue;
        }

        auto channels      = prop->value().read<std::vector<float>>();
        auto cubic_volumes = channels | std::views::transform([volume](auto&&) { return volume; });

        prop->value().write<std::vector<float>>({ cubic_volumes.begin(), cubic_volumes.end() });
        m_pipewire.virtualMic.node->set_param(pod_id, 0, pod);

        lock.unlock();
        m_pipewire.core->wait(m_pipewire.core->sync());
        lock.lock();
    }
}

#endif