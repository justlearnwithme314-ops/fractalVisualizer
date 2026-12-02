// AudioCapture.cpp - PortAudio-based audio capture

#include "audio/AudioCapture.h"

#include <iostream>
#include <cstring>
#include <cmath>
#include <algorithm>

#ifdef FRACTAL_HAS_PORTAUDIO
#include <portaudio.h>
#endif

namespace Fractal {

AudioCapture::AudioCapture() = default;

AudioCapture::~AudioCapture() {
    shutdown();
}

#ifdef FRACTAL_HAS_PORTAUDIO

static int paCallback(const void* inputBuffer, void* /*outputBuffer*/,
                      unsigned long framesPerBuffer,
                      const PaStreamCallbackTimeInfo* /*timeInfo*/,
                      PaStreamCallbackFlags /*statusFlags*/,
                      void* userData) {
    if (inputBuffer) {
        static_cast<AudioCapture*>(userData)->processInput(static_cast<const float*>(inputBuffer), framesPerBuffer);
    }
    return paContinue;
}

bool AudioCapture::initialize() {
    PaError err = Pa_Initialize();
    if (err != paNoError) {
        std::cerr << "[AudioCapture] PortAudio init failed: " << Pa_GetErrorText(err) << std::endl;
        return false;
    }
    m_initialized = true;
    return true;
}

void AudioCapture::shutdown() {
    stopCapture();
    if (m_initialized) {
        Pa_Terminate();
        m_initialized = false;
    }
}

std::vector<AudioDeviceInfo> AudioCapture::getDeviceList() const {
    std::vector<AudioDeviceInfo> devices;
    if (!m_initialized) return devices;

    const int defaultIn = Pa_GetDefaultInputDevice();
    const int numDevices = Pa_GetDeviceCount();
    for (int i = 0; i < numDevices; i++) {
        const PaDeviceInfo* info = Pa_GetDeviceInfo(i);
        if (!info || info->maxInputChannels <= 0) continue;
        AudioDeviceInfo dev;
        dev.index = i;
        dev.name = info->name ? info->name : "?";
        const PaHostApiInfo* api = Pa_GetHostApiInfo(info->hostApi);
        dev.hostApi = api && api->name ? api->name : "";
        dev.maxChannels = info->maxInputChannels;
        dev.defaultSampleRate = info->defaultSampleRate;
        dev.isDefault = (i == defaultIn);
        devices.push_back(dev);
    }
    return devices;
}

int AudioCapture::getDefaultDevice() const {
    return m_initialized ? Pa_GetDefaultInputDevice() : -1;
}

bool AudioCapture::startCapture(int deviceIndex, int sampleRate, int bufferSize) {
    if (!m_initialized) return false;
    stopCapture();

    if (deviceIndex < 0) deviceIndex = Pa_GetDefaultInputDevice();
    const PaDeviceInfo* info = deviceIndex >= 0 ? Pa_GetDeviceInfo(deviceIndex) : nullptr;
    if (!info || info->maxInputChannels <= 0) {
        std::cerr << "[AudioCapture] No usable input device" << std::endl;
        return false;
    }

    m_bufferSize = bufferSize;
    m_channelCount = std::min(2, info->maxInputChannels);
    {
        std::lock_guard<std::mutex> lock(m_bufferMutex);
        m_bufferLeft.assign(bufferSize, 0.0f);
        m_bufferRight.assign(bufferSize, 0.0f);
    }

    PaStreamParameters inputParams{};
    inputParams.device = deviceIndex;
    inputParams.channelCount = m_channelCount;
    inputParams.sampleFormat = paFloat32;
    inputParams.suggestedLatency = info->defaultLowInputLatency;
    inputParams.hostApiSpecificStreamInfo = nullptr;

    // Try the requested rate first, then the device's native rate
    double rates[2] = {static_cast<double>(sampleRate), info->defaultSampleRate};
    PaError err = paInvalidSampleRate;
    for (double rate : rates) {
        err = Pa_OpenStream(&m_stream, &inputParams, nullptr, rate, 256, paClipOff, paCallback, this);
        if (err == paNoError) {
            m_sampleRate = static_cast<int>(rate);
            break;
        }
    }
    if (err != paNoError) {
        std::cerr << "[AudioCapture] Failed to open stream: " << Pa_GetErrorText(err) << std::endl;
        m_stream = nullptr;
        return false;
    }

    err = Pa_StartStream(m_stream);
    if (err != paNoError) {
        std::cerr << "[AudioCapture] Failed to start stream: " << Pa_GetErrorText(err) << std::endl;
        Pa_CloseStream(m_stream);
        m_stream = nullptr;
        return false;
    }

    m_capturing = true;
    m_currentDevice = deviceIndex;
    m_currentDeviceName = info->name ? info->name : "?";
    std::cout << "[AudioCapture] Capturing from: " << m_currentDeviceName
              << " (" << m_sampleRate << " Hz, " << m_channelCount << " ch)" << std::endl;
    return true;
}

void AudioCapture::stopCapture() {
    if (m_stream) {
        Pa_StopStream(m_stream);
        Pa_CloseStream(m_stream);
        m_stream = nullptr;
    }
    m_capturing = false;
    m_currentDevice = -1;
    m_currentDeviceName.clear();
    m_peakLevel.store(0.0f);
    m_rmsLevel.store(0.0f);
}

#else   // ------------------------------------------------- no PortAudio

bool AudioCapture::initialize() {
    std::cerr << "[AudioCapture] Built without PortAudio - audio input disabled" << std::endl;
    return false;
}
void AudioCapture::shutdown() {}
std::vector<AudioDeviceInfo> AudioCapture::getDeviceList() const { return {}; }
int AudioCapture::getDefaultDevice() const { return -1; }
bool AudioCapture::startCapture(int, int, int) { return false; }
void AudioCapture::stopCapture() {}

#endif

void AudioCapture::getBuffer(std::vector<float>& left, std::vector<float>& right) {
    std::lock_guard<std::mutex> lock(m_bufferMutex);
    left = m_bufferLeft;
    right = m_bufferRight;
}

void AudioCapture::processInput(const float* input, unsigned long frames) {
    const float gain = m_gain.load();
    const int ch = m_channelCount;
    float peak = 0.0f;
    float rmsSum = 0.0f;

    std::lock_guard<std::mutex> lock(m_bufferMutex);
    const size_t size = m_bufferLeft.size();
    if (size == 0) return;
    const size_t n = std::min<size_t>(frames, size);
    const size_t skip = frames - n;   // only keep the newest samples

    // Shift history left and append the new samples at the end
    std::memmove(m_bufferLeft.data(), m_bufferLeft.data() + n, (size - n) * sizeof(float));
    std::memmove(m_bufferRight.data(), m_bufferRight.data() + n, (size - n) * sizeof(float));
    for (size_t i = 0; i < n; i++) {
        const size_t f = skip + i;
        float l = input[f * ch] * gain;
        float r = (ch > 1 ? input[f * ch + 1] : input[f * ch]) * gain;
        m_bufferLeft[size - n + i] = l;
        m_bufferRight[size - n + i] = r;

        float mono = 0.5f * (l + r);
        peak = std::max(peak, std::fabs(mono));
        rmsSum += mono * mono;
    }

    m_peakLevel.store(peak);
    m_rmsLevel.store(n ? std::sqrt(rmsSum / n) : 0.0f);
}

} // namespace Fractal
