// MediaModules.cpp - Image / image-sequence / video / stream / capture sources

#include "modules/MediaModules.h"
#include "core/GL.h"
#include "core/Platform.h"
#include "core/RenderTarget.h"
#include "core/Renderer.h"
#include "core/Scene.h"
#include "core/TextureManager.h"

#ifdef FRACTAL_HAS_FFMPEG
#include "video/YouTubeStream.h"
#endif

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <random>

namespace fs = std::filesystem;

namespace Fractal {

static const char* kImageFilter = "Images|*.png;*.jpg;*.jpeg;*.bmp;*.tga;*.gif;*.psd;*.hdr|All files|*.*";
static const char* kVideoFilter = "Videos|*.mp4;*.mov;*.mkv;*.avi;*.webm;*.m4v;*.wmv;*.mpg;*.mpeg;*.flv|All files|*.*";
static const std::vector<std::string> kImageExts = {".png", ".jpg", ".jpeg", ".bmp", ".tga", ".gif", ".psd", ".hdr"};
static const std::vector<std::string> kJpegExts = {".jpg", ".jpeg"};
static const std::vector<std::string> kVideoExts = {".mp4", ".mov", ".mkv", ".avi", ".webm", ".m4v", ".wmv", ".mpg", ".mpeg", ".flv"};

const std::vector<std::string>& fitModeLabels() {
    static const std::vector<std::string> labels = {"Fit Height", "Fit Width", "Fit Inside", "Fill", "Stretch", "Original"};
    return labels;
}

void drawFitted(Renderer* renderer, uint32_t tex, int tw, int th, int w, int h, FitMode mode,
                bool flipY, float crop, bool deinterlace, bool flipVertical, float opacity) {
    if (!tex || tw <= 0 || th <= 0) return;
    crop = std::clamp(crop, 0.0f, 0.49f);
    const float cw = tw * (1.0f - 2.0f * crop), ch = th * (1.0f - 2.0f * crop);
    const float ta = cw / ch, oa = float(w) / float(h);
    float dw = float(w), dh = float(h);
    switch (mode) {
        case FitMode::FitHeight: dh = float(h); dw = dh * ta; break;
        case FitMode::FitWidth:  dw = float(w); dh = dw / ta; break;
        case FitMode::FitInside: if (ta > oa) { dw = float(w); dh = dw / ta; } else { dh = float(h); dw = dh * ta; } break;
        case FitMode::Fill:      if (ta < oa) { dw = float(w); dh = dw / ta; } else { dh = float(h); dw = dh * ta; } break;
        case FitMode::Stretch:   break;
        case FitMode::Original:  dw = cw; dh = ch; break;
    }
    const int x = int(std::lround((w - dw) * 0.5f)), y = int(std::lround((h - dh) * 0.5f));
    renderer->setNextBlitRegion(crop, crop, 1.0f - crop, 1.0f - crop);
    renderer->setNextBlitDeinterlace(deinterlace);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    renderer->drawTexture(tex, x, y, int(std::lround(dw)), int(std::lround(dh)), flipY != flipVertical, true, opacity);
    glDisable(GL_BLEND);
    glViewport(0, 0, w, h);
}

static void clearOutput(RenderTarget* rt) {
    rt->bind();
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
}

// ===========================================================================
// MediaModule
// ===========================================================================

MediaModule::MediaModule(const std::string& name, const std::string& description)
    : Module(name, ModuleCategory::Media)
{
    m_description = description;
}

bool MediaModule::sceneRestarted() {
    if (!m_context.scene) return false;
    float t = m_context.scene->getSceneTime();
    bool restarted = m_lastSceneTime >= 0.0f && t + 0.05f < m_lastSceneTime;
    m_lastSceneTime = t;
    return restarted;
}

FitMode MediaModule::scaleMode() {
    return FitMode(std::clamp(getInt("Scale"), 0, int(fitModeLabels().size()) - 1));
}

// ===========================================================================
// ImageFile
// ===========================================================================

ImageFileModule::ImageFileModule(const std::string& path)
    : MediaModule("ImageFile", "Still image (png, jpg, bmp, tga, gif, psd, hdr)")
{
    addFile("File", kImageFilter).stringValue = path;
    addEvent("Reload");
    addScaleParam();
}

void ImageFileModule::render(Renderer* renderer, float) {
    if (!m_outputTarget) return;
    const std::string& path = getString("File");
    if (path != m_loadedPath || getBool("Reload")) {
        if (!m_loadedPath.empty()) TextureManager::getInstance().unloadTexture(m_loadedPath);
        m_loadedPath = path;
        m_tex = path.empty() ? 0 : TextureManager::getInstance().loadTexture(path, &m_texW, &m_texH);
    }
    resetEvents();
    clearOutput(m_outputTarget.get());
    drawFitted(renderer, m_tex, m_texW, m_texH, m_outputTarget->getWidth(), m_outputTarget->getHeight(), scaleMode(), false);
    RenderTarget::unbind();
}

// ===========================================================================
// ImageFolder / JpegFolder
// ===========================================================================

ImageFolderModule::ImageFolderModule(bool jpegSequence, const std::string& folder)
    : MediaModule(jpegSequence ? "JpegFolder" : "ImageFolder",
                  jpegSequence ? "Play a folder of JPEG frames" : "Show the image at Index from a folder")
    , m_sequence(jpegSequence)
{
    addFolder("Folder").stringValue = folder;
    addEvent("Reload");
    addBool("Cache", false);
    addScaleParam();
    addInt("Index", 0, 0, 100000);
    if (jpegSequence) {
        addBool("Play", false);
        addFloat("FPS", 30.0f, 0.1f, 120.0f);
        addBool("Scene Start", true);
    }
    addBool("Looping", true);
    m_thread = std::thread(&ImageFolderModule::loaderThread, this);
}

ImageFolderModule::~ImageFolderModule() {
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_quit = true;
    }
    m_cv.notify_all();
    if (m_thread.joinable()) m_thread.join();
}

void ImageFolderModule::clearCache() {
    auto& tm = TextureManager::getInstance();
    for (auto& kv : m_cache) tm.deleteTexture(kv.second.tex);
    m_cache.clear();
    if (m_tex) tm.deleteTexture(m_tex);
    m_tex = 0;
}

void ImageFolderModule::shutdown() {
    clearCache();
    Module::shutdown();
}

void ImageFolderModule::scanFolder() {
    m_scannedFolder = getString("Folder");
    m_files = Platform::listFiles(m_scannedFolder, m_sequence ? kJpegExts : kImageExts);
    m_current = -1;
    m_requested = -1;
    m_playClock = 0.0f;
    if (auto* p = getParameter("Index")) p->maxValue = float(std::max<size_t>(1, m_files.size()) - 1);
}

void ImageFolderModule::requestLoad(int index) {
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_wanted = index;
    }
    m_requested = index;
    m_cv.notify_one();
}

void ImageFolderModule::loaderThread() {
    for (;;) {
        int want;
        std::string path;
        {
            std::unique_lock<std::mutex> lock(m_mutex);
            m_cv.wait(lock, [this] { return m_quit || m_wanted >= 0; });
            if (m_quit) return;
            want = m_wanted;
            m_wanted = -1;
            if (want >= int(m_files.size())) continue;
            path = m_files[want];
        }
        std::vector<uint8_t> px;
        int w = 0, h = 0;
        if (TextureManager::loadImageRGBA(path, px, w, h)) {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_readyPixels = std::move(px);
            m_readyW = w;
            m_readyH = h;
            m_readyIndex = want;
        }
    }
}

int ImageFolderModule::wantedIndex(float dt) {
    const int n = int(m_files.size());
    const bool looping = getBool("Looping");
    auto wrap = [&](int i) { return looping ? ((i % n) + n) % n : std::clamp(i, 0, n - 1); };
    if (m_sequence) {
        const bool play = getBool("Play");
        if (auto* p = getParameter("FPS")) p->disabled = !play;
        if (auto* p = getParameter("Scene Start")) p->disabled = !play;
        if (!play) { m_playClock = 0.0f; return wrap(getInt("Index")); }
        if (sceneRestarted() && getBool("Scene Start")) m_playClock = 0.0f;
        m_playClock += dt * getFloat("FPS");
        int frame = getInt("Index") + int(m_playClock);
        if (!looping && frame >= n) frame = n - 1;
        return wrap(frame);
    }
    return wrap(getInt("Index"));
}

void ImageFolderModule::render(Renderer* renderer, float) {
    if (!m_outputTarget) return;
    if (getString("Folder") != m_scannedFolder || getBool("Reload")) {
        std::lock_guard<std::mutex> lock(m_mutex);
        clearCache();
        scanFolder();
    }
    resetEvents();
    if (!getBool("Cache") && !m_cache.empty()) clearCache();

    const int n = int(m_files.size());
    int target = n > 0 ? wantedIndex(renderer->getDeltaTime()) : -1;
    const bool cache = getBool("Cache");
    if (target >= 0 && target != m_current) {
        auto it = m_cache.find(target);
        if (cache && it != m_cache.end()) {
            m_current = target;
        } else if (target != m_requested) {
            requestLoad(target);
        }
    }

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_readyIndex >= 0) {
            auto& tm = TextureManager::getInstance();
            uint32_t tex = tm.createTexture(m_readyW, m_readyH, m_readyPixels.data(), true);
            if (cache) {
                m_cache[m_readyIndex] = {tex, m_readyW, m_readyH};
            } else {
                if (m_tex) tm.deleteTexture(m_tex);
                m_tex = tex;
                m_texW = m_readyW;
                m_texH = m_readyH;
            }
            m_current = m_readyIndex;
            m_readyIndex = -1;
        }
    }

    uint32_t tex = m_tex;
    int tw = m_texW, th = m_texH;
    if (cache) {
        auto it = m_cache.find(m_current);
        if (it != m_cache.end()) { tex = it->second.tex; tw = it->second.w; th = it->second.h; }
    }
    clearOutput(m_outputTarget.get());
    drawFitted(renderer, tex, tw, th, m_outputTarget->getWidth(), m_outputTarget->getHeight(), scaleMode(), false);
    RenderTarget::unbind();
}

// ===========================================================================
// Video base
// ===========================================================================

VideoModuleBase::VideoModuleBase(const std::string& name, const std::string& description)
    : MediaModule(name, description)
{
#ifdef FRACTAL_HAS_FFMPEG
    m_player = std::make_unique<YouTubeStream>();
    m_status = "Idle";
#else
    m_status = "Video support not built (FFmpeg missing)";
#endif
}

VideoModuleBase::~VideoModuleBase() {
    joinOpenThread();
}

bool VideoModuleBase::isAvailable() {
#ifdef FRACTAL_HAS_FFMPEG
    return true;
#else
    return false;
#endif
}

bool VideoModuleBase::playerReady() const {
#ifdef FRACTAL_HAS_FFMPEG
    return !m_opening.load() && m_player && m_player->isOpen();
#else
    return false;
#endif
}

void VideoModuleBase::setStatus(const std::string& s) {
    std::lock_guard<std::mutex> lock(m_statusMutex);
    m_status = s;
}

std::string VideoModuleBase::getStatus() const {
    std::lock_guard<std::mutex> lock(m_statusMutex);
#ifdef FRACTAL_HAS_FFMPEG
    if (!m_opening.load() && m_player && m_player->hasError()) return "Error: " + m_player->getErrorMessage();
#endif
    return m_status;
}

void VideoModuleBase::joinOpenThread() {
    if (m_openThread.joinable()) m_openThread.join();
}

void VideoModuleBase::startOpen(const std::string& label, std::function<bool(YouTubeStream&)> opener) {
#ifdef FRACTAL_HAS_FFMPEG
    joinOpenThread();
    setStatus("Opening " + label + "...");
    m_opening.store(true);
    m_openThread = std::thread([this, label, opener]() {
        bool ok = opener(*m_player);
        if (ok) {
            const auto& info = m_player->getStreamInfo();
            setStatus("Playing " + std::to_string(info.width) + "x" + std::to_string(info.height) + " " + info.format);
        } else {
            setStatus("Error: " + m_player->getErrorMessage());
        }
        m_opening.store(false);
    });
#else
    (void)label; (void)opener;
#endif
}

void VideoModuleBase::closePlayer() {
#ifdef FRACTAL_HAS_FFMPEG
    joinOpenThread();
    if (m_player) m_player->close();
    setStatus("Idle");
#endif
}

void VideoModuleBase::drawPlayer(Renderer* renderer, bool flip, bool deinterlace) {
    clearOutput(m_outputTarget.get());
#ifdef FRACTAL_HAS_FFMPEG
    if (playerReady()) {
        m_player->updateTexture();
        float crop = getParameter("Crop") ? getFloat("Crop") : 0.0f;
        drawFitted(renderer, m_player->getTextureID(), m_player->getWidth(), m_player->getHeight(),
                   m_outputTarget->getWidth(), m_outputTarget->getHeight(), scaleMode(),
                   /*flipY=*/true, crop, deinterlace, flip);
    }
#else
    (void)renderer; (void)flip; (void)deinterlace;
#endif
    RenderTarget::unbind();
}

void VideoModuleBase::shutdown() {
    joinOpenThread();
#ifdef FRACTAL_HAS_FFMPEG
    if (m_player) {
        m_player->close();
        m_player->releaseTexture();
    }
#endif
    Module::shutdown();
}

// ===========================================================================
// VideoFile
// ===========================================================================

VideoFileModule::VideoFileModule(const std::string& path)
    : VideoModuleBase("VideoFile", "Video file playback")
{
    addFile("File", kVideoFilter).stringValue = path;
    addEvent("Reload");
    addScaleParam();
    addFloat("Crop", 0.0f, 0.0f, 0.5f);
    addBool("Deinterlace", false);
    addFloat("Speed", 1.0f, 0.05f, 8.0f);
    addFloat("Start Time", 0.0f, 0.0f, 36000.0f);
    addFloat("End Time", 0.0f, 0.0f, 36000.0f);
    addEvent("Goto Start");
    addBool("Scene Start", true);
    addBool("Looping", true);
    addBool("Audio", false).disabled = true;          // audio playback of video files: not implemented yet
    addFloat("Audio Gain", 1.0f, 0.0f, 4.0f).disabled = true;
}

void VideoFileModule::render(Renderer* renderer, float) {
    if (!m_outputTarget) return;
    const std::string& path = getString("File");
    if (path != m_openedPath || getBool("Reload")) {
        m_openedPath = path;
        if (path.empty()) closePlayer();
        else {
            std::string resolved = Platform::resolvePath(path);
            startOpen(fs::u8path(path).filename().u8string(), [resolved](YouTubeStream& p) { return p.open(resolved); });
        }
    }
#ifdef FRACTAL_HAS_FFMPEG
    if (YouTubeStream* p = player(); p && playerReady()) {
        p->setLoop(getBool("Looping"));
        p->setSpeed(getFloat("Speed"));
        p->setRange(getFloat("Start Time"), getFloat("End Time"));
        bool restart = getBool("Goto Start") || (sceneRestarted() && getBool("Scene Start"));
        if (restart) p->restart();
    }
#endif
    resetEvents();
    drawPlayer(renderer, false, getBool("Deinterlace"));
}

// ===========================================================================
// VideoFolder
// ===========================================================================

VideoFolderModule::VideoFolderModule(const std::string& folder)
    : VideoModuleBase("VideoFolder", "Plays the videos in a folder")
{
    addFolder("Folder").stringValue = folder;
    addEvent("Reload");
    addBool("Cache", false);
    addScaleParam();
    addFloat("Crop", 0.0f, 0.0f, 0.5f);
    addFloat("Speed", 1.0f, 0.05f, 8.0f);
    ModuleParameter& cur = addString("Cur. File", "");
    cur.disabled = true;
    addBool("Loop Cur.", false);
    addEvent("Goto Prev");
    addEvent("Goto Next");
    addBool("Randomize", false);
    addBool("Resume", false);
    addBool("Scene Start", true);
    addBool("Loop Folder", true);
}

void VideoFolderModule::play(int index) {
    if (index < 0 || index >= int(m_files.size())) return;
#ifdef FRACTAL_HAS_FFMPEG
    if (m_playing >= 0 && getBool("Resume") && player()) m_resumePositions[m_playing] = player()->getPosition();
#endif
    m_playing = index;
    getParameter("Cur. File")->stringValue = fs::u8path(m_files[index]).filename().u8string();
    std::string path = m_files[index];
    bool loop = getBool("Loop Cur.");
    double resume = (getBool("Resume") && m_resumePositions.count(index)) ? m_resumePositions[index] : 0.0;
    startOpen(getParameter("Cur. File")->stringValue, [path, loop, resume](YouTubeStream& p) {
        p.setLoop(loop);
        bool ok = p.open(path);
        if (ok && resume > 0.0) p.seekTo(resume);
        return ok;
    });
}

void VideoFolderModule::render(Renderer* renderer, float) {
    if (!m_outputTarget) return;
    if (getString("Folder") != m_scannedFolder || getBool("Reload")) {
        m_scannedFolder = getString("Folder");
        m_files = Platform::listFiles(m_scannedFolder, kVideoExts);
        m_playing = -1;
        m_resumePositions.clear();
        getParameter("Cur. File")->stringValue.clear();
        if (m_files.empty()) closePlayer();
        else play(0);
    }

    const int n = int(m_files.size());
    if (n > 0) {
        static std::mt19937 rng(7);
        auto next = [&](int dir) {
            if (getBool("Randomize") && n > 1) {
                int r;
                do { r = int(rng() % n); } while (r == m_playing);
                return r;
            }
            int i = m_playing + dir;
            if (getBool("Loop Folder")) return ((i % n) + n) % n;
            return std::clamp(i, 0, n - 1);
        };
        if (sceneRestarted() && getBool("Scene Start")) play(0);
        else if (getBool("Goto Next")) play(next(1));
        else if (getBool("Goto Prev")) play(next(-1));
#ifdef FRACTAL_HAS_FFMPEG
        else if (YouTubeStream* p = player(); p && playerReady() && p->isFinished()) {
            int i = next(1);
            if (i != m_playing || getBool("Loop Folder")) play(i);
        }
        if (YouTubeStream* p = player(); p && playerReady()) {
            p->setLoop(getBool("Loop Cur."));
            p->setSpeed(getFloat("Speed"));
        }
#endif
    }
    resetEvents();
    drawPlayer(renderer);
}

// ===========================================================================
// VideoStream
// ===========================================================================

StreamModule::StreamModule(const std::string& url, const std::string& name)
    : VideoModuleBase(name, "Network stream or YouTube URL (YouTube needs yt-dlp)")
{
    addString("URL", url);
    addEvent("Reload");
    addScaleParam();
    addFloat("Crop", 0.0f, 0.0f, 0.5f);
    addEvent("Pause");
}

void StreamModule::open(const std::string& url) {
    if (auto* p = getParameter("URL")) p->stringValue = url;
    m_openedUrl.clear();
}

void StreamModule::render(Renderer* renderer, float) {
    if (!m_outputTarget) return;
    const std::string& url = getString("URL");
    if (url != m_openedUrl || getBool("Reload")) {
        m_openedUrl = url;
        m_source = url;
        m_paused = false;
        if (url.empty()) closePlayer();
        else {
#ifdef FRACTAL_HAS_FFMPEG
            startOpen(url, [url](YouTubeStream& p) { return p.open(url, StreamQuality::High); });
#endif
        }
    }
#ifdef FRACTAL_HAS_FFMPEG
    if (getBool("Pause") && playerReady()) {
        m_paused = !m_paused;
        if (m_paused) player()->pause(); else player()->play();
    }
#endif
    resetEvents();
    drawPlayer(renderer);
}

// ===========================================================================
// VideoCapture / VideoCaptureDS
// ===========================================================================

std::atomic<int> VideoCaptureModule::s_stopAll{0};

VideoCaptureModule::VideoCaptureModule(bool directShow, const std::string& device)
    : VideoModuleBase(directShow ? "VideoCaptureDS" : "VideoCapture",
                      directShow ? "DirectShow capture device" : "Webcam / capture device")
    , m_directShow(directShow)
{
    addEnum("Device", 0, {"(Not selected)"});
    addString("deviceName", device).hidden = true;
    if (directShow) {
        addEnum("Size", 0, {"(Not selected)", "640x480", "800x600", "1280x720", "1920x1080", "3840x2160"});
        addEvent("Opts");
    }
    addScaleParam();
    addFloat("Crop", 0.0f, 0.0f, 0.5f);
    if (!directShow) addBool("Flip", false);
    addBool("Deinterlace", false);
    addEvent("Stop All");
    addEvent("Start This");
    refreshDevices();
}

void VideoCaptureModule::refreshDevices() {
    ModuleParameter* dev = getParameter("Device");
    ModuleParameter* name = getParameter("deviceName");
    dev->enumLabels = {"(Not selected)"};
#ifdef FRACTAL_HAS_FFMPEG
    for (const auto& d : YouTubeStream::listCaptureDevices()) dev->enumLabels.push_back(d);
#endif
    dev->enumValues.clear();
    for (int i = 0; i < int(dev->enumLabels.size()); i++) dev->enumValues.push_back(i);
    dev->maxValue = float(dev->enumLabels.size() - 1);
    dev->intValue = 0;
    for (int i = 1; i < int(dev->enumLabels.size()); i++)
        if (!name->stringValue.empty() && dev->enumLabels[i] == name->stringValue) dev->intValue = i;
}

void VideoCaptureModule::render(Renderer* renderer, float) {
    if (!m_outputTarget) return;
    ModuleParameter* dev = getParameter("Device");
    ModuleParameter* nameP = getParameter("deviceName");
    int idx = std::clamp(dev->intValue, 0, int(dev->enumLabels.size()) - 1);
    // A saved device that is plugged in later: pick it up again
    if (idx == 0 && !nameP->stringValue.empty() && dev->enumLabels.size() <= 1) refreshDevices();
    std::string device = idx > 0 ? dev->enumLabels[idx] : std::string();
    if (idx > 0) nameP->stringValue = device;

    if (getBool("Stop All")) s_stopAll.fetch_add(1);
    if (s_stopAll.load() != m_stopGeneration) {
        m_stopGeneration = s_stopAll.load();
        m_stopped = true;
        closePlayer();
        setStatus("Stopped");
    }
    bool showDialog = m_directShow && getBool("Opts");
    if (getBool("Start This") || showDialog) { m_stopped = false; m_openedKey.clear(); }

    int w = 0, h = 0;
    if (m_directShow) {
        const ModuleParameter* size = getParameter("Size");
        if (size->intValue > 0) std::sscanf(size->enumLabels[size->intValue].c_str(), "%dx%d", &w, &h);
    } else {
        w = 1280; h = 720;
    }
    std::string key = device + "|" + std::to_string(w) + "x" + std::to_string(h);
    if (!m_stopped && key != m_openedKey) {
        m_openedKey = key;
        if (device.empty()) {
            closePlayer();
            setStatus("No capture device selected");
        } else {
            startOpen(device, [device, w, h, showDialog](YouTubeStream& p) { return p.openCapture(device, w, h, 0, showDialog); });
        }
    }
    resetEvents();
    drawPlayer(renderer, getParameter("Flip") ? getBool("Flip") : false, getBool("Deinterlace"));
}

} // namespace Fractal
