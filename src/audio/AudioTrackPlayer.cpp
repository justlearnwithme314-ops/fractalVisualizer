// AudioTrackPlayer.cpp - RIFF/WAVE reader & optional PortAudio output player

#include "audio/AudioTrackPlayer.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <fstream>
#include <iostream>

#ifdef FRACTAL_HAS_PORTAUDIO
#include <portaudio.h>
#endif

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace Fractal {

namespace {

inline uint16_t readU16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) |
           (static_cast<uint16_t>(p[1]) << 8);
}

inline uint32_t readU32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

inline bool fourCCEquals(const char* a, const char* b) {
    return a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3];
}

constexpr uint8_t kSubFormatPcmGuid[16] = {
    0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00,
    0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71
};

constexpr uint8_t kSubFormatFloatGuid[16] = {
    0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00,
    0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71
};

inline float decodeSample(const uint8_t* p, uint16_t audioFormat, uint16_t bitsPerSample) {
    if (audioFormat == 1) {
        if (bitsPerSample == 16) {
            int16_t v = static_cast<int16_t>(readU16(p));
            return static_cast<float>(v) / 32768.0f;
        }
        if (bitsPerSample == 24) {
            int32_t v = (static_cast<int32_t>(p[0]) << 8) |
                        (static_cast<int32_t>(p[1]) << 16) |
                        (static_cast<int32_t>(p[2]) << 24);
            return static_cast<float>(v) / 2147483648.0f;
        }
        if (bitsPerSample == 32) {
            int32_t v = static_cast<int32_t>(readU32(p));
            return static_cast<float>(static_cast<double>(v) / 2147483648.0);
        }
    } else if (audioFormat == 3 && bitsPerSample == 32) {
        float f = 0.0f;
        std::memcpy(&f, p, sizeof(float));
        return std::isfinite(f) ? std::clamp(f, -1.0f, 1.0f) : 0.0f;
    }
    return 0.0f;
}

#ifdef _WIN32
std::wstring utf8ToWide(const std::string& s) {
    if (s.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (len <= 1) return {};
    std::wstring out(static_cast<size_t>(len - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &out[0], len);
    return out;
}
#endif

} // namespace

#ifdef FRACTAL_HAS_PORTAUDIO
static int paTrackOutputCallback(const void* /*inputBuffer*/, void* outputBuffer,
                                 unsigned long framesPerBuffer,
                                 const PaStreamCallbackTimeInfo* /*timeInfo*/,
                                 PaStreamCallbackFlags /*statusFlags*/,
                                 void* userData) {
    auto* player = static_cast<AudioTrackPlayer*>(userData);
    auto* out = static_cast<float*>(outputBuffer);
    if (player && out) {
        player->renderOutput(out, framesPerBuffer);
    } else if (out) {
        std::memset(out, 0, static_cast<size_t>(framesPerBuffer) * 2 * sizeof(float));
    }
    return paContinue;
}
#endif

AudioTrackPlayer::AudioTrackPlayer() = default;

AudioTrackPlayer::~AudioTrackPlayer() {
    unload();
#ifdef FRACTAL_HAS_PORTAUDIO
    if (m_paInitialized) {
        Pa_Terminate();
        m_paInitialized = false;
    }
#endif
}

bool AudioTrackPlayer::openAudioStream() {
#ifdef FRACTAL_HAS_PORTAUDIO
    closeAudioStream();

    if (!m_paInitialized) {
        PaError initErr = Pa_Initialize();
        if (initErr != paNoError) {
            std::cerr << "[AudioTrackPlayer] Pa_Initialize failed: " << Pa_GetErrorText(initErr) << std::endl;
            m_audioOutActive.store(false);
            return false;
        }
        m_paInitialized = true;
    }

    if (Pa_GetDefaultOutputDevice() == paNoDevice) {
        m_audioOutActive.store(false);
        return false;
    }

    PaStream* stream = nullptr;
    PaError err = Pa_OpenDefaultStream(&stream,
                                       0,
                                       2,
                                       paFloat32,
                                       static_cast<double>(m_sampleRate),
                                       512,
                                       paTrackOutputCallback,
                                       this);
    if (err != paNoError || !stream) {
        std::cerr << "[AudioTrackPlayer] Pa_OpenDefaultStream failed: " << Pa_GetErrorText(err) << std::endl;
        m_audioOutActive.store(false);
        return false;
    }

    err = Pa_StartStream(stream);
    if (err != paNoError) {
        std::cerr << "[AudioTrackPlayer] Pa_StartStream failed: " << Pa_GetErrorText(err) << std::endl;
        Pa_CloseStream(stream);
        m_audioOutActive.store(false);
        return false;
    }

    m_stream = stream;
    m_audioOutActive.store(true);
    return true;
#else
    m_audioOutActive.store(false);
    return false;
#endif
}

void AudioTrackPlayer::closeAudioStream() {
#ifdef FRACTAL_HAS_PORTAUDIO
    m_audioOutActive.store(false);
    if (m_stream) {
        auto* stream = static_cast<PaStream*>(m_stream);
        Pa_StopStream(stream);
        Pa_CloseStream(stream);
        m_stream = nullptr;
    }
#else
    m_audioOutActive.store(false);
    m_stream = nullptr;
#endif
}

bool AudioTrackPlayer::loadFile(const std::string& path) {
    unload();

    if (path.empty()) {
        m_lastError = "File path is empty";
        return false;
    }

#ifdef _WIN32
    std::wstring wpath = utf8ToWide(path);
    std::ifstream file(wpath.c_str(), std::ios::binary | std::ios::ate);
#else
    std::ifstream file(path, std::ios::binary | std::ios::ate);
#endif

    if (!file.is_open()) {
        m_lastError = "Unable to open audio file";
        return false;
    }

    const std::streamoff fileEnd = file.tellg();
    if (fileEnd < 44) {
        m_lastError = "File is too small to be a valid WAV file";
        return false;
    }
    const uint64_t fileSize = static_cast<uint64_t>(fileEnd);
    file.seekg(0, std::ios::beg);

    uint8_t riffHeader[12] = {};
    if (!file.read(reinterpret_cast<char*>(riffHeader), 12)) {
        m_lastError = "Failed to read RIFF header";
        return false;
    }

    if (!fourCCEquals(reinterpret_cast<const char*>(riffHeader), "RIFF") ||
        !fourCCEquals(reinterpret_cast<const char*>(riffHeader + 8), "WAVE")) {
        m_lastError = "Not a valid RIFF/WAVE file";
        return false;
    }

    bool hasFmt = false;
    bool hasData = false;
    uint16_t audioFormat = 0;
    uint16_t channels = 0;
    uint32_t sampleRate = 0;
    uint16_t bitsPerSample = 0;
    std::vector<uint8_t> rawData;

    while (file.good()) {
        const std::streamoff posOff = file.tellg();
        if (posOff < 0) break;
        const uint64_t pos = static_cast<uint64_t>(posOff);
        if (pos + 8 > fileSize) break;

        uint8_t chunkHeader[8] = {};
        if (!file.read(reinterpret_cast<char*>(chunkHeader), 8)) break;

        const char* chunkId = reinterpret_cast<const char*>(chunkHeader);
        const uint32_t chunkSize = readU32(chunkHeader + 4);
        const uint64_t dataStart = pos + 8;
        const uint64_t remaining = (fileSize > dataStart) ? (fileSize - dataStart) : 0;
        const uint64_t availSize = std::min<uint64_t>(chunkSize, remaining);

        if (fourCCEquals(chunkId, "fmt ")) {
            if (availSize < 16) {
                m_lastError = "Invalid WAV fmt chunk";
                return false;
            }
            const size_t readLen = static_cast<size_t>(std::min<uint64_t>(availSize, 64));
            std::vector<uint8_t> fmtBuf(readLen);
            if (!file.read(reinterpret_cast<char*>(fmtBuf.data()), static_cast<std::streamsize>(readLen))) {
                m_lastError = "Failed to read WAV fmt chunk";
                return false;
            }
            audioFormat = readU16(fmtBuf.data() + 0);
            channels = readU16(fmtBuf.data() + 2);
            sampleRate = readU32(fmtBuf.data() + 4);
            bitsPerSample = readU16(fmtBuf.data() + 14);

            if (audioFormat == 0xFFFE && readLen >= 40) {
                const uint8_t* subFormat = fmtBuf.data() + 24;
                if (std::memcmp(subFormat, kSubFormatPcmGuid, 16) == 0) {
                    audioFormat = 1;
                } else if (std::memcmp(subFormat, kSubFormatFloatGuid, 16) == 0) {
                    audioFormat = 3;
                }
            }
            hasFmt = true;
        } else if (fourCCEquals(chunkId, "data")) {
            if (availSize > 0) {
                rawData.resize(static_cast<size_t>(availSize));
                if (!file.read(reinterpret_cast<char*>(rawData.data()), static_cast<std::streamsize>(availSize))) {
                    m_lastError = "Failed to read WAV data chunk";
                    return false;
                }
            }
            hasData = true;
        }

        if (hasFmt && hasData) {
            break;
        }

        const uint64_t pad = static_cast<uint64_t>(chunkSize) & 1ULL;
        const uint64_t nextPos = dataStart + static_cast<uint64_t>(chunkSize) + pad;
        if (nextPos <= pos || nextPos >= fileSize) break;
        file.seekg(static_cast<std::streamoff>(nextPos), std::ios::beg);
    }

    if (!hasFmt || !hasData) {
        m_lastError = "Missing fmt or data chunk in WAV file";
        return false;
    }

    if (channels == 0 || sampleRate == 0) {
        m_lastError = "Invalid WAV channel count or sample rate";
        return false;
    }

    const bool supportedFormat =
        (audioFormat == 1 && (bitsPerSample == 16 || bitsPerSample == 24 || bitsPerSample == 32)) ||
        (audioFormat == 3 && bitsPerSample == 32);

    if (!supportedFormat) {
        m_lastError = "Unsupported WAV encoding (supports PCM 16/24/32-bit and IEEE Float 32-bit)";
        return false;
    }

    const size_t bytesPerSample = bitsPerSample / 8;
    const size_t bytesPerFrame = bytesPerSample * static_cast<size_t>(channels);
    if (bytesPerFrame == 0) {
        m_lastError = "Invalid WAV frame size";
        return false;
    }

    const size_t totalFrames = rawData.size() / bytesPerFrame;
    if (totalFrames == 0) {
        m_lastError = "WAV file contains zero audio frames";
        return false;
    }

    std::vector<float> decoded(totalFrames * 2);
    for (size_t f = 0; f < totalFrames; f++) {
        const uint8_t* framePtr = rawData.data() + f * bytesPerFrame;
        const float l = decodeSample(framePtr, audioFormat, bitsPerSample);
        const float r = (channels > 1) ? decodeSample(framePtr + bytesPerSample, audioFormat, bitsPerSample) : l;
        decoded[f * 2] = l;
        decoded[f * 2 + 1] = r;
    }

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_samples = std::move(decoded);
        m_totalFrames = totalFrames;
        m_sampleRate = static_cast<int>(sampleRate);
        m_duration = static_cast<double>(totalFrames) / static_cast<double>(sampleRate);
        m_filePath = path;
        m_lastError.clear();
        m_playFrame.store(0, std::memory_order_relaxed);
        m_pendingSeekFrame.store(-1, std::memory_order_relaxed);
        m_playing.store(false, std::memory_order_relaxed);
        m_hasWrapped.store(false, std::memory_order_relaxed);
        m_fracFrames = 0.0;
        m_streamAttempted = false;
    }

    return true;
}

void AudioTrackPlayer::unload() {
    m_playing.store(false, std::memory_order_release);
    closeAudioStream();

    std::lock_guard<std::mutex> lock(m_mutex);
    m_samples.clear();
    m_samples.shrink_to_fit();
    m_totalFrames = 0;
    m_sampleRate = 44100;
    m_duration = 0.0;
    m_filePath.clear();
    m_lastError.clear();
    m_playFrame.store(0, std::memory_order_relaxed);
    m_pendingSeekFrame.store(-1, std::memory_order_relaxed);
    m_hasWrapped.store(false, std::memory_order_relaxed);
    m_fracFrames = 0.0;
    m_streamAttempted = false;
}

void AudioTrackPlayer::play() {
    if (m_totalFrames == 0) return;

    if (!m_stream && !m_streamAttempted) {
        m_streamAttempted = true;
        openAudioStream();
    }

    if (m_playFrame.load(std::memory_order_acquire) >= m_totalFrames) {
        m_playFrame.store(0, std::memory_order_release);
        m_pendingSeekFrame.store(0, std::memory_order_release);
        m_hasWrapped.store(false, std::memory_order_relaxed);
        m_fracFrames = 0.0;
    }

    m_playing.store(true, std::memory_order_release);
}

void AudioTrackPlayer::pause() {
    m_playing.store(false, std::memory_order_release);
}

void AudioTrackPlayer::stop() {
    m_playing.store(false, std::memory_order_release);
    m_playFrame.store(0, std::memory_order_release);
    m_pendingSeekFrame.store(0, std::memory_order_release);
    m_hasWrapped.store(false, std::memory_order_relaxed);
    m_fracFrames = 0.0;
}

void AudioTrackPlayer::setLoop(bool loop) {
    m_loop.store(loop, std::memory_order_relaxed);
}

bool AudioTrackPlayer::isLooping() const {
    return m_loop.load(std::memory_order_relaxed);
}

void AudioTrackPlayer::setVolume(float vol) {
    m_volume.store(std::clamp(vol, 0.0f, 1.0f), std::memory_order_relaxed);
}

float AudioTrackPlayer::getVolume() const {
    return m_volume.load(std::memory_order_relaxed);
}

void AudioTrackPlayer::seek(double seconds) {
    if (m_totalFrames == 0 || m_sampleRate <= 0) return;
    const double clampedSec = std::clamp(seconds, 0.0, m_duration);
    const size_t targetFrame = std::min(
        static_cast<size_t>(clampedSec * static_cast<double>(m_sampleRate)),
        m_totalFrames);
    m_pendingSeekFrame.store(static_cast<int64_t>(targetFrame), std::memory_order_release);
    m_playFrame.store(targetFrame, std::memory_order_release);
    m_hasWrapped.store(false, std::memory_order_relaxed);
    m_fracFrames = 0.0;
}

bool AudioTrackPlayer::isLoaded() const {
    return m_totalFrames > 0;
}

bool AudioTrackPlayer::isPlaying() const {
    return m_totalFrames > 0 && m_playing.load(std::memory_order_acquire);
}

double AudioTrackPlayer::getPosition() const {
    if (m_totalFrames == 0 || m_sampleRate <= 0) return 0.0;
    const size_t frame = std::min(m_playFrame.load(std::memory_order_acquire), m_totalFrames);
    double pos = static_cast<double>(frame) / static_cast<double>(m_sampleRate);
    if (!m_audioOutActive.load(std::memory_order_relaxed)) {
        pos += m_fracFrames / static_cast<double>(m_sampleRate);
    }
    return std::clamp(pos, 0.0, m_duration);
}

double AudioTrackPlayer::getDuration() const {
    return m_duration;
}

int AudioTrackPlayer::getSampleRate() const {
    return m_sampleRate;
}

const std::string& AudioTrackPlayer::getFilePath() const {
    return m_filePath;
}

std::string AudioTrackPlayer::getTrackName() const {
    if (m_filePath.empty()) return {};
    const size_t pos = m_filePath.find_last_of("/\\");
    return (pos == std::string::npos) ? m_filePath : m_filePath.substr(pos + 1);
}

const std::string& AudioTrackPlayer::getLastError() const {
    return m_lastError;
}

void AudioTrackPlayer::tick(float dt) {
    if (m_audioOutActive.load(std::memory_order_acquire)) {
        return;
    }
    if (!m_playing.load(std::memory_order_acquire) || m_totalFrames == 0 || dt <= 0.0f) {
        return;
    }

    const int64_t pending = m_pendingSeekFrame.exchange(-1, std::memory_order_acq_rel);
    size_t cur = (pending >= 0)
        ? std::min(static_cast<size_t>(pending), m_totalFrames)
        : m_playFrame.load(std::memory_order_acquire);

    m_fracFrames += static_cast<double>(dt) * static_cast<double>(m_sampleRate);
    const size_t advance = static_cast<size_t>(m_fracFrames);
    m_fracFrames -= static_cast<double>(advance);

    size_t next = cur + advance;
    if (next >= m_totalFrames) {
        if (m_loop.load(std::memory_order_relaxed)) {
            next %= m_totalFrames;
            m_hasWrapped.store(true, std::memory_order_relaxed);
        } else {
            next = m_totalFrames;
            m_fracFrames = 0.0;
            m_playing.store(false, std::memory_order_release);
        }
    }
    m_playFrame.store(next, std::memory_order_release);
}

void AudioTrackPlayer::renderOutput(float* output, unsigned long frames) {
    if (!output) return;
    const size_t total = m_totalFrames;
    if (!m_playing.load(std::memory_order_acquire) || total == 0) {
        std::memset(output, 0, static_cast<size_t>(frames) * 2 * sizeof(float));
        return;
    }

    const int64_t pending = m_pendingSeekFrame.exchange(-1, std::memory_order_acq_rel);
    size_t pos = (pending >= 0)
        ? std::min(static_cast<size_t>(pending), total)
        : m_playFrame.load(std::memory_order_relaxed);

    const float vol = m_volume.load(std::memory_order_relaxed);
    const bool loop = m_loop.load(std::memory_order_relaxed);

    for (unsigned long i = 0; i < frames; i++) {
        if (pos >= total) {
            if (loop) {
                pos = 0;
                m_hasWrapped.store(true, std::memory_order_relaxed);
            } else {
                std::memset(output + static_cast<size_t>(i) * 2, 0,
                            static_cast<size_t>(frames - i) * 2 * sizeof(float));
                m_playing.store(false, std::memory_order_release);
                break;
            }
        }
        output[static_cast<size_t>(i) * 2] = m_samples[pos * 2] * vol;
        output[static_cast<size_t>(i) * 2 + 1] = m_samples[pos * 2 + 1] * vol;
        pos++;
    }
    m_playFrame.store(pos, std::memory_order_release);
}

void AudioTrackPlayer::getRecentBuffer(std::vector<float>& left, std::vector<float>& right, int frames) const {
    if (frames <= 0) {
        left.clear();
        right.clear();
        return;
    }

    left.assign(static_cast<size_t>(frames), 0.0f);
    right.assign(static_cast<size_t>(frames), 0.0f);

    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_totalFrames == 0 || m_samples.empty()) return;

    const size_t endFrame = std::min(m_playFrame.load(std::memory_order_acquire), m_totalFrames);
    const float vol = m_volume.load(std::memory_order_relaxed);
    const bool canWrap = m_loop.load(std::memory_order_relaxed) &&
                         m_hasWrapped.load(std::memory_order_relaxed);
    const std::ptrdiff_t total = static_cast<std::ptrdiff_t>(m_totalFrames);
    const std::ptrdiff_t count = static_cast<std::ptrdiff_t>(frames);

    for (std::ptrdiff_t i = 0; i < count; i++) {
        std::ptrdiff_t idx = static_cast<std::ptrdiff_t>(endFrame) - count + i;
        if (idx < 0) {
            if (canWrap && total > 0) {
                idx = ((idx % total) + total) % total;
            } else {
                continue;
            }
        } else if (idx >= total) {
            continue;
        }

        const size_t sampleIdx = static_cast<size_t>(idx) * 2;
        left[static_cast<size_t>(i)] = m_samples[sampleIdx] * vol;
        right[static_cast<size_t>(i)] = m_samples[sampleIdx + 1] * vol;
    }
}

} // namespace Fractal
