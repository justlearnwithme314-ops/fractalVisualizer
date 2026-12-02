// YouTubeStream.cpp - YouTube / network / file video streaming

#include "video/YouTubeStream.h"
#include "video/VideoDecoder.h"
#include "core/TextureManager.h"

#include <iostream>
#include <array>
#include <cstdio>
#include <cstring>
#include <chrono>
#include <algorithm>

namespace Fractal {

YouTubeStream::YouTubeStream() = default;

YouTubeStream::~YouTubeStream() {
    close();
}

bool YouTubeStream::isYouTubeUrl(const std::string& url) {
    return url.find("youtube.com/") != std::string::npos ||
           url.find("youtu.be/") != std::string::npos;
}

void YouTubeStream::setError(const std::string& msg) {
    {
        std::lock_guard<std::mutex> lock(m_errorMutex);
        m_errorMessage = msg;
    }
    m_hasError.store(true);
    std::cerr << "[YouTubeStream] " << msg << std::endl;
}

std::string YouTubeStream::getErrorMessage() const {
    std::lock_guard<std::mutex> lock(m_errorMutex);
    return m_errorMessage;
}

std::vector<std::string> YouTubeStream::listCaptureDevices() {
    return VideoDecoder::listCaptureDevices();
}

bool YouTubeStream::open(const std::string& url, StreamQuality quality) {
    close();
    m_hasError.store(false);

    std::string streamUrl = url;
    if (isYouTubeUrl(url)) {
        streamUrl = resolveStreamUrl(url, quality);
        if (streamUrl.empty()) {
            setError("Failed to resolve YouTube URL. Is yt-dlp installed and on PATH?");
            return false;
        }
    }

    auto decoder = std::make_unique<VideoDecoder>();
    if (!decoder->open(streamUrl)) {
        setError("Failed to open video: " + url);
        return false;
    }
    const bool live = decoder->getDuration() <= 0.0;
    return openDecoder(std::move(decoder), url, live);
}

bool YouTubeStream::openCapture(const std::string& deviceName, int width, int height, int fps, bool showDialog) {
    close();
    m_hasError.store(false);
    std::vector<std::pair<std::string, std::string>> opts;
    if (width > 0 && height > 0) opts.push_back({"video_size", std::to_string(width) + "x" + std::to_string(height)});
    if (fps > 0) opts.push_back({"framerate", std::to_string(fps)});
    opts.push_back({"rtbufsize", "64M"});
    if (showDialog) opts.push_back({"show_video_device_dialog", "true"});

    auto decoder = std::make_unique<VideoDecoder>();
    if (!decoder->open("video=" + deviceName, "dshow", opts)) {
        // Device may not support the requested mode - retry with its default
        if (opts.size() > 1 && decoder->open("video=" + deviceName, "dshow", {{"rtbufsize", "64M"}})) {
            return openDecoder(std::move(decoder), deviceName, true);
        }
        setError("Failed to open capture device: " + deviceName);
        return false;
    }
    return openDecoder(std::move(decoder), deviceName, true);
}

bool YouTubeStream::openDecoder(std::unique_ptr<VideoDecoder> decoder, const std::string& label, bool live) {
    m_width = decoder->getWidth();
    m_height = decoder->getHeight();
    m_streamInfo = StreamInfo{};
    m_streamInfo.url = label;
    m_streamInfo.width = m_width;
    m_streamInfo.height = m_height;
    m_streamInfo.fps = static_cast<float>(decoder->getFPS());
    m_streamInfo.duration = decoder->getDuration();
    m_streamInfo.format = decoder->getCodecName();
    m_decoder = std::move(decoder);
    m_live = live;
    m_finished.store(false);
    m_position.store(0.0);

    const size_t bufSize = static_cast<size_t>(m_width) * m_height * 3;
    {
        std::lock_guard<std::mutex> lock(m_bufferMutex);
        m_frameBuffer[0].assign(bufSize, 0);
        m_frameBuffer[1].assign(bufSize, 0);
    }

    m_isOpen.store(true);
    std::cout << "[Video] Opened: " << label << " " << m_width << "x" << m_height << std::endl;
    play();
    return true;
}

void YouTubeStream::close() {
    stop();
    m_decoder.reset();
    m_isOpen.store(false);
    m_newFrameReady.store(false);
    // Note: the GL texture is released by releaseTexture() on the GL thread
}

void YouTubeStream::play() {
    if (!m_isOpen.load()) return;
    m_isPlaying.store(true);
    if (!m_decoderThread.joinable()) {
        m_shouldStop.store(false);
        m_decoderThread = std::thread(&YouTubeStream::decodingThread, this);
    }
}

void YouTubeStream::pause() {
    m_isPlaying.store(false);
}

void YouTubeStream::stop() {
    m_shouldStop.store(true);
    m_isPlaying.store(false);
    if (m_decoderThread.joinable()) {
        m_decoderThread.join();
    }
}

bool YouTubeStream::updateTexture() {
    if (!m_isOpen.load() || m_width <= 0) return false;

    auto& tm = TextureManager::getInstance();
    if (m_textureID && (m_texW != m_width || m_texH != m_height)) {
        tm.deleteTexture(m_textureID);
        m_textureID = 0;
    }
    if (!m_textureID) {
        m_textureID = tm.createTexture(m_width, m_height, nullptr, false);
        m_texW = m_width;
        m_texH = m_height;
    }
    if (!m_newFrameReady.load()) return false;

    {
        std::lock_guard<std::mutex> lock(m_bufferMutex);
        std::swap(m_readBuffer, m_writeBuffer);
        m_newFrameReady.store(false);
    }
    // The decoder now writes into the other buffer, so reading this one is safe
    tm.updateTexture(m_textureID, m_width, m_height, m_frameBuffer[m_readBuffer].data(), false);
    return true;
}

void YouTubeStream::releaseTexture() {
    if (m_textureID) {
        TextureManager::getInstance().deleteTexture(m_textureID);
        m_textureID = 0;
    }
}

void YouTubeStream::decodingThread() {
    using clock = std::chrono::steady_clock;
    auto nextFrame = clock::now();
    int failures = 0;

    while (!m_shouldStop.load()) {
        if (m_restartRequested.exchange(false) && m_decoder && !m_live) {
            m_decoder->seek(m_rangeStart.load());
            m_finished.store(false);
            nextFrame = clock::now();
        }
        if (m_seekRequested.exchange(false) && m_decoder && !m_live) {
            m_decoder->seek(m_seekTarget.load());
            m_finished.store(false);
            nextFrame = clock::now();
        }
        if (!m_isPlaying.load() || m_finished.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            nextFrame = clock::now();
            continue;
        }

        const double rangeEnd = m_rangeEnd.load();
        if (m_decoder && !m_live && rangeEnd > 0.0 && m_position.load() >= rangeEnd) {
            if (m_loop.load()) m_decoder->seek(m_rangeStart.load());
            else m_finished.store(true);
            m_position.store(m_rangeStart.load());
            continue;
        }
        if (m_decoder && m_decoder->decodeNextFrame()) {
            failures = 0;
            m_position.store(m_decoder->getCurrentTime());
            {
                std::lock_guard<std::mutex> lock(m_bufferMutex);
                std::memcpy(m_frameBuffer[m_writeBuffer].data(), m_decoder->getFrameData(),
                            m_frameBuffer[m_writeBuffer].size());
                m_newFrameReady.store(true);
            }
        } else if (m_decoder) {
            if (!m_live) {
                // End of file: loop or stop
                if (m_loop.load() && m_decoder->seek(m_rangeStart.load())) continue;
                m_finished.store(true);
                continue;
            }
            // Live stream hiccup: retry a while
            if (++failures > 50) {
                setError("Stream ended or lost connection");
                m_isPlaying.store(false);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            continue;
        }

        if (m_live) continue;   // capture devices / live streams pace themselves

        // Pace files to their frame rate (times speed)
        double fps = m_streamInfo.fps > 1.0f ? m_streamInfo.fps : 30.0;
        double speed = std::clamp(double(m_speed.load()), 0.05, 8.0);
        nextFrame += std::chrono::microseconds(static_cast<int64_t>(1e6 / (fps * speed)));
        auto now = clock::now();
        if (nextFrame > now) {
            std::this_thread::sleep_until(nextFrame);
        } else if (now - nextFrame > std::chrono::milliseconds(250)) {
            nextFrame = now;   // fell behind - don't try to catch up
        }
    }
}

// Only allow characters that can appear in a normal URL. The URL is passed to a
// shell, so anything that could break out of the quotes is rejected.
static bool isSafeUrl(const std::string& url) {
    if (url.rfind("https://", 0) != 0 && url.rfind("http://", 0) != 0) return false;
    if (url.size() > 2048) return false;
    static const char* allowed =
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"
        "-._~:/?#[]@*+,;=&";   // no '%' (cmd.exe expands %VAR% even inside quotes)
    return url.find_first_not_of(allowed) == std::string::npos;
}

std::string YouTubeStream::resolveStreamUrl(const std::string& youtubeUrl, StreamQuality quality) {
    if (!isSafeUrl(youtubeUrl)) {
        std::cerr << "[YouTubeStream] Rejected URL with unsupported characters" << std::endl;
        return "";
    }

    // We only need the video track. YouTube mostly serves video-only streams now,
    // so ask for bestvideo, preferring H.264 (cheapest to decode), then fall back.
    int maxH = 720;
    switch (quality) {
        case StreamQuality::Low:    maxH = 360; break;
        case StreamQuality::Medium: maxH = 480; break;
        case StreamQuality::High:   maxH = 720; break;
        case StreamQuality::Best:   maxH = 2160; break;
    }
    const std::string h = std::to_string(maxH);
    std::string format = "bestvideo[height<=" + h + "][vcodec^=avc1]/bestvideo[height<=" + h +
                         "]/best[height<=" + h + "]/bestvideo/best";

#ifdef _WIN32
    std::string cmd = "yt-dlp --no-playlist --no-warnings -f \"" + format + "\" --get-url \"" + youtubeUrl + "\" 2>NUL";
    FILE* pipe = _popen(cmd.c_str(), "r");
#else
    std::string cmd = "yt-dlp --no-playlist --no-warnings -f '" + format + "' --get-url '" + youtubeUrl + "' 2>/dev/null";
    FILE* pipe = popen(cmd.c_str(), "r");
#endif
    if (!pipe) {
        std::cerr << "[YouTubeStream] Failed to run yt-dlp" << std::endl;
        return "";
    }

    std::array<char, 4096> buffer;
    std::string result;
    while (fgets(buffer.data(), static_cast<int>(buffer.size()), pipe) != nullptr) {
        result += buffer.data();
    }
#ifdef _WIN32
    _pclose(pipe);
#else
    pclose(pipe);
#endif

    // yt-dlp may print several URLs (one per format) - take the first line
    size_t nl = result.find_first_of("\r\n");
    if (nl != std::string::npos) result = result.substr(0, nl);

    if (result.empty()) {
        std::cerr << "[YouTubeStream] yt-dlp returned no URL" << std::endl;
    }
    return result;
}

} // namespace Fractal
