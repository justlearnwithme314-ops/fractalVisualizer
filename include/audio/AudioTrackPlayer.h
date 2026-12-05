// AudioTrackPlayer.h - Zero-dependency WAV track player with optional PortAudio output

#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace Fractal {

class AudioTrackPlayer {
public:
    AudioTrackPlayer();
    ~AudioTrackPlayer();

    bool loadFile(const std::string& path);
    void unload();

    void play();
    void pause();
    void stop();

    void setLoop(bool loop);
    bool isLooping() const;

    void setVolume(float vol);
    float getVolume() const;

    void seek(double seconds);

    bool isLoaded() const;
    bool isPlaying() const;

    double getPosition() const;
    double getDuration() const;
    int getSampleRate() const;

    const std::string& getFilePath() const;
    std::string getTrackName() const;
    const std::string& getLastError() const;

    // Advances clock smoothly if PortAudio output is unavailable/not compiled;
    // no-op when PortAudio stream callback is driving playback.
    void tick(float dt);

    // Thread-safe snapshot of recent played samples ending at the current playhead,
    // scaled by volume (newest sample at the end of each vector).
    void getRecentBuffer(std::vector<float>& left, std::vector<float>& right, int frames = 2048) const;

    // Called from PortAudio output callback
    void renderOutput(float* output, unsigned long frames);

private:
    bool openAudioStream();
    void closeAudioStream();

    mutable std::mutex m_mutex;
    std::vector<float> m_samples; // interleaved stereo (size = m_totalFrames * 2)
    size_t m_totalFrames = 0;
    int m_sampleRate = 44100;
    double m_duration = 0.0;

    std::string m_filePath;
    std::string m_lastError;

    std::atomic<size_t> m_playFrame{0};
    std::atomic<int64_t> m_pendingSeekFrame{-1};
    std::atomic<bool> m_playing{false};
    std::atomic<bool> m_loop{true};
    std::atomic<float> m_volume{1.0f};
    std::atomic<bool> m_hasWrapped{false};
    std::atomic<bool> m_audioOutActive{false};

    double m_fracFrames = 0.0;

    void* m_stream = nullptr; // PaStream*
    bool m_paInitialized = false;
    bool m_streamAttempted = false;
};

} // namespace Fractal
