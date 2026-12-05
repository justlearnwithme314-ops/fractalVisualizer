// AudioAnalyzer.h - Audio analysis (per channel FFT, waveform, bands, beats)
// exposed to modules as CPU data and as GL textures for ISF audio inputs.

#pragma once

#include <vector>
#include <cstdint>
#include <memory>
#include <algorithm>

#include "modules/Module.h"

namespace Fractal {

class AudioCapture;
class AudioTrackPlayer;
class FFTProcessor;

// Textures exist even without an audio device (they stay silent).
struct EqBandConfig {
    float gain = 1.0f;       // 0..4x multiplier
    float threshold = 0.0f;  // 0..0.9 noise gate
    float attack = 0.0f;     // 0..1s rise smoothing
    float release = 0.25f;   // 0..1s fall smoothing
    bool mute = false;
    bool solo = false;
};

class AudioAnalyzer {
public:
    AudioAnalyzer();
    ~AudioAnalyzer();

    // capture may be null (no audio device)
    bool initialize(AudioCapture* capture);
    void shutdown();

    // Call once per frame (GL thread)
    void update(float deltaTime);

    AudioFrame getFrame() const;

    uint32_t getFFTTextureID() const { return m_mono.fftGL; }
    uint32_t getWaveformTextureID() const { return m_mono.waveGL; }
    const std::vector<float>& getFFTData() const { return m_mono.levels; }
    const std::vector<float>& getWaveformData() const { return m_mono.wave; }

    float getVolume() const { return m_volume; }
    float getBass() const { return m_bass; }
    float getMid() const { return m_mid; }
    float getHigh() const { return m_high; }
    float getBand(int i) const { return (i >= 0 && i < 8) ? m_bands[i] : 0.0f; }
    float getRawBand(int i) const { return (i >= 0 && i < 8) ? m_rawBands[i] : 0.0f; }
    EqBandConfig& getEqConfig(int i) { return m_eq[(i >= 0 && i < 8) ? i : 0]; }
    const EqBandConfig& getEqConfig(int i) const { return m_eq[(i >= 0 && i < 8) ? i : 0]; }
    void resetEq();
    void applyEqPreset(int preset);
    float getOnset() const { return m_onset; }
    float getCentroid() const { return m_centroid; }
    float getPeak() const { return m_peak; }
    bool isBeatDetected() const { return m_beatDetected; }

    void setSmoothing(float smoothing);
    float getSmoothing() const { return m_smoothing; }

    // dB range mapped to 0..1 in the FFT textures
    void setDynamicRange(float db) { m_rangeDb = db; }
    float getDynamicRange() const { return m_rangeDb; }

    void setTrackPlayer(AudioTrackPlayer* tp) { m_trackPlayer = tp; }

    // Auto-Gain Control (AGC)
    void setAutoGain(bool on) { m_autoGain = on; }
    bool isAutoGain() const { return m_autoGain; }
    void setAutoGainTarget(float t) { m_agcTarget = std::clamp(t, 0.1f, 0.95f); }
    float getAutoGainTarget() const { return m_agcTarget; }
    float getCurrentAgcGain() const { return m_agcGain; }

    // Auto-BPM Detection
    float getDetectedBpm() const { return m_detectedBpm; }
    float getBpmConfidence() const { return m_bpmConfidence; }
    void setAutoBpmSync(bool on) { m_autoBpmSync = on; }
    bool isAutoBpmSync() const { return m_autoBpmSync; }

private:
    struct Channel {
        std::unique_ptr<FFTProcessor> fft;
        std::vector<float> samples;   // newest analysis window
        std::vector<float> levels;    // 0..1
        std::vector<float> dB;        // dBFS
        std::vector<float> wave;      // -1..1
        std::vector<float> waveTex;   // 0..1
        uint32_t fftGL = 0;
        uint32_t waveGL = 0;
    };
    void createChannel(Channel& c);
    void destroyChannel(Channel& c);
    void analyze(Channel& c, const std::vector<float>& samples, float sampleRate);
    void estimateBpm();

    AudioCapture* m_capture = nullptr;
    AudioTrackPlayer* m_trackPlayer = nullptr;
    Channel m_mono;
    Channel m_source[AudioFrame::kSources];

    int m_fftSize = 1024;
    int m_waveSize = 512;
    float m_rangeDb = 70.0f;
    float m_smoothing = 0.6f;
    float m_sampleRate = 44100.0f;

    std::vector<float> m_left, m_right, m_monoBuf;

    float m_volume = 0.0f;
    float m_bass = 0.0f;
    float m_mid = 0.0f;
    float m_high = 0.0f;
    float m_rawBands[8] = {};
    float m_bands[8] = {};
    EqBandConfig m_eq[8];
    float m_onset = 0.0f;
    float m_centroid = 0.0f;
    float m_peak = 0.0f;
    std::vector<float> m_prevLevels;

    bool m_beatDetected = false;
    float m_beatThreshold = 1.4f;
    float m_beatAverage = 0.0f;
    float m_beatCooldown = 0.0f;

    bool m_autoGain = false;
    float m_agcTarget = 0.55f;
    float m_agcGain = 1.0f;

    static constexpr int kOnsetHistorySize = 480;
    std::vector<float> m_onsetHistory;
    int m_onsetWriteIdx = 0;
    int m_onsetValidCount = 0;
    float m_bpmAccumDt = 0.0f;
    float m_bpmEvalTimer = 0.0f;
    float m_detectedBpm = 120.0f;
    float m_bpmConfidence = 0.0f;
    bool m_autoBpmSync = false;

    bool m_initialized = false;
};

} // namespace Fractal
