// AudioCapture.h - Audio input device capture using PortAudio

#pragma once

#include <string>
#include <vector>
#include <mutex>
#include <atomic>

namespace Fractal {

struct AudioDeviceInfo {
    int index = -1;
    std::string name;
    std::string hostApi;
    int maxChannels = 0;
    double defaultSampleRate = 44100.0;
    bool isDefault = false;
};

class AudioCapture {
public:
    AudioCapture();
    ~AudioCapture();

    bool initialize();
    void shutdown();
    bool isAvailable() const { return m_initialized; }

    std::vector<AudioDeviceInfo> getDeviceList() const;
    int getDefaultDevice() const;

    // deviceIndex < 0 = system default input
    bool startCapture(int deviceIndex = -1, int sampleRate = 44100, int bufferSize = 2048);
    void stopCapture();
    bool isCapturing() const { return m_capturing; }
    int getCurrentDevice() const { return m_currentDevice; }
    const std::string& getCurrentDeviceName() const { return m_currentDeviceName; }

    // Thread-safe copy of the most recent bufferSize samples per channel
    void getBuffer(std::vector<float>& left, std::vector<float>& right);

    int getSampleRate() const { return m_sampleRate; }
    int getBufferSize() const { return m_bufferSize; }

    float getPeakLevel() const { return m_peakLevel.load(); }
    float getRMSLevel() const { return m_rmsLevel.load(); }

    void setGain(float gain) { m_gain.store(gain); }
    float getGain() const { return m_gain.load(); }

    // Called from the PortAudio thread
    void processInput(const float* input, unsigned long frames);

private:
    void* m_stream = nullptr;   // PaStream*
    bool m_initialized = false;
    bool m_capturing = false;
    int m_currentDevice = -1;
    std::string m_currentDeviceName;

    int m_sampleRate = 44100;
    int m_bufferSize = 2048;
    int m_channelCount = 2;

    std::mutex m_bufferMutex;
    std::vector<float> m_bufferLeft;    // rolling history, newest at the end
    std::vector<float> m_bufferRight;

    std::atomic<float> m_peakLevel{0.0f};
    std::atomic<float> m_rmsLevel{0.0f};
    std::atomic<float> m_gain{1.0f};
};

} // namespace Fractal
