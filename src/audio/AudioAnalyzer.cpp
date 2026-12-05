// AudioAnalyzer.cpp - Audio analysis and texture generation

#include "audio/AudioAnalyzer.h"
#include "audio/AudioCapture.h"
#include "audio/AudioTrackPlayer.h"
#include "audio/FFTProcessor.h"
#include "core/TextureManager.h"

#include <cmath>
#include <algorithm>

namespace Fractal {

AudioAnalyzer::AudioAnalyzer() = default;
AudioAnalyzer::~AudioAnalyzer() = default;   // GL textures are freed in shutdown()

void AudioAnalyzer::createChannel(Channel& c) {
    auto& tm = TextureManager::getInstance();
    c.fft = std::make_unique<FFTProcessor>(m_fftSize);
    c.fft->setSmoothing(m_smoothing);
    c.levels.assign(m_fftSize / 2, 0.0f);
    c.dB.assign(m_fftSize / 2, -120.0f);
    c.wave.assign(m_waveSize, 0.0f);
    c.waveTex.assign(m_waveSize, 0.5f);
    c.fftGL = tm.createAudioTexture(m_fftSize / 2);
    c.waveGL = tm.createAudioTexture(m_waveSize);
    tm.updateAudioTexture(c.waveGL, m_waveSize, c.waveTex.data());
}

void AudioAnalyzer::destroyChannel(Channel& c) {
    auto& tm = TextureManager::getInstance();
    if (c.fftGL) tm.deleteTexture(c.fftGL);
    if (c.waveGL) tm.deleteTexture(c.waveGL);
    c.fftGL = c.waveGL = 0;
}

bool AudioAnalyzer::initialize(AudioCapture* capture) {
    m_capture = capture;
    createChannel(m_mono);
    for (auto& c : m_source) createChannel(c);
    m_onsetHistory.assign(kOnsetHistorySize, 0.0f);
    m_onsetWriteIdx = 0;
    m_onsetValidCount = 0;
    m_bpmAccumDt = 0.0f;
    m_bpmEvalTimer = 0.0f;
    m_bpmConfidence = 0.0f;
    m_agcGain = 1.0f;
    m_initialized = true;
    return true;
}

void AudioAnalyzer::shutdown() {
    destroyChannel(m_mono);
    for (auto& c : m_source) destroyChannel(c);
    m_initialized = false;
}

AudioFrame AudioAnalyzer::getFrame() const {
    AudioFrame f;
    f.fftTexture = m_mono.fftGL;
    f.waveTexture = m_mono.waveGL;
    f.fft = &m_mono.levels;
    f.wave = &m_mono.wave;
    for (int i = 0; i < AudioFrame::kSources; i++) {
        f.sourceFFTTexture[i] = m_source[i].fftGL;
        f.sourceWaveTexture[i] = m_source[i].waveGL;
        f.sourceFFT[i] = &m_source[i].levels;
        f.sourceFFTdB[i] = &m_source[i].dB;
        f.sourceWave[i] = &m_source[i].wave;
    }
    f.sampleRate = m_sampleRate;
    f.volume = m_volume;
    f.bass = m_bass;
    f.mid = m_mid;
    f.high = m_high;
    for (int i = 0; i < 8; i++) f.bands[i] = m_bands[i];
    f.onset = m_onset;
    f.centroid = m_centroid;
    f.peak = m_peak;
    f.beat = m_beatDetected;
    return f;
}

static inline float toLevel(float db, float rangeDb) {
    return std::clamp((db + rangeDb) / rangeDb, 0.0f, 1.0f);
}

void AudioAnalyzer::analyze(Channel& c, const std::vector<float>& samples, float sampleRate) {
    c.fft->setSampleRate(sampleRate);
    c.fft->process(samples.data(), static_cast<int>(samples.size()));
    const auto& mag = c.fft->getSmoothedMagnitude();
    for (size_t i = 0; i < mag.size(); i++) {
        c.dB[i] = 20.0f * std::log10(mag[i] + 1e-9f);
        c.levels[i] = toLevel(c.dB[i], m_rangeDb);
    }
    const size_t n = samples.size();
    for (int i = 0; i < m_waveSize; i++) {
        size_t idx = n ? (static_cast<size_t>(i) * n) / m_waveSize : 0;
        float v = idx < n ? samples[idx] : 0.0f;
        c.wave[i] = std::clamp(v, -1.0f, 1.0f);
        c.waveTex[i] = c.wave[i] * 0.5f + 0.5f;
    }
    auto& tm = TextureManager::getInstance();
    tm.updateAudioTexture(c.fftGL, static_cast<int>(c.levels.size()), c.levels.data());
    tm.updateAudioTexture(c.waveGL, m_waveSize, c.waveTex.data());
}

void AudioAnalyzer::update(float deltaTime) {
    if (!m_initialized) return;

    const bool trackLive = m_trackPlayer && m_trackPlayer->isPlaying();
    const bool capLive = !trackLive && m_capture && m_capture->isCapturing();
    const bool live = trackLive || capLive;

    if (trackLive) {
        m_trackPlayer->tick(deltaTime);
        m_trackPlayer->getRecentBuffer(m_left, m_right, 2048);
        m_sampleRate = static_cast<float>(m_trackPlayer->getSampleRate());
    } else if (capLive) {
        m_capture->getBuffer(m_left, m_right);
        m_sampleRate = static_cast<float>(m_capture->getSampleRate());
    } else {
        m_left.assign(m_fftSize, 0.0f);
        m_right.assign(m_fftSize, 0.0f);
    }

    const float dt = std::clamp(deltaTime, 0.001f, 0.2f);
    const size_t sampleCount = std::min(m_left.size(), m_right.size());

    float rawRms = 0.0f;
    if (live && sampleCount > 0) {
        double sumSq = 0.0;
        for (size_t i = 0; i < sampleCount; i++) {
            float mono = 0.5f * (m_left[i] + m_right[i]);
            sumSq += static_cast<double>(mono) * static_cast<double>(mono);
        }
        rawRms = static_cast<float>(std::sqrt(sumSq / static_cast<double>(sampleCount)));
    }

    if (m_autoGain && live) {
        if (rawRms < 0.002f) {
            const float driftAlpha = 1.0f - std::exp(-dt * 1.5f);
            m_agcGain += (1.0f - m_agcGain) * driftAlpha;
        } else {
            const float desiredGain = std::clamp(
                m_agcTarget / std::max(0.015f, rawRms * 3.0f),
                0.25f, 6.0f);
            const float rate = (desiredGain < m_agcGain) ? 8.0f : 2.5f;
            const float alpha = 1.0f - std::exp(-dt * rate);
            m_agcGain = std::clamp(m_agcGain + (desiredGain - m_agcGain) * alpha, 0.25f, 6.0f);
        }

        for (size_t i = 0; i < sampleCount; i++) {
            m_left[i] = std::clamp(m_left[i] * m_agcGain, -1.0f, 1.0f);
            m_right[i] = std::clamp(m_right[i] * m_agcGain, -1.0f, 1.0f);
        }
    } else if (!m_autoGain) {
        m_agcGain = 1.0f;
    } else {
        const float driftAlpha = 1.0f - std::exp(-dt * 1.5f);
        m_agcGain += (1.0f - m_agcGain) * driftAlpha;
    }

    m_monoBuf.resize(sampleCount);
    for (size_t i = 0; i < sampleCount; i++) m_monoBuf[i] = 0.5f * (m_left[i] + m_right[i]);

    analyze(m_mono, m_monoBuf, m_sampleRate);
    analyze(m_source[0], m_left, m_sampleRate);
    analyze(m_source[1], m_right, m_sampleRate);

    auto band = [&](float lo, float hi) { return toLevel(20.0f * std::log10(m_mono.fft->getBandLevel(lo, hi) + 1e-9f), m_rangeDb); };
    static const float kEdges[9] = {20.0f, 60.0f, 250.0f, 500.0f, 2000.0f, 4000.0f, 6000.0f, 12000.0f, 20000.0f};
    bool anySolo = false;
    for (int b = 0; b < 8; b++) {
        m_rawBands[b] = band(kEdges[b], kEdges[b + 1]);
        if (m_eq[b].solo) anySolo = true;
    }

    for (int b = 0; b < 8; b++) {
        const auto& cfg = m_eq[b];
        float target = 0.0f;
        if (!cfg.mute && (!anySolo || cfg.solo)) {
            float thr = std::clamp(cfg.threshold, 0.0f, 0.9f);
            float gated = (m_rawBands[b] > thr) ? (m_rawBands[b] - thr) / std::max(0.05f, 1.0f - thr) : 0.0f;
            target = std::clamp(gated * std::clamp(cfg.gain, 0.0f, 4.0f), 0.0f, 1.0f);
        }
        float smoothTime = (target > m_bands[b]) ? cfg.attack : cfg.release;
        if (smoothTime <= 0.002f) {
            m_bands[b] = target;
        } else {
            float alpha = 1.0f - std::exp(-dt / std::max(0.005f, smoothTime * 0.6f));
            m_bands[b] += (target - m_bands[b]) * alpha;
        }
    }

    m_bass = std::max(m_bands[0] * 0.65f, m_bands[1]);
    m_mid = (m_bands[2] + m_bands[3] + m_bands[4]) / 3.0f;
    m_high = (m_bands[5] + m_bands[6] + m_bands[7]) / 3.0f;

    // Spectral flux onset + spectral centroid
    if (m_prevLevels.size() != m_mono.levels.size()) m_prevLevels.assign(m_mono.levels.size(), 0.0f);
    double flux = 0.0, weightedSum = 0.0, totalMag = 0.0;
    const size_t bins = m_mono.levels.size();
    for (size_t i = 0; i < bins; i++) {
        float lv = m_mono.levels[i];
        float diff = lv - m_prevLevels[i];
        if (diff > 0.0f) flux += diff;
        m_prevLevels[i] = lv;
        weightedSum += double(i) * double(lv);
        totalMag += double(lv);
    }
    float instOnset = bins ? std::clamp(float(flux / (bins * 0.08)), 0.0f, 1.0f) : 0.0f;
    m_onset = std::max(instOnset, m_onset * std::exp(-deltaTime * 10.0f));
    m_centroid = (totalMag > 1e-5 && bins > 1) ? std::clamp(float(weightedSum / (totalMag * double(bins - 1))), 0.0f, 1.0f) : 0.0f;

    float pk = 0.0f;
    for (float s : m_monoBuf) pk = std::max(pk, std::fabs(s));
    m_peak = live ? std::clamp(pk, 0.0f, 1.0f) : m_peak * 0.9f;
    if (live) {
        const float activeGain = m_autoGain ? m_agcGain : 1.0f;
        m_volume = std::min(1.0f, rawRms * 3.0f * activeGain);
    } else {
        m_volume *= 0.9f;
    }

    m_beatCooldown = std::max(0.0f, m_beatCooldown - deltaTime);
    m_beatDetected = m_bass > 0.2f && m_bass > m_beatAverage * m_beatThreshold && m_beatCooldown <= 0.0f;
    if (m_beatDetected) m_beatCooldown = 0.15f;
    m_beatAverage = m_beatAverage * 0.95f + m_bass * 0.05f;

    // Resample onset at fixed 60 Hz into ring buffer for Auto-BPM
    if (static_cast<int>(m_onsetHistory.size()) != kOnsetHistorySize) {
        m_onsetHistory.assign(kOnsetHistorySize, 0.0f);
    }
    constexpr float kStepDt = 1.0f / 60.0f;
    m_bpmAccumDt += std::clamp(deltaTime, 0.0f, 0.2f);
    while (m_bpmAccumDt >= kStepDt) {
        m_bpmAccumDt -= kStepDt;
        m_onsetHistory[m_onsetWriteIdx] = m_onset;
        m_onsetWriteIdx = (m_onsetWriteIdx + 1) % kOnsetHistorySize;
        if (m_onsetValidCount < kOnsetHistorySize) {
            m_onsetValidCount++;
        }
    }

    m_bpmEvalTimer += std::clamp(deltaTime, 0.0f, 0.2f);
    if (m_bpmEvalTimer >= 0.35f) {
        m_bpmEvalTimer = 0.0f;
        estimateBpm();
    }
}

void AudioAnalyzer::estimateBpm() {
    if (m_onsetValidCount < 120) {
        m_bpmConfidence *= 0.7f;
        if (m_bpmConfidence < 0.01f) m_bpmConfidence = 0.0f;
        return;
    }

    const int n = m_onsetValidCount;
    std::vector<float> sig(n);
    const int startIdx = (m_onsetWriteIdx - n + kOnsetHistorySize) % kOnsetHistorySize;
    double mean = 0.0;
    for (int i = 0; i < n; i++) {
        float v = m_onsetHistory[(startIdx + i) % kOnsetHistorySize];
        sig[i] = v;
        mean += static_cast<double>(v);
    }
    mean /= static_cast<double>(n);

    double energy = 0.0;
    for (int i = 0; i < n; i++) {
        sig[i] -= static_cast<float>(mean);
        energy += static_cast<double>(sig[i]) * static_cast<double>(sig[i]);
    }

    if (energy < 1e-4) {
        m_bpmConfidence *= 0.7f;
        if (m_bpmConfidence < 0.01f) m_bpmConfidence = 0.0f;
        return;
    }

    constexpr int kLagMin = 20;  // 60*60/180 = 20 (180 BPM)
    constexpr int kLagMax = 55;  // 60*60/65  = 55 (65.45 BPM)
    constexpr int kAcfMax = 112; // covers 2x harmonic lags up to 2*55

    std::vector<float> acf(kAcfMax + 1, 0.0f);
    const int maxEvalLag = std::min(kAcfMax, n - 16);
    for (int lag = 10; lag <= maxEvalLag; lag++) {
        double sum = 0.0;
        double normA = 0.0;
        double normB = 0.0;
        const int count = n - lag;
        for (int i = 0; i < count; i++) {
            const double a = static_cast<double>(sig[i]);
            const double b = static_cast<double>(sig[i + lag]);
            sum += a * b;
            normA += a * a;
            normB += b * b;
        }
        const double denom = std::sqrt(normA * normB);
        acf[lag] = (denom > 1e-9) ? static_cast<float>(sum / denom) : 0.0f;
    }

    int bestLag = kLagMin;
    float bestVal = -1.0f;
    for (int lag = kLagMin; lag <= std::min(kLagMax, maxEvalLag); lag++) {
        if (acf[lag] > bestVal) {
            bestVal = acf[lag];
            bestLag = lag;
        }
    }

    if (bestVal <= 0.05f) {
        m_bpmConfidence *= 0.7f;
        if (m_bpmConfidence < 0.01f) m_bpmConfidence = 0.0f;
        return;
    }

    // Octave disambiguation: prefer 100..145 BPM harmonic partner if strongly correlated
    const float rawBpm = 3600.0f / static_cast<float>(bestLag);
    if (rawBpm < 100.0f) {
        const int halfLag = bestLag / 2;
        if (halfLag >= kLagMin && halfLag <= kLagMax) {
            const float halfBpm = 3600.0f / static_cast<float>(halfLag);
            if (halfBpm >= 100.0f && halfBpm <= 145.0f && acf[halfLag] >= bestVal * 0.78f) {
                bestLag = halfLag;
                bestVal = acf[halfLag];
            }
        }
    } else if (rawBpm > 145.0f) {
        const int doubleLag = bestLag * 2;
        if (doubleLag >= kLagMin && doubleLag <= kLagMax) {
            const float doubleBpm = 3600.0f / static_cast<float>(doubleLag);
            if (doubleBpm >= 100.0f && doubleBpm <= 145.0f && acf[doubleLag] >= bestVal * 0.78f) {
                bestLag = doubleLag;
                bestVal = acf[doubleLag];
            }
        }
    }

    // Parabolic sub-lag refinement
    float refinedLag = static_cast<float>(bestLag);
    if (bestLag > kLagMin && bestLag < std::min(kLagMax, maxEvalLag)) {
        const float ym = acf[bestLag - 1];
        const float y0 = acf[bestLag];
        const float yp = acf[bestLag + 1];
        const float denom = 2.0f * (2.0f * y0 - ym - yp);
        if (std::fabs(denom) > 1e-6f) {
            const float delta = std::clamp((yp - ym) / denom, -0.5f, 0.5f);
            refinedLag += delta;
        }
    }

    const float instBpm = std::clamp(3600.0f / refinedLag, 65.0f, 180.0f);
    const float conf = std::clamp(bestVal, 0.0f, 1.0f);
    m_bpmConfidence = m_bpmConfidence * 0.5f + conf * 0.5f;

    if (conf > 0.15f) {
        if (m_bpmConfidence < 0.15f || std::fabs(instBpm - m_detectedBpm) >= 8.0f) {
            if (conf > 0.30f || m_bpmConfidence < 0.15f) {
                m_detectedBpm = instBpm;
            }
        } else {
            m_detectedBpm += (instBpm - m_detectedBpm) * 0.35f;
        }
    }
}

void AudioAnalyzer::setSmoothing(float smoothing) {
    m_smoothing = smoothing;
    if (m_mono.fft) m_mono.fft->setSmoothing(smoothing);
    for (auto& c : m_source) if (c.fft) c.fft->setSmoothing(smoothing);
}

void AudioAnalyzer::resetEq() {
    for (auto& c : m_eq) c = EqBandConfig{};
}

void AudioAnalyzer::applyEqPreset(int preset) {
    resetEq();
    if (preset == 1) { // Bass Punch
        m_eq[0].gain = 1.8f; m_eq[0].threshold = 0.15f; m_eq[0].release = 0.20f;
        m_eq[1].gain = 2.0f; m_eq[1].threshold = 0.18f; m_eq[1].release = 0.18f;
        for (int b = 2; b < 8; b++) m_eq[b].gain = 0.8f;
    } else if (preset == 2) { // Mid / Vocal Focus
        for (int b = 2; b <= 4; b++) { m_eq[b].gain = 1.9f; m_eq[b].threshold = 0.10f; m_eq[b].release = 0.25f; }
    } else if (preset == 3) { // Treble / Hi-Hat Spark
        for (int b = 5; b < 8; b++) { m_eq[b].gain = 2.2f; m_eq[b].threshold = 0.12f; m_eq[b].release = 0.12f; }
    } else if (preset == 4) { // Strobe Gate
        for (int b = 0; b < 8; b++) {
            m_eq[b].gain = 2.4f;
            m_eq[b].threshold = 0.42f;
            m_eq[b].attack = 0.0f;
            m_eq[b].release = 0.06f;
        }
    }
}

} // namespace Fractal
