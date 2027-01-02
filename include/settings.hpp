#ifndef SETTINGS_HPP
#define SETTINGS_HPP

#include <SDL3/SDL.h>
#include <optional>
#include <rocket.hpp>
#include <string>
#include <unordered_map>

constexpr int MAX_VOLUME = 150;
constexpr int MIN_VOLUME = 0;

constexpr float MAX_FPS = 250.0f;
constexpr float MIN_FPS = 0.0f;

// NOLINTBEGIN(cppcoreguidelines-use-enum-class)

enum CameraDisplayMode : std::int8_t {
    DISPLAY_MODE_CONTAIN, // letterboxing or pillarboxing
    DISPLAY_MODE_COVER,   // covers the image to the display while maintaining aspect ratio, will hide content if needed
    DISPLAY_MODE_FILL,    // stretches to the display size
    DISPLAY_MODE_NONE,    // nothing is done to the image
};

enum FrameLimitType : std::int8_t {
    // limits to the cameras refresh rate
    FRAME_LIMIT_CAMERA,
    FRAME_LIMIT_CAMERA_X_1_5,
    FRAME_LIMIT_CAMERA_X_2_0,
    FRAME_LIMIT_VSYNC,
    FRAME_LIMIT_VSYNC_ADAPTIVE,
    // limits to user specified frame rate, 0 is unlimited
    FRAME_LIMIT_FPS,
    FRAME_LIMIT_NONE,
};

enum PixelFormat {
    // follows the cameras format, may not be compatible with your GPU
    PIXEL_FORMAT_CAMERA = SDL_PIXELFORMAT_UNKNOWN,
    PIXEL_FORMAT_RGB24  = SDL_PIXELFORMAT_RGB24,
};

// NOLINTEND(cppcoreguidelines-use-enum-class)

struct FrameLimitInfo {
    FrameLimitType type;
    // only available if type is FPS
    float fps;
};

const char* pixelFormatName(SDL_PixelFormat format);
const char* colorspaceName(SDL_Colorspace colorspace);

SDL_PixelFormat pixelFormatFromName(const char* name);
SDL_Colorspace colorspaceFromName(const char* name);

class Settings {
public:
    explicit Settings(const std::optional<std::string>& manualFile = std::nullopt);
    Settings(const Settings&)            = delete;
    Settings& operator=(const Settings&) = delete;

    ~Settings();

    bool canSetSelectedCamera() const;
    SDL_CameraID getSelectedCamera();
    void setSelectedCamera(SDL_CameraID camera);

    bool canSetRecordingDevice() const;
    // empty if not set
    std::string getSelectedRecordingDevice();
    void setSelectedRecordingDevice(const std::string& recordingDevice);

    bool canSetDisplayMode() const;
    CameraDisplayMode getDisplayMode();
    void setDisplayMode(CameraDisplayMode mode);

    bool canSetScaleMode() const;
    SDL_ScaleMode getScaleMode();
    void setScaleMode(SDL_ScaleMode mode);

    // display format, camera is fastest, but may have issues, defaults to RGB24
    bool canSetPixelFormat() const;
    PixelFormat getPixelFormat();
    void setPixelFormat(PixelFormat format);

    bool canSetFrameLimitType() const;
    bool canSetFrameLimitFPS() const;
    FrameLimitInfo getFrameLimitInfo();
    void setFrameLimitInfo(FrameLimitInfo info);

    bool canSetFullscreen() const;
    bool isFullscreen();
    void setFullscreen(bool fullscreen = true);

    // 0 to 150
    bool canSetVolume() const;
    int getVolume();
    void setVolume(int volume);

    // cameras preferred specs, not what the display texture uses, internal settings that user can use from changing the file
    // colorspace has higher priority than format
    // SDL_COLORSPACE_UNKNOWN is equal to unset, and will not bias the program
    bool canSetPreferredColorspace() const;
    SDL_Colorspace getPreferredColorspace();
    void setPreferredColorspace(SDL_Colorspace colorspace);

    // SDL_PIXELFORMAT_UNKNOWN is equal to unset, and will not bias the program
    bool canSetPreferredPixelFormat() const;
    SDL_PixelFormat getPreferredPixelFormat();
    void setPreferredPixelFormat(SDL_PixelFormat pixelFormat);

public:
    // NOLINTBEGIN(cppcoreguidelines-non-private-member-variables-in-classes)
    rocket::thread_safe_signal<void(SDL_CameraID)> selectedCameraChanged;
    rocket::thread_safe_signal<void(std::string)> selectedRecordingDeviceChanged;
    rocket::thread_safe_signal<void(int)> volumeChanged;
    rocket::thread_safe_signal<void(bool)> fullscreenChanged;
    rocket::thread_safe_signal<void(CameraDisplayMode)> displayModeChanged;
    rocket::thread_safe_signal<void(SDL_ScaleMode)> scaleModeChanged;
    rocket::thread_safe_signal<void(FrameLimitInfo)> frameLimitInfoChanged;
    rocket::thread_safe_signal<void(PixelFormat)> pixelFormatChanged;
    rocket::thread_safe_signal<void(SDL_Colorspace)> preferredColorspaceChanged;
    rocket::thread_safe_signal<void(SDL_PixelFormat)> preferredPixelFormatChanged;
    // NOLINTEND(cppcoreguidelines-non-private-member-variables-in-classes)

protected:
    std::optional<std::string> getValue(const std::string& key);
    // if the value was locked then false is returned
    bool setValue(const std::string& key, const std::string& value);
    bool valueLocked(const std::string& key) const;

    // same as setValue
    bool clearValue(const std::string& key);

    void loadLocked(const std::string& path);
    void load();

    void save();

private:
    // priority is given to locked, locked options can't change
    std::unordered_map<std::string, std::string> m_lockedCache;
    std::unordered_map<std::string, std::string> m_cache;
};

#endif