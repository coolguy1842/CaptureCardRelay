#ifdef _WIN32
#include <shlobj.h>
#include <windows.h>
#endif

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <settings.hpp>
#include <span>
#include <vector>

namespace {
const CameraDisplayMode DEFAULT_DISPLAY_MODE = DISPLAY_MODE_CONTAIN;
const SDL_ScaleMode DEFAULT_SCALE_MODE       = SDL_SCALEMODE_LINEAR;

const FrameLimitType DEFAULT_FRAME_LIMIT_TYPE = FRAME_LIMIT_CAMERA_X_1_5;
const float DEFAULT_FRAME_LIMIT_FPS           = 0.0f;

const PixelFormat DEFAULT_PIXEL_FORMAT = PIXEL_FORMAT_RGB24;

constexpr uint64_t hash(std::string_view str) {
    uint64_t hash = 0;
    for(const char& c : str) {
        hash = (hash * 131) + static_cast<uint64_t>(c);
    }

    return hash;
}

constexpr uint64_t operator""_hash(const char* str, size_t len) {
    return hash(std::string_view(str, len));
}

}; // namespace

const char* pixelFormatName(SDL_PixelFormat format) {
    switch(format) {
    case SDL_PIXELFORMAT_UNKNOWN:       return "SDL_PIXELFORMAT_UNKNOWN";
    case SDL_PIXELFORMAT_INDEX1LSB:     return "SDL_PIXELFORMAT_INDEX1LSB";
    case SDL_PIXELFORMAT_INDEX1MSB:     return "SDL_PIXELFORMAT_INDEX1MSB";
    case SDL_PIXELFORMAT_INDEX2LSB:     return "SDL_PIXELFORMAT_INDEX2LSB";
    case SDL_PIXELFORMAT_INDEX2MSB:     return "SDL_PIXELFORMAT_INDEX2MSB";
    case SDL_PIXELFORMAT_INDEX4LSB:     return "SDL_PIXELFORMAT_INDEX4LSB";
    case SDL_PIXELFORMAT_INDEX4MSB:     return "SDL_PIXELFORMAT_INDEX4MSB";
    case SDL_PIXELFORMAT_INDEX8:        return "SDL_PIXELFORMAT_INDEX8";
    case SDL_PIXELFORMAT_RGB332:        return "SDL_PIXELFORMAT_RGB332";
    case SDL_PIXELFORMAT_XRGB4444:      return "SDL_PIXELFORMAT_XRGB4444";
    case SDL_PIXELFORMAT_XBGR4444:      return "SDL_PIXELFORMAT_XBGR4444";
    case SDL_PIXELFORMAT_XRGB1555:      return "SDL_PIXELFORMAT_XRGB1555";
    case SDL_PIXELFORMAT_XBGR1555:      return "SDL_PIXELFORMAT_XBGR1555";
    case SDL_PIXELFORMAT_ARGB4444:      return "SDL_PIXELFORMAT_ARGB4444";
    case SDL_PIXELFORMAT_RGBA4444:      return "SDL_PIXELFORMAT_RGBA4444";
    case SDL_PIXELFORMAT_ABGR4444:      return "SDL_PIXELFORMAT_ABGR4444";
    case SDL_PIXELFORMAT_BGRA4444:      return "SDL_PIXELFORMAT_BGRA4444";
    case SDL_PIXELFORMAT_ARGB1555:      return "SDL_PIXELFORMAT_ARGB1555";
    case SDL_PIXELFORMAT_RGBA5551:      return "SDL_PIXELFORMAT_RGBA5551";
    case SDL_PIXELFORMAT_ABGR1555:      return "SDL_PIXELFORMAT_ABGR1555";
    case SDL_PIXELFORMAT_BGRA5551:      return "SDL_PIXELFORMAT_BGRA5551";
    case SDL_PIXELFORMAT_RGB565:        return "SDL_PIXELFORMAT_RGB565";
    case SDL_PIXELFORMAT_BGR565:        return "SDL_PIXELFORMAT_BGR565";
    case SDL_PIXELFORMAT_RGB24:         return "SDL_PIXELFORMAT_RGB24";
    case SDL_PIXELFORMAT_BGR24:         return "SDL_PIXELFORMAT_BGR24";
    case SDL_PIXELFORMAT_XRGB8888:      return "SDL_PIXELFORMAT_XRGB8888";
    case SDL_PIXELFORMAT_RGBX8888:      return "SDL_PIXELFORMAT_RGBX8888";
    case SDL_PIXELFORMAT_XBGR8888:      return "SDL_PIXELFORMAT_XBGR8888";
    case SDL_PIXELFORMAT_BGRX8888:      return "SDL_PIXELFORMAT_BGRX8888";
    case SDL_PIXELFORMAT_ARGB8888:      return "SDL_PIXELFORMAT_ARGB8888";
    case SDL_PIXELFORMAT_RGBA8888:      return "SDL_PIXELFORMAT_RGBA8888";
    case SDL_PIXELFORMAT_ABGR8888:      return "SDL_PIXELFORMAT_ABGR8888";
    case SDL_PIXELFORMAT_BGRA8888:      return "SDL_PIXELFORMAT_BGRA8888";
    case SDL_PIXELFORMAT_XRGB2101010:   return "SDL_PIXELFORMAT_XRGB2101010";
    case SDL_PIXELFORMAT_XBGR2101010:   return "SDL_PIXELFORMAT_XBGR2101010";
    case SDL_PIXELFORMAT_ARGB2101010:   return "SDL_PIXELFORMAT_ARGB2101010";
    case SDL_PIXELFORMAT_ABGR2101010:   return "SDL_PIXELFORMAT_ABGR2101010";
    case SDL_PIXELFORMAT_RGB48:         return "SDL_PIXELFORMAT_RGB48";
    case SDL_PIXELFORMAT_BGR48:         return "SDL_PIXELFORMAT_BGR48";
    case SDL_PIXELFORMAT_RGBA64:        return "SDL_PIXELFORMAT_RGBA64";
    case SDL_PIXELFORMAT_ARGB64:        return "SDL_PIXELFORMAT_ARGB64";
    case SDL_PIXELFORMAT_BGRA64:        return "SDL_PIXELFORMAT_BGRA64";
    case SDL_PIXELFORMAT_ABGR64:        return "SDL_PIXELFORMAT_ABGR64";
    case SDL_PIXELFORMAT_RGB48_FLOAT:   return "SDL_PIXELFORMAT_RGB48_FLOAT";
    case SDL_PIXELFORMAT_BGR48_FLOAT:   return "SDL_PIXELFORMAT_BGR48_FLOAT";
    case SDL_PIXELFORMAT_RGBA64_FLOAT:  return "SDL_PIXELFORMAT_RGBA64_FLOAT";
    case SDL_PIXELFORMAT_ARGB64_FLOAT:  return "SDL_PIXELFORMAT_ARGB64_FLOAT";
    case SDL_PIXELFORMAT_BGRA64_FLOAT:  return "SDL_PIXELFORMAT_BGRA64_FLOAT";
    case SDL_PIXELFORMAT_ABGR64_FLOAT:  return "SDL_PIXELFORMAT_ABGR64_FLOAT";
    case SDL_PIXELFORMAT_RGB96_FLOAT:   return "SDL_PIXELFORMAT_RGB96_FLOAT";
    case SDL_PIXELFORMAT_BGR96_FLOAT:   return "SDL_PIXELFORMAT_BGR96_FLOAT";
    case SDL_PIXELFORMAT_RGBA128_FLOAT: return "SDL_PIXELFORMAT_RGBA128_FLOAT";
    case SDL_PIXELFORMAT_ARGB128_FLOAT: return "SDL_PIXELFORMAT_ARGB128_FLOAT";
    case SDL_PIXELFORMAT_BGRA128_FLOAT: return "SDL_PIXELFORMAT_BGRA128_FLOAT";
    case SDL_PIXELFORMAT_ABGR128_FLOAT: return "SDL_PIXELFORMAT_ABGR128_FLOAT";
    case SDL_PIXELFORMAT_YV12:          return "SDL_PIXELFORMAT_YV12";
    case SDL_PIXELFORMAT_IYUV:          return "SDL_PIXELFORMAT_IYUV";
    case SDL_PIXELFORMAT_YUY2:          return "SDL_PIXELFORMAT_YUY2";
    case SDL_PIXELFORMAT_UYVY:          return "SDL_PIXELFORMAT_UYVY";
    case SDL_PIXELFORMAT_YVYU:          return "SDL_PIXELFORMAT_YVYU";
    case SDL_PIXELFORMAT_NV12:          return "SDL_PIXELFORMAT_NV12";
    case SDL_PIXELFORMAT_NV21:          return "SDL_PIXELFORMAT_NV21";
    case SDL_PIXELFORMAT_P010:          return "SDL_PIXELFORMAT_P010";
    case SDL_PIXELFORMAT_EXTERNAL_OES:  return "SDL_PIXELFORMAT_EXTERNAL_OES";
    case SDL_PIXELFORMAT_MJPG:          return "SDL_PIXELFORMAT_MJPG";
    default:                            return "SDL_PIXELFORMAT_UNKNOWN";
    }
}

const char* colorspaceName(SDL_Colorspace colorspace) {
    switch(colorspace) {
    case SDL_COLORSPACE_SRGB:           return "SDL_COLORSPACE_SRGB";
    case SDL_COLORSPACE_SRGB_LINEAR:    return "SDL_COLORSPACE_SRGB_LINEAR";
    case SDL_COLORSPACE_HDR10:          return "SDL_COLORSPACE_HDR10";
    case SDL_COLORSPACE_JPEG:           return "SDL_COLORSPACE_JPEG";
    case SDL_COLORSPACE_BT601_LIMITED:  return "SDL_COLORSPACE_BT601_LIMITED";
    case SDL_COLORSPACE_BT601_FULL:     return "SDL_COLORSPACE_BT601_FULL";
    case SDL_COLORSPACE_BT709_LIMITED:  return "SDL_COLORSPACE_BT709_LIMITED";
    case SDL_COLORSPACE_BT709_FULL:     return "SDL_COLORSPACE_BT709_FULL";
    case SDL_COLORSPACE_BT2020_LIMITED: return "SDL_COLORSPACE_BT2020_LIMITED";
    case SDL_COLORSPACE_BT2020_FULL:    return "SDL_COLORSPACE_BT2020_FULL";
    default:                            return "SDL_COLORSPACE_UNKNOWN";
    }
}

SDL_PixelFormat pixelFormatFromName(const char* name) {
    switch(hash(name)) {
    case "SDL_PIXELFORMAT_UNKNOWN"_hash:       return SDL_PIXELFORMAT_UNKNOWN;
    case "SDL_PIXELFORMAT_INDEX1LSB"_hash:     return SDL_PIXELFORMAT_INDEX1LSB;
    case "SDL_PIXELFORMAT_INDEX1MSB"_hash:     return SDL_PIXELFORMAT_INDEX1MSB;
    case "SDL_PIXELFORMAT_INDEX2LSB"_hash:     return SDL_PIXELFORMAT_INDEX2LSB;
    case "SDL_PIXELFORMAT_INDEX2MSB"_hash:     return SDL_PIXELFORMAT_INDEX2MSB;
    case "SDL_PIXELFORMAT_INDEX4LSB"_hash:     return SDL_PIXELFORMAT_INDEX4LSB;
    case "SDL_PIXELFORMAT_INDEX4MSB"_hash:     return SDL_PIXELFORMAT_INDEX4MSB;
    case "SDL_PIXELFORMAT_INDEX8"_hash:        return SDL_PIXELFORMAT_INDEX8;
    case "SDL_PIXELFORMAT_RGB332"_hash:        return SDL_PIXELFORMAT_RGB332;
    case "SDL_PIXELFORMAT_XRGB4444"_hash:      return SDL_PIXELFORMAT_XRGB4444;
    case "SDL_PIXELFORMAT_XBGR4444"_hash:      return SDL_PIXELFORMAT_XBGR4444;
    case "SDL_PIXELFORMAT_XRGB1555"_hash:      return SDL_PIXELFORMAT_XRGB1555;
    case "SDL_PIXELFORMAT_XBGR1555"_hash:      return SDL_PIXELFORMAT_XBGR1555;
    case "SDL_PIXELFORMAT_ARGB4444"_hash:      return SDL_PIXELFORMAT_ARGB4444;
    case "SDL_PIXELFORMAT_RGBA4444"_hash:      return SDL_PIXELFORMAT_RGBA4444;
    case "SDL_PIXELFORMAT_ABGR4444"_hash:      return SDL_PIXELFORMAT_ABGR4444;
    case "SDL_PIXELFORMAT_BGRA4444"_hash:      return SDL_PIXELFORMAT_BGRA4444;
    case "SDL_PIXELFORMAT_ARGB1555"_hash:      return SDL_PIXELFORMAT_ARGB1555;
    case "SDL_PIXELFORMAT_RGBA5551"_hash:      return SDL_PIXELFORMAT_RGBA5551;
    case "SDL_PIXELFORMAT_ABGR1555"_hash:      return SDL_PIXELFORMAT_ABGR1555;
    case "SDL_PIXELFORMAT_BGRA5551"_hash:      return SDL_PIXELFORMAT_BGRA5551;
    case "SDL_PIXELFORMAT_RGB565"_hash:        return SDL_PIXELFORMAT_RGB565;
    case "SDL_PIXELFORMAT_BGR565"_hash:        return SDL_PIXELFORMAT_BGR565;
    case "SDL_PIXELFORMAT_RGB24"_hash:         return SDL_PIXELFORMAT_RGB24;
    case "SDL_PIXELFORMAT_BGR24"_hash:         return SDL_PIXELFORMAT_BGR24;
    case "SDL_PIXELFORMAT_XRGB8888"_hash:      return SDL_PIXELFORMAT_XRGB8888;
    case "SDL_PIXELFORMAT_RGBX8888"_hash:      return SDL_PIXELFORMAT_RGBX8888;
    case "SDL_PIXELFORMAT_XBGR8888"_hash:      return SDL_PIXELFORMAT_XBGR8888;
    case "SDL_PIXELFORMAT_BGRX8888"_hash:      return SDL_PIXELFORMAT_BGRX8888;
    case "SDL_PIXELFORMAT_ARGB8888"_hash:      return SDL_PIXELFORMAT_ARGB8888;
    case "SDL_PIXELFORMAT_RGBA8888"_hash:      return SDL_PIXELFORMAT_RGBA8888;
    case "SDL_PIXELFORMAT_ABGR8888"_hash:      return SDL_PIXELFORMAT_ABGR8888;
    case "SDL_PIXELFORMAT_BGRA8888"_hash:      return SDL_PIXELFORMAT_BGRA8888;
    case "SDL_PIXELFORMAT_XRGB2101010"_hash:   return SDL_PIXELFORMAT_XRGB2101010;
    case "SDL_PIXELFORMAT_XBGR2101010"_hash:   return SDL_PIXELFORMAT_XBGR2101010;
    case "SDL_PIXELFORMAT_ARGB2101010"_hash:   return SDL_PIXELFORMAT_ARGB2101010;
    case "SDL_PIXELFORMAT_ABGR2101010"_hash:   return SDL_PIXELFORMAT_ABGR2101010;
    case "SDL_PIXELFORMAT_RGB48"_hash:         return SDL_PIXELFORMAT_RGB48;
    case "SDL_PIXELFORMAT_BGR48"_hash:         return SDL_PIXELFORMAT_BGR48;
    case "SDL_PIXELFORMAT_RGBA64"_hash:        return SDL_PIXELFORMAT_RGBA64;
    case "SDL_PIXELFORMAT_ARGB64"_hash:        return SDL_PIXELFORMAT_ARGB64;
    case "SDL_PIXELFORMAT_BGRA64"_hash:        return SDL_PIXELFORMAT_BGRA64;
    case "SDL_PIXELFORMAT_ABGR64"_hash:        return SDL_PIXELFORMAT_ABGR64;
    case "SDL_PIXELFORMAT_RGB48_FLOAT"_hash:   return SDL_PIXELFORMAT_RGB48_FLOAT;
    case "SDL_PIXELFORMAT_BGR48_FLOAT"_hash:   return SDL_PIXELFORMAT_BGR48_FLOAT;
    case "SDL_PIXELFORMAT_RGBA64_FLOAT"_hash:  return SDL_PIXELFORMAT_RGBA64_FLOAT;
    case "SDL_PIXELFORMAT_ARGB64_FLOAT"_hash:  return SDL_PIXELFORMAT_ARGB64_FLOAT;
    case "SDL_PIXELFORMAT_BGRA64_FLOAT"_hash:  return SDL_PIXELFORMAT_BGRA64_FLOAT;
    case "SDL_PIXELFORMAT_ABGR64_FLOAT"_hash:  return SDL_PIXELFORMAT_ABGR64_FLOAT;
    case "SDL_PIXELFORMAT_RGB96_FLOAT"_hash:   return SDL_PIXELFORMAT_RGB96_FLOAT;
    case "SDL_PIXELFORMAT_BGR96_FLOAT"_hash:   return SDL_PIXELFORMAT_BGR96_FLOAT;
    case "SDL_PIXELFORMAT_RGBA128_FLOAT"_hash: return SDL_PIXELFORMAT_RGBA128_FLOAT;
    case "SDL_PIXELFORMAT_ARGB128_FLOAT"_hash: return SDL_PIXELFORMAT_ARGB128_FLOAT;
    case "SDL_PIXELFORMAT_BGRA128_FLOAT"_hash: return SDL_PIXELFORMAT_BGRA128_FLOAT;
    case "SDL_PIXELFORMAT_ABGR128_FLOAT"_hash: return SDL_PIXELFORMAT_ABGR128_FLOAT;
    case "SDL_PIXELFORMAT_YV12"_hash:          return SDL_PIXELFORMAT_YV12;
    case "SDL_PIXELFORMAT_IYUV"_hash:          return SDL_PIXELFORMAT_IYUV;
    case "SDL_PIXELFORMAT_YUY2"_hash:          return SDL_PIXELFORMAT_YUY2;
    case "SDL_PIXELFORMAT_UYVY"_hash:          return SDL_PIXELFORMAT_UYVY;
    case "SDL_PIXELFORMAT_YVYU"_hash:          return SDL_PIXELFORMAT_YVYU;
    case "SDL_PIXELFORMAT_NV12"_hash:          return SDL_PIXELFORMAT_NV12;
    case "SDL_PIXELFORMAT_NV21"_hash:          return SDL_PIXELFORMAT_NV21;
    case "SDL_PIXELFORMAT_P010"_hash:          return SDL_PIXELFORMAT_P010;
    case "SDL_PIXELFORMAT_EXTERNAL_OES"_hash:  return SDL_PIXELFORMAT_EXTERNAL_OES;
    case "SDL_PIXELFORMAT_MJPG"_hash:          return SDL_PIXELFORMAT_MJPG;
    default:                                   return SDL_PIXELFORMAT_UNKNOWN;
    }
}

SDL_Colorspace colorspaceFromName(const char* name) {
    switch(hash(name)) {
    case "SDL_COLORSPACE_SRGB"_hash:           return SDL_COLORSPACE_SRGB;
    case "SDL_COLORSPACE_SRGB_LINEAR"_hash:    return SDL_COLORSPACE_SRGB_LINEAR;
    case "SDL_COLORSPACE_HDR10"_hash:          return SDL_COLORSPACE_HDR10;
    case "SDL_COLORSPACE_JPEG"_hash:           return SDL_COLORSPACE_JPEG;
    case "SDL_COLORSPACE_BT601_LIMITED"_hash:  return SDL_COLORSPACE_BT601_LIMITED;
    case "SDL_COLORSPACE_BT601_FULL"_hash:     return SDL_COLORSPACE_BT601_FULL;
    case "SDL_COLORSPACE_BT709_LIMITED"_hash:  return SDL_COLORSPACE_BT709_LIMITED;
    case "SDL_COLORSPACE_BT709_FULL"_hash:     return SDL_COLORSPACE_BT709_FULL;
    case "SDL_COLORSPACE_BT2020_LIMITED"_hash: return SDL_COLORSPACE_BT2020_LIMITED;
    case "SDL_COLORSPACE_BT2020_FULL"_hash:    return SDL_COLORSPACE_BT2020_FULL;
    default:                                   return SDL_COLORSPACE_UNKNOWN;
    }
}

namespace {
std::string getSettingsPath() {
    std::string configPath;

#ifdef __EMSCRIPTEN__
    return "";
#endif

#ifdef _WIN32
    // https://stackoverflow.com/a/62314965
    PWSTR tmpPath;
    HRESULT ret = SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &tmpPath);

    if(ret != S_OK) {
        CoTaskMemFree(tmpPath);
        SDL_LogError(SDL_LOG_CATEGORY_ERROR, "Couldn't get AppData directory.");

        exit(1);
    }

    // https://stackoverflow.com/a/3999597
    size_t tmpPathSize = wcslen(tmpPath);

    int pathSize = WideCharToMultiByte(CP_UTF8, 0, tmpPath, (int)tmpPathSize, nullptr, 0, nullptr, nullptr);
    configPath   = std::string(static_cast<size_t>(pathSize), 0);

    WideCharToMultiByte(CP_UTF8, 0, tmpPath, (int)tmpPathSize, configPath.data(), pathSize, nullptr, nullptr);
    CoTaskMemFree(tmpPath);
#else
    const char* xdgHome = std::getenv("XDG_CONFIG_HOME");
    const char* home    = std::getenv("HOME");

    if(xdgHome != nullptr) {
        configPath = xdgHome;
    }
    else if(home != nullptr) {
        configPath = std::string(home) + "/.config";
    }
    else {
        SDL_LogError(SDL_LOG_CATEGORY_ERROR, "Couldn't get home config directory.");

        exit(1);
    }
#endif

    configPath += "/CaptureCardRelay";
    if(!std::filesystem::exists(configPath)) {
        if(!std::filesystem::create_directory(configPath)) {
            SDL_Log("Failed to create config directory: %s", configPath.c_str());

            exit(1);
        }
    }

    configPath += "/settings";
    return configPath;
}
}; // namespace

Settings::~Settings() { save(); }
Settings::Settings(const std::optional<std::string>& manualFile) {
    if(manualFile.has_value()) {
        loadLocked(manualFile.value());
    }

    load();
}

bool Settings::canSetSelectedCamera() const {
    static const bool canSet = !valueLocked("camera");
    return canSet;
}

SDL_CameraID Settings::getSelectedCamera() {
    std::vector<SDL_CameraID> cameras;

    {
        int cameraCount          = 0;
        SDL_CameraID* camerasRaw = SDL_GetCameras(&cameraCount);

        auto camerasSpan = std::span(camerasRaw, static_cast<size_t>(cameraCount));
        cameras.assign(camerasSpan.begin(), camerasSpan.end());

        SDL_free(camerasRaw);
    }

    if(cameras.empty()) {
        return 0;
    }

    std::optional<std::string> selectedName = getValue("camera");
    if(!selectedName.has_value()) {
        return cameras.front();
    }

    for(const SDL_CameraID& camera : cameras) {
        const char* name = SDL_GetCameraName(camera);
        if(name != nullptr && selectedName.value() == name) {
            return camera;
        }
    }

    return cameras.front();
}

void Settings::setSelectedCamera(SDL_CameraID camera) {
    if(camera == 0) {
        if(clearValue("camera")) {
            selectedCameraChanged(camera);
        }

        return;
    }

    const char* name = SDL_GetCameraName(camera);
    if(name == nullptr) {
        if(clearValue("camera")) {
            selectedCameraChanged(camera);
        }

        return;
    }

    if(setValue("camera", name)) {
        selectedCameraChanged(camera);
    }
}

bool Settings::canSetRecordingDevice() const {
    static const bool canSet = !valueLocked("recordingDevice");
    return canSet;
}

std::string Settings::getSelectedRecordingDevice() {
    return getValue("recordingDevice").value_or("");
}

void Settings::setSelectedRecordingDevice(const std::string& recordingDevice) {
    if(setValue("recordingDevice", recordingDevice)) {
        selectedRecordingDeviceChanged(recordingDevice);
    }
}

bool Settings::canSetDisplayMode() const {
    static const bool canSet = !valueLocked("displayMode");
    return canSet;
}

CameraDisplayMode Settings::getDisplayMode() {
    char* end = nullptr;

    const std::string str = getValue("displayMode").value_or(std::to_string(DEFAULT_DISPLAY_MODE));
    long mode             = std::strtol(str.c_str(), &end, 10);

    if(end == str.c_str()) {
        mode = DEFAULT_DISPLAY_MODE;
    }

    switch(mode) {
    case DISPLAY_MODE_CONTAIN:
    case DISPLAY_MODE_COVER:
    case DISPLAY_MODE_FILL:
    case DISPLAY_MODE_NONE:
        return static_cast<CameraDisplayMode>(mode);
    default:
        setDisplayMode(DEFAULT_DISPLAY_MODE);
        return DEFAULT_DISPLAY_MODE;
    }
}

void Settings::setDisplayMode(CameraDisplayMode mode) {
    if(setValue("displayMode", std::to_string(mode))) {
        displayModeChanged(mode);
    }
}

bool Settings::canSetScaleMode() const {
    static const bool canSet = !valueLocked("scaleMode");
    return canSet;
}

SDL_ScaleMode Settings::getScaleMode() {
    char* end = nullptr;

    const std::string str = getValue("scaleMode").value_or(std::to_string(DEFAULT_SCALE_MODE));
    long mode             = std::strtol(str.c_str(), &end, 10);

    if(end == str.c_str()) {
        mode = DEFAULT_SCALE_MODE;
    }

    switch(mode) {
    case SDL_SCALEMODE_NEAREST:
    case SDL_SCALEMODE_LINEAR:
    case SDL_SCALEMODE_PIXELART:
        return static_cast<SDL_ScaleMode>(mode);
    default:
        setScaleMode(DEFAULT_SCALE_MODE);
        return DEFAULT_SCALE_MODE;
    }
}

void Settings::setScaleMode(SDL_ScaleMode mode) {
    if(setValue("scaleMode", std::to_string(mode))) {
        scaleModeChanged(mode);
    }
}

bool Settings::canSetPixelFormat() const {
    static const bool canSet = !valueLocked("pixelFormat");
    return canSet;
}

PixelFormat Settings::getPixelFormat() {
    char* end = nullptr;

    const std::string str = getValue("pixelFormat").value_or(std::to_string(DEFAULT_PIXEL_FORMAT));
    long format           = std::strtol(str.c_str(), &end, 10);

    if(end == str.c_str()) {
        format = DEFAULT_PIXEL_FORMAT;
    }

    switch(format) {
    case PIXEL_FORMAT_CAMERA:
    case PIXEL_FORMAT_RGB24:
        return static_cast<PixelFormat>(format);
    default:
        setPixelFormat(DEFAULT_PIXEL_FORMAT);
        return DEFAULT_PIXEL_FORMAT;
    }
}

void Settings::setPixelFormat(PixelFormat format) {
    if(setValue("pixelFormat", std::to_string(format))) {
        pixelFormatChanged(format);
    }
}

bool Settings::canSetFrameLimitType() const {
    static const bool canSet = !valueLocked("frameLimitType");
    return canSet;
}

bool Settings::canSetFrameLimitFPS() const {
    static const bool canSet = !valueLocked("frameLimitFPS");
    return canSet;
}

FrameLimitInfo Settings::getFrameLimitInfo() {
    FrameLimitInfo info = { .type = DEFAULT_FRAME_LIMIT_TYPE, .fps = DEFAULT_FRAME_LIMIT_FPS };

    char* end = nullptr;

    std::string str = getValue("frameLimitType").value_or(std::to_string(DEFAULT_FRAME_LIMIT_TYPE));
    long type       = std::strtol(str.c_str(), &end, 10);

    if(end == str.c_str()) {
        type = DEFAULT_FRAME_LIMIT_TYPE;
    }

    switch(type) {
    case FRAME_LIMIT_CAMERA:         info.type = FRAME_LIMIT_CAMERA; break;
    case FRAME_LIMIT_CAMERA_X_1_5:   info.type = FRAME_LIMIT_CAMERA_X_1_5; break;
    case FRAME_LIMIT_CAMERA_X_2_0:   info.type = FRAME_LIMIT_CAMERA_X_2_0; break;
    case FRAME_LIMIT_VSYNC:          info.type = FRAME_LIMIT_VSYNC; break;
    case FRAME_LIMIT_VSYNC_ADAPTIVE: info.type = FRAME_LIMIT_VSYNC_ADAPTIVE; break;
    case FRAME_LIMIT_FPS:            info.type = FRAME_LIMIT_FPS; break;
    case FRAME_LIMIT_NONE:           info.type = FRAME_LIMIT_NONE; break;
    default:                         info.type = DEFAULT_FRAME_LIMIT_TYPE; break;
    }

    str       = getValue("frameLimitFPS").value_or(std::to_string(DEFAULT_FRAME_LIMIT_FPS));
    float fps = std::strtof(str.c_str(), &end);

    if(end == str.c_str()) {
        fps = DEFAULT_FRAME_LIMIT_FPS;
    }

    info.fps = std::clamp(fps, MIN_FPS, MAX_FPS);
    return info;
}

void Settings::setFrameLimitInfo(FrameLimitInfo info) {
    // use bitwise or to make both get evaluated
    if(
        (static_cast<int>(setValue("frameLimitType", std::to_string(info.type))) |
         static_cast<int>(setValue("frameLimitFPS", std::to_string(info.fps)))) != 0
    ) {
        frameLimitInfoChanged(getFrameLimitInfo());
    }
}

bool Settings::canSetFullscreen() const {
    static const bool canSet = !valueLocked("fullscreen");
    return canSet;
}

bool Settings::isFullscreen() { return getValue("fullscreen").value_or("false") == "true"; }
void Settings::setFullscreen(bool fullscreen) {
    if(setValue("fullscreen", fullscreen ? "true" : "false")) {
        fullscreenChanged(fullscreen);
    }
}

namespace {
int clampVolume(int volume) { return std::max(MIN_VOLUME, std::min(MAX_VOLUME, volume)); }
}; // namespace

bool Settings::canSetVolume() const {
    static const bool canSet = !valueLocked("volume");
    return canSet;
}

int Settings::getVolume() {
    char* end = nullptr;

    std::string str = getValue("volume").value_or("100");
    long volume     = std::strtol(str.c_str(), &end, 10);

    if(end == str.c_str()) {
        volume = 100;
    }

    return clampVolume(static_cast<int>(volume));
}

void Settings::setVolume(int volume) {
    volume = clampVolume(volume);

    if(setValue("volume", std::to_string(volume))) {
        volumeChanged(volume);
    }
}

bool Settings::canSetPreferredColorspace() const {
    static const bool canSet = !valueLocked("preferredColorspace");
    return canSet;
}

SDL_Colorspace Settings::getPreferredColorspace() { return colorspaceFromName(getValue("preferredColorspace").value_or(colorspaceName(SDL_COLORSPACE_UNKNOWN)).c_str()); }
void Settings::setPreferredColorspace(SDL_Colorspace colorspace) {
    if(setValue("preferredColorspace", colorspaceName(colorspace))) {
        preferredColorspaceChanged(colorspace);
    }
}

bool Settings::canSetPreferredPixelFormat() const {
    static const bool canSet = !valueLocked("preferredPixelFormat");
    return canSet;
}

SDL_PixelFormat Settings::getPreferredPixelFormat() { return pixelFormatFromName(getValue("preferredPixelFormat").value_or(pixelFormatName(SDL_PIXELFORMAT_UNKNOWN)).c_str()); }
void Settings::setPreferredPixelFormat(SDL_PixelFormat pixelFormat) {
    if(setValue("preferredPixelFormat", pixelFormatName(pixelFormat))) {
        preferredPixelFormatChanged(pixelFormat);
    }
}

std::optional<std::string> Settings::getValue(const std::string& key) {
    const auto lockedIt = m_lockedCache.find(key);
    if(lockedIt != m_lockedCache.end()) {
        return lockedIt->second;
    }

    const auto regularIt = m_cache.find(key);
    if(regularIt != m_cache.end()) {
        return regularIt->second;
    }

    return std::nullopt;
}

bool Settings::setValue(const std::string& key, const std::string& value) {
    if(valueLocked(key)) {
        return false;
    }

    auto it = m_cache.find(key);
    if(it == m_cache.end() || it->second != value) {
        m_cache[key] = value;
        save();
    }

    return true;
}

bool Settings::valueLocked(const std::string& key) const {
    return m_lockedCache.contains(key);
}

bool Settings::clearValue(const std::string& key) {
    if(valueLocked(key)) {
        return false;
    }

    auto it = m_cache.find(key);
    if(it != m_cache.end()) {
        m_cache.erase(it);
        save();
    }

    return true;
}

namespace {
void _load(std::unordered_map<std::string, std::string>& cache, const std::string& path) {
#ifdef __EMSCRIPTEN__
    return;
#endif

    std::ifstream file(path);
    if(!file.is_open()) {
        return;
    }

    for(std::string line; std::getline(file, line);) {
        const size_t pos = line.find_first_of(':');
        if(pos == std::string::npos) {
            continue;
        }

        const std::string key   = line.substr(0, pos);
        const std::string value = line.substr(pos + 1);
        cache[key]              = value;
    }
}
}; // namespace

void Settings::loadLocked(const std::string& path) { _load(m_lockedCache, path); }
void Settings::load() { _load(m_cache, getSettingsPath()); }

void Settings::save() {
#ifdef __EMSCRIPTEN__
    return;
#endif

    std::ofstream file(getSettingsPath(), std::ios_base::out | std::ios_base::trunc);

    for(const auto& pair : m_cache) {
        file << pair.first + ":" + pair.second + "\n";
    }

    file.close();
}