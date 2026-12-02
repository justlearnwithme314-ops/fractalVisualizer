// YouTubeStream.h - Threaded video player: files, network streams, YouTube
//                   (via yt-dlp) and DirectShow capture devices.

#pragma once

#include <string>
#include <vector>
#include <cstdint>
#include <mutex>
#include <thread>
#include <atomic>
#include <memory>

namespace Fractal {

class VideoDecoder;

enum class StreamQuality {
    Low,        // 360p
    Medium,     // 480p
    High,       // 720p
    Best        // best available
};

struct StreamInfo {
    std::string url;
    int width = 0;
    int height = 0;
    float fps = 0.0f;
    double duration = 0.0;
    std::string format;
};

// Threading: open*() block (URL resolution / network / device start) and may run
// on any thread; they never touch OpenGL. updateTexture()/releaseTexture() must
// be called on the GL thread.
class YouTubeStream {
public:
    YouTubeStream();
    ~YouTubeStream();

    // YouTube URL (resolved via yt-dlp), any other URL, or a file path
    bool open(const std::string& url, StreamQuality quality = StreamQuality::High);
    // DirectShow capture device by name (Windows). 0 = device default.
    bool openCapture(const std::string& deviceName, int width = 0, int height = 0, int fps = 0, bool showDialog = false);
    void close();

    bool isOpen() const { return m_isOpen.load(); }
    bool isPlaying() const { return m_isPlaying.load(); }
    bool hasError() const { return m_hasError.load(); }
    std::string getErrorMessage() const;

    void play();
    void pause();
    void stop();

    // Playback options (files)
    void setLoop(bool loop) { m_loop.store(loop); }
    void setSpeed(float speed) { m_speed.store(speed); }
    void restart() { m_restartRequested.store(true); }
    // Play only [start, end] seconds of a file (end <= 0 = to the end)
    void setRange(double start, double end) { m_rangeStart.store(start); m_rangeEnd.store(end); }
    void seekTo(double seconds) { m_seekTarget.store(seconds); m_seekRequested.store(true); }
    // True once a non-looping file reached its end
    bool isFinished() const { return m_finished.load(); }
    double getPosition() const { return m_position.load(); }

    // GL thread: upload the newest decoded frame. Returns true if updated.
    bool updateTexture();
    void releaseTexture();
    uint32_t getTextureID() const { return m_textureID; }
    int getWidth() const { return m_width; }
    int getHeight() const { return m_height; }

    const StreamInfo& getStreamInfo() const { return m_streamInfo; }

    static bool isYouTubeUrl(const std::string& url);
    static std::vector<std::string> listCaptureDevices();

private:
    bool openDecoder(std::unique_ptr<VideoDecoder> decoder, const std::string& label, bool live);
    void decodingThread();
    void setError(const std::string& msg);
    std::string resolveStreamUrl(const std::string& youtubeUrl, StreamQuality quality);

    std::unique_ptr<VideoDecoder> m_decoder;

    uint32_t m_textureID = 0;
    int m_texW = 0, m_texH = 0;
    int m_width = 0;
    int m_height = 0;

    std::vector<uint8_t> m_frameBuffer[2];
    int m_writeBuffer = 0;
    int m_readBuffer = 1;
    std::atomic<bool> m_newFrameReady{false};
    std::mutex m_bufferMutex;

    std::thread m_decoderThread;
    std::atomic<bool> m_isOpen{false};
    std::atomic<bool> m_isPlaying{false};
    std::atomic<bool> m_shouldStop{false};
    std::atomic<bool> m_hasError{false};
    std::atomic<bool> m_loop{true};
    std::atomic<float> m_speed{1.0f};
    std::atomic<bool> m_restartRequested{false};
    std::atomic<bool> m_finished{false};
    std::atomic<double> m_position{0.0};
    std::atomic<double> m_rangeStart{0.0};
    std::atomic<double> m_rangeEnd{0.0};
    std::atomic<double> m_seekTarget{0.0};
    std::atomic<bool> m_seekRequested{false};
    bool m_live = false;
    std::string m_errorMessage;
    mutable std::mutex m_errorMutex;

    StreamInfo m_streamInfo;
};

} // namespace Fractal
