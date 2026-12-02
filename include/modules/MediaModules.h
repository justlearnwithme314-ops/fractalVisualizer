// MediaModules.h - Media sources: ImageFile, ImageFolder, JpegFolder,
// VideoFile, VideoFolder, VideoStream, VideoCapture, VideoCaptureDS

#pragma once

#include "modules/Module.h"

#include <atomic>
#include <condition_variable>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace Fractal {

class YouTubeStream;

// "Scale" parameter: how a picture is placed in the frame
enum class FitMode { FitHeight = 0, FitWidth, FitInside, Fill, Stretch, Original };
const std::vector<std::string>& fitModeLabels();

// Draw a texture of size (tw, th) into the bound target (w x h).
// crop = fraction cut from every edge of the source (0..0.5).
void drawFitted(Renderer* renderer, uint32_t tex, int tw, int th, int w, int h, FitMode mode,
                bool flipY, float crop = 0.0f, bool deinterlace = false, bool flipVertical = false,
                float opacity = 1.0f);

// Common helpers for media modules
class MediaModule : public Module {
public:
    MediaModule(const std::string& name, const std::string& description);
protected:
    // True on the first frame after the scene clock restarted (Scene Start options)
    bool sceneRestarted();
    FitMode scaleMode();
    void addScaleParam() { addEnum("Scale", 0, fitModeLabels()); }
private:
    float m_lastSceneTime = -1.0f;
};

// ---------------------------------------------------------------------------
// Images
// ---------------------------------------------------------------------------

class ImageFileModule : public MediaModule {
public:
    explicit ImageFileModule(const std::string& path = "");
    void render(Renderer* renderer, float time) override;
private:
    std::string m_loadedPath;
    uint32_t m_tex = 0;
    int m_texW = 0, m_texH = 0;
};

// ImageFolder: shows the image at Index (link Index to audio/LFO to animate).
// JpegFolder: image sequence player (Play at FPS, or show Index).
class ImageFolderModule : public MediaModule {
public:
    ImageFolderModule(bool jpegSequence, const std::string& folder = "");
    ~ImageFolderModule() override;
    void render(Renderer* renderer, float time) override;
    void shutdown() override;
private:
    void scanFolder();
    void clearCache();
    void requestLoad(int index);
    void loaderThread();
    int wantedIndex(float dt);

    bool m_sequence;
    std::string m_scannedFolder;
    std::vector<std::string> m_files;
    float m_playClock = 0.0f;
    int m_current = -1;
    int m_requested = -1;

    uint32_t m_tex = 0;           // current (uncached mode)
    int m_texW = 0, m_texH = 0;
    struct CachedImage { uint32_t tex = 0; int w = 0, h = 0; };
    std::map<int, CachedImage> m_cache;   // Cache mode: every image stays on the GPU

    std::thread m_thread;
    std::mutex m_mutex;
    std::condition_variable m_cv;
    bool m_quit = false;
    int m_wanted = -1;
    int m_readyIndex = -1;
    std::vector<uint8_t> m_readyPixels;
    int m_readyW = 0, m_readyH = 0;
};

// ---------------------------------------------------------------------------
// Video (requires FFmpeg; modules show a status message otherwise)
// ---------------------------------------------------------------------------

class VideoModuleBase : public MediaModule {
public:
    VideoModuleBase(const std::string& name, const std::string& description);
    ~VideoModuleBase() override;
    void shutdown() override;
    std::string getStatus() const;
    static bool isAvailable();

protected:
    void startOpen(const std::string& label, std::function<bool(YouTubeStream&)> opener);
    void closePlayer();
    void drawPlayer(Renderer* renderer, bool flip = false, bool deinterlace = false);
    void setStatus(const std::string& s);
    bool isOpening() const { return m_opening.load(); }
    YouTubeStream* player() { return m_player.get(); }
    bool playerReady() const;

private:
    void joinOpenThread();
    std::unique_ptr<YouTubeStream> m_player;
    std::thread m_openThread;
    std::atomic<bool> m_opening{false};
    mutable std::mutex m_statusMutex;
    std::string m_status;
};

class VideoFileModule : public VideoModuleBase {
public:
    explicit VideoFileModule(const std::string& path = "");
    void render(Renderer* renderer, float time) override;
private:
    std::string m_openedPath;
};

class VideoFolderModule : public VideoModuleBase {
public:
    explicit VideoFolderModule(const std::string& folder = "");
    void render(Renderer* renderer, float time) override;
private:
    void play(int index);
    std::string m_scannedFolder;
    std::vector<std::string> m_files;
    int m_playing = -1;
    std::map<int, double> m_resumePositions;
};

class StreamModule : public VideoModuleBase {
public:
    explicit StreamModule(const std::string& url = "", const std::string& name = "VideoStream");
    void render(Renderer* renderer, float time) override;
    void open(const std::string& url);
private:
    std::string m_openedUrl;
    bool m_paused = false;
};

class VideoCaptureModule : public VideoModuleBase {
public:
    VideoCaptureModule(bool directShow, const std::string& device = "");
    void render(Renderer* renderer, float time) override;
private:
    void refreshDevices();
    bool m_directShow;
    std::string m_openedKey;
    int m_stopGeneration = 0;
    bool m_stopped = false;
    static std::atomic<int> s_stopAll;
};

} // namespace Fractal
