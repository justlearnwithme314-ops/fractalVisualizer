// FFTProcessor.h - Fast Fourier Transform for audio spectrum analysis

#pragma once

#include <vector>

namespace Fractal {

// Radix-2 Cooley-Tukey FFT with Hann window and exponential smoothing.
class FFTProcessor {
public:
    explicit FFTProcessor(int fftSize = 1024);   // must be a power of 2
    ~FFTProcessor();

    // Process the last fftSize samples (zero-padded if fewer)
    void process(const float* samples, int numSamples);

    // Linear magnitude spectrum, fftSize/2 bins
    const std::vector<float>& getMagnitude() const { return m_magnitude; }
    const std::vector<float>& getSmoothedMagnitude() const { return m_smoothedMagnitude; }

    // RMS of smoothed magnitudes in a frequency range (Hz)
    float getBandLevel(float lowHz, float highHz) const;
    float getSubBass() const  { return getBandLevel(20.0f, 60.0f); }
    float getBass() const     { return getBandLevel(60.0f, 250.0f); }
    float getLowMid() const   { return getBandLevel(250.0f, 500.0f); }
    float getMid() const      { return getBandLevel(500.0f, 2000.0f); }
    float getHighMid() const  { return getBandLevel(2000.0f, 4000.0f); }
    float getHigh() const     { return getBandLevel(4000.0f, 16000.0f); }

    int getFFTSize() const { return m_fftSize; }
    int getSpectrumSize() const { return m_fftSize / 2; }
    void setSampleRate(float rate) { m_sampleRate = rate; }
    float getSampleRate() const { return m_sampleRate; }

    void setSmoothing(float smoothing) { m_smoothing = smoothing; }
    float getSmoothing() const { return m_smoothing; }

private:
    static void cooleyTukeyFFT(float* real, float* imag, int n);

    int m_fftSize;
    float m_sampleRate = 44100.0f;
    float m_smoothing = 0.6f;

    std::vector<float> m_window;
    std::vector<float> m_real;
    std::vector<float> m_imag;
    std::vector<float> m_magnitude;
    std::vector<float> m_smoothedMagnitude;
};

} // namespace Fractal
