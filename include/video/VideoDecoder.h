// VideoDecoder.h - FFmpeg-based video decoding

#pragma once

#include <string>
#include <vector>
#include <cstdint>
#include <utility>

namespace Fractal {

// Low-level video decoder wrapping FFmpeg's libavformat/libavcodec.
// Not thread-safe by itself; YouTubeStream drives it from one thread.

class VideoDecoder {
public:
    VideoDecoder();
    ~VideoDecoder();

    VideoDecoder(const VideoDecoder&) = delete;
    VideoDecoder& operator=(const VideoDecoder&) = delete;

    // Open a file path or network URL (http/https/rtmp/...).
    // inputFormat: e.g. "dshow" for capture devices (url = "video=Device Name").
    bool open(const std::string& url, const std::string& inputFormat = "",
              const std::vector<std::pair<std::string, std::string>>& options = {});

    // DirectShow video capture devices (Windows)
    static std::vector<std::string> listCaptureDevices();
    void close();
    bool isOpen() const { return m_isOpen; }

    // Decode the next video frame into the internal RGB24 buffer.
    // Returns false at end of stream or on error.
    bool decodeNextFrame();

    const uint8_t* getFrameData() const { return m_frameRGB.data(); }
    int getWidth() const { return m_width; }
    int getHeight() const { return m_height; }
    int getStride() const { return m_width * 3; }

    double getDuration() const { return m_duration; }   // 0 for live streams
    double getFPS() const { return m_fps; }
    double getCurrentTime() const { return m_currentTime; }

    bool seek(double time);

    std::string getCodecName() const { return m_codecName; }

private:
    struct FFmpegState;
    FFmpegState* m_state = nullptr;

    std::vector<uint8_t> m_frameRGB;
    int m_width = 0;
    int m_height = 0;
    double m_duration = 0.0;
    double m_fps = 0.0;
    double m_currentTime = 0.0;
    std::string m_codecName;
    bool m_isOpen = false;
};

} // namespace Fractal
