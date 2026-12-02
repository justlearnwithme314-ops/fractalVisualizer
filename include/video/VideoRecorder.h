// VideoRecorder.h - FFmpeg offscreen/real-time MP4 video recorder

#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace Fractal {

class VideoRecorder {
public:
    VideoRecorder();
    ~VideoRecorder();

    VideoRecorder(const VideoRecorder&) = delete;
    VideoRecorder& operator=(const VideoRecorder&) = delete;

    static bool isAvailable();

    bool start(const std::string& path, int width, int height, int fps = 30, int bitrateKbps = 8000);
    bool writeFrameFromTexture(uint32_t glTexture, int texW, int texH);
    void stop();

    bool isRecording() const { return m_recording; }
    int getFrameCount() const { return m_frameCount; }
    int getFPS() const { return m_fps; }
    double getDurationSeconds() const { return m_fps > 0 ? double(m_frameCount) / double(m_fps) : 0.0; }
    const std::string& getOutputPath() const { return m_path; }
    const std::string& getLastError() const { return m_lastError; }

    struct Impl;
private:
    std::unique_ptr<Impl> m_impl;
    bool m_recording = false;
    int m_width = 0;
    int m_height = 0;
    int m_fps = 30;
    int m_frameCount = 0;
    std::string m_path;
    std::string m_lastError;
    std::vector<uint8_t> m_rgbaBuf;
};

} // namespace Fractal
