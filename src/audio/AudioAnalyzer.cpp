// AudioAnalyzer.cpp - Audio analysis and texture generation

#include "audio/AudioAnalyzer.h"
#include "audio/AudioCapture.h"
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

    const bool live = m_capture && m_capture->isCapturing();
    if (live) {
        m_capture->getBuffer(m_left, m_right);
        m_sampleRate = static_cast<float>(m_capture->getSampleRate());
    } else {
        m_left.assign(m_fftSize, 0.0f);
        m_right.assign(m_fftSize, 0.0f);
    }
    m_monoBuf.resize(m_left.size());
    for (size_t i = 0; i < m_left.size(); i++) m_monoBuf[i] = 0.5f * (m_left[i] + m_right[i]);

    analyze(m_mono, m_monoBuf, m_sampleRate);
    analyze(m_source[0], m_left, m_sampleRate);
    analyze(m_source[1], m_right, m_sampleRate);

    auto band = [&](float lo, float hi) { return toLevel(20.0f * std::log10(m_mono.fft->getBandLevel(lo, hi) + 1e-9f), m_rangeDb); };
    m_bass = band(60.0f, 250.0f);
    m_mid = band(500.0f, 2000.0f);
    m_high = band(4000.0f, 16000.0f);
    static const float kEdges[9] = {20.0f, 60.0f, 250.0f, 500.0f, 2000.0f, 4000.0f, 6000.0f, 12000.0f, 20000.0f};
    for (int b = 0; b < 8; b++) m_bands[b] = band(kEdges[b], kEdges[b + 1]);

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
    m_volume = live ? std::min(1.0f, m_capture->getRMSLevel() * 3.0f) : m_volume * 0.9f;

    m_beatCooldown = std::max(0.0f, m_beatCooldown - deltaTime);
    m_beatDetected = m_bass > 0.2f && m_bass > m_beatAverage * m_beatThreshold && m_beatCooldown <= 0.0f;
    if (m_beatDetected) m_beatCooldown = 0.15f;
    m_beatAverage = m_beatAverage * 0.95f + m_bass * 0.05f;
}

void AudioAnalyzer::setSmoothing(float smoothing) {
    m_smoothing = smoothing;
    if (m_mono.fft) m_mono.fft->setSmoothing(smoothing);
    for (auto& c : m_source) if (c.fft) c.fft->setSmoothing(smoothing);
}

} // namespace Fractal
