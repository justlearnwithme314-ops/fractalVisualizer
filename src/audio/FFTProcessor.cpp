// FFTProcessor.cpp - FFT analysis with built-in Cooley-Tukey

#include "audio/FFTProcessor.h"
#include <cmath>
#include <algorithm>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace Fractal {

FFTProcessor::FFTProcessor(int fftSize)
    : m_fftSize(fftSize)
{
    m_window.resize(fftSize);
    m_magnitude.assign(fftSize / 2, 0.0f);
    m_smoothedMagnitude.assign(fftSize / 2, 0.0f);
    m_real.resize(fftSize);
    m_imag.resize(fftSize);

    // Hann window
    for (int i = 0; i < fftSize; i++) {
        m_window[i] = 0.5f * (1.0f - cosf(2.0f * static_cast<float>(M_PI) * i / (fftSize - 1)));
    }
}

FFTProcessor::~FFTProcessor() = default;

void FFTProcessor::process(const float* samples, int numSamples) {
    const int n = std::min(numSamples, m_fftSize);
    const int offset = numSamples - n;   // use the newest samples

    for (int i = 0; i < n; i++) {
        m_real[i] = samples[offset + i] * m_window[i];
        m_imag[i] = 0.0f;
    }
    for (int i = n; i < m_fftSize; i++) {
        m_real[i] = 0.0f;
        m_imag[i] = 0.0f;
    }

    cooleyTukeyFFT(m_real.data(), m_imag.data(), m_fftSize);

    // Hann window halves the amplitude -> compensate with 4/N
    const float normFactor = 4.0f / m_fftSize;
    for (int i = 0; i < m_fftSize / 2; i++) {
        float mag = sqrtf(m_real[i] * m_real[i] + m_imag[i] * m_imag[i]) * normFactor;
        m_magnitude[i] = mag;
        // Fast attack, smoothed decay
        float& s = m_smoothedMagnitude[i];
        s = mag > s ? mag : s * m_smoothing + mag * (1.0f - m_smoothing);
    }
}

void FFTProcessor::cooleyTukeyFFT(float* real, float* imag, int n) {
    // Bit-reversal permutation
    int j = 0;
    for (int i = 0; i < n - 1; i++) {
        if (i < j) {
            std::swap(real[i], real[j]);
            std::swap(imag[i], imag[j]);
        }
        int k = n / 2;
        while (k <= j) {
            j -= k;
            k /= 2;
        }
        j += k;
    }

    // Butterflies
    for (int len = 2; len <= n; len *= 2) {
        float angle = -2.0f * static_cast<float>(M_PI) / len;
        float wReal = cosf(angle);
        float wImag = sinf(angle);

        for (int i = 0; i < n; i += len) {
            float curReal = 1.0f;
            float curImag = 0.0f;
            for (int k = 0; k < len / 2; k++) {
                int idx1 = i + k;
                int idx2 = i + k + len / 2;

                float tReal = curReal * real[idx2] - curImag * imag[idx2];
                float tImag = curReal * imag[idx2] + curImag * real[idx2];

                real[idx2] = real[idx1] - tReal;
                imag[idx2] = imag[idx1] - tImag;
                real[idx1] += tReal;
                imag[idx1] += tImag;

                float newCurReal = curReal * wReal - curImag * wImag;
                curImag = curReal * wImag + curImag * wReal;
                curReal = newCurReal;
            }
        }
    }
}

float FFTProcessor::getBandLevel(float lowHz, float highHz) const {
    const float binHz = m_sampleRate / m_fftSize;
    int start = std::max(1, static_cast<int>(lowHz / binHz));
    int end = std::min(static_cast<int>(m_smoothedMagnitude.size()), static_cast<int>(highHz / binHz) + 1);
    if (end <= start) end = std::min(start + 1, static_cast<int>(m_smoothedMagnitude.size()));

    float energy = 0.0f;
    for (int i = start; i < end; i++) {
        energy += m_smoothedMagnitude[i] * m_smoothedMagnitude[i];
    }
    return sqrtf(energy / std::max(1, end - start));
}

} // namespace Fractal
