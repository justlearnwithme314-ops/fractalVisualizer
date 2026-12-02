// AudioCapture.cpp - PortAudio-based audio capture

#include "audio/AudioCapture.h"

#include <iostream>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <condition_variable>

#ifdef FRACTAL_HAS_PORTAUDIO
#include <portaudio.h>
#endif

#ifdef _WIN32
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#endif

namespace Fractal {

AudioCapture::AudioCapture() = default;

AudioCapture::~AudioCapture() {
    shutdown();
}

#ifdef _WIN32

static const PROPERTYKEY kPKeyDeviceFriendlyName = {
    { 0xa45c254e, 0xdf1c, 0x4efd, { 0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0 } },
    14
};
static const GUID kSubFormatFloat = {
    0x00000003, 0x0000, 0x0010, { 0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71 }
};
static const GUID kSubFormatPcm = {
    0x00000001, 0x0000, 0x0010, { 0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71 }
};

static std::string wideToUtf8(const wchar_t* ws) {
    if (!ws || !*ws) return {};
    int len = WideCharToMultiByte(CP_UTF8, 0, ws, -1, nullptr, 0, nullptr, nullptr);
    if (len <= 1) return {};
    std::string out(static_cast<size_t>(len - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, ws, -1, &out[0], len, nullptr, nullptr);
    return out;
}

static std::wstring utf8ToWide(const std::string& s) {
    if (s.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (len <= 1) return {};
    std::wstring out(static_cast<size_t>(len - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &out[0], len);
    return out;
}

static std::string queryDeviceFriendlyName(IMMDevice* dev) {
    if (!dev) return {};
    std::string name = "System Output";
    IPropertyStore* props = nullptr;
    if (SUCCEEDED(dev->OpenPropertyStore(STGM_READ, &props)) && props) {
        PROPVARIANT var;
        PropVariantInit(&var);
        if (SUCCEEDED(props->GetValue(kPKeyDeviceFriendlyName, &var)) &&
            var.vt == VT_LPWSTR && var.pwszVal) {
            std::string utf8 = wideToUtf8(var.pwszVal);
            if (!utf8.empty()) name = std::move(utf8);
        }
        PropVariantClear(&var);
        props->Release();
    }
    return name;
}

static std::string queryDeviceId(IMMDevice* dev) {
    if (!dev) return {};
    LPWSTR wid = nullptr;
    std::string out;
    if (SUCCEEDED(dev->GetId(&wid)) && wid) {
        out = wideToUtf8(wid);
        CoTaskMemFree(wid);
    }
    return out;
}

static bool classifyWaveFormat(const WAVEFORMATEX* wfex, bool& isFloat, int& bitsPerSample) {
    if (!wfex) return false;
    bitsPerSample = wfex->wBitsPerSample;
    if (wfex->wFormatTag == WAVE_FORMAT_IEEE_FLOAT) {
        isFloat = true;
        return bitsPerSample == 32;
    }
    if (wfex->wFormatTag == WAVE_FORMAT_PCM) {
        isFloat = false;
        return bitsPerSample == 16 || bitsPerSample == 24 || bitsPerSample == 32;
    }
    if (wfex->wFormatTag == WAVE_FORMAT_EXTENSIBLE && wfex->cbSize >= 22) {
        const auto* ext = reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(wfex);
        if (std::memcmp(&ext->SubFormat, &kSubFormatFloat, sizeof(GUID)) == 0) {
            isFloat = true;
            return bitsPerSample == 32;
        }
        if (std::memcmp(&ext->SubFormat, &kSubFormatPcm, sizeof(GUID)) == 0) {
            isFloat = false;
            return bitsPerSample == 16 || bitsPerSample == 24 || bitsPerSample == 32;
        }
    }
    return false;
}

bool AudioCapture::isSystemLoopbackSupported() { return true; }

std::vector<AudioDeviceInfo> AudioCapture::getLoopbackDeviceList() const {
    std::vector<AudioDeviceInfo> list;

    AudioDeviceInfo defEntry;
    defEntry.index = kSystemLoopbackDefaultIndex;
    defEntry.name = "System Audio (Default Output)";
    defEntry.hostApi = "WASAPI Loopback";
    defEntry.maxChannels = 2;
    defEntry.defaultSampleRate = 48000.0;
    defEntry.isDefault = true;
    defEntry.isLoopback = true;
    list.push_back(std::move(defEntry));

    HRESULT coHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool didInit = SUCCEEDED(coHr);

    IMMDeviceEnumerator* enumerator = nullptr;
    HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                  __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(&enumerator));
    if (SUCCEEDED(hr) && enumerator) {
        std::string defaultId;
        IMMDevice* defDev = nullptr;
        if (SUCCEEDED(enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &defDev)) && defDev) {
            defaultId = queryDeviceId(defDev);
            defDev->Release();
        }

        IMMDeviceCollection* col = nullptr;
        if (SUCCEEDED(enumerator->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &col)) && col) {
            UINT count = 0;
            col->GetCount(&count);
            for (UINT i = 0; i < count; i++) {
                IMMDevice* dev = nullptr;
                if (SUCCEEDED(col->Item(i, &dev)) && dev) {
                    AudioDeviceInfo entry;
                    entry.index = kSystemLoopbackBaseIndex + static_cast<int>(i);
                    entry.name = queryDeviceFriendlyName(dev);
                    entry.hostApi = "WASAPI Loopback";
                    entry.maxChannels = 2;
                    entry.defaultSampleRate = 48000.0;
                    entry.endpointId = queryDeviceId(dev);
                    entry.isDefault = (!defaultId.empty() && entry.endpointId == defaultId);
                    entry.isLoopback = true;
                    list.push_back(std::move(entry));
                    dev->Release();
                }
            }
            col->Release();
        }
        enumerator->Release();
    }

    if (didInit) CoUninitialize();
    return list;
}

bool AudioCapture::startSystemLoopback(const std::string& endpointId, int bufferSize) {
    stopCapture();

    int assignedIdx = kSystemLoopbackDefaultIndex;
    if (!endpointId.empty()) {
        assignedIdx = kSystemLoopbackBaseIndex;
        for (const auto& d : getLoopbackDeviceList()) {
            if (d.endpointId == endpointId) {
                assignedIdx = d.index;
                break;
            }
        }
    }

    m_bufferSize = bufferSize;
    m_channelCount = 2;
    {
        std::lock_guard<std::mutex> lock(m_bufferMutex);
        m_bufferLeft.assign(bufferSize, 0.0f);
        m_bufferRight.assign(bufferSize, 0.0f);
    }

    m_loopbackStop.store(false);

    std::mutex initMtx;
    std::condition_variable initCv;
    bool initDone = false;
    bool initOk = false;
    int initRate = 48000;
    std::string initName = "System Audio";

    m_loopbackThread = std::thread([this, endpointId, &initMtx, &initCv, &initDone, &initOk, &initRate, &initName]() {
        HRESULT coHr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        const bool didCo = SUCCEEDED(coHr);

        IMMDeviceEnumerator* enumerator = nullptr;
        IMMDevice* device = nullptr;
        IAudioClient* audioClient = nullptr;
        IAudioCaptureClient* captureClient = nullptr;
        WAVEFORMATEX* wfex = nullptr;
        bool isFloat = true;
        int bitsPerSample = 32;
        bool started = false;
        std::string friendly;

        auto signalInit = [&](bool ok, int rate, const std::string& nm) {
            std::lock_guard<std::mutex> lk(initMtx);
            initOk = ok;
            initRate = rate;
            initName = nm;
            initDone = true;
            initCv.notify_one();
        };

        HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                      __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(&enumerator));
        if (SUCCEEDED(hr) && enumerator) {
            if (endpointId.empty()) {
                hr = enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device);
            } else {
                std::wstring wid = utf8ToWide(endpointId);
                hr = enumerator->GetDevice(wid.c_str(), &device);
            }
        }
        if (SUCCEEDED(hr) && device) {
            friendly = queryDeviceFriendlyName(device);
            hr = device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&audioClient));
        }
        if (SUCCEEDED(hr) && audioClient) {
            hr = audioClient->GetMixFormat(&wfex);
        }
        if (SUCCEEDED(hr) && wfex && classifyWaveFormat(wfex, isFloat, bitsPerSample)) {
            const REFERENCE_TIME bufferDur = 200000; // 20 ms
            hr = audioClient->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK,
                                         bufferDur, 0, wfex, nullptr);
            if (SUCCEEDED(hr)) {
                hr = audioClient->GetService(__uuidof(IAudioCaptureClient), reinterpret_cast<void**>(&captureClient));
            }
            if (SUCCEEDED(hr) && captureClient) {
                hr = audioClient->Start();
                if (SUCCEEDED(hr)) started = true;
            }
        } else if (SUCCEEDED(hr)) {
            hr = E_NOTIMPL;
        }

        if (!started) {
            std::cerr << "[AudioCapture] WASAPI loopback init failed (hr=0x" << std::hex << hr << std::dec << ")" << std::endl;
            signalInit(false, 48000, "");
        } else {
            const int srcChannels = std::max(1, static_cast<int>(wfex->nChannels));
            const int sampleRate = static_cast<int>(wfex->nSamplesPerSec);
            std::string fullName = endpointId.empty()
                ? ("System: " + friendly)
                : ("Loopback: " + friendly);
            signalInit(true, sampleRate, fullName);

            std::vector<float> stereo;
            std::vector<float> silence(512, 0.0f);
            int idleMs = 0;

            while (!m_loopbackStop.load()) {
                UINT32 packetFrames = 0;
                hr = captureClient->GetNextPacketSize(&packetFrames);
                if (FAILED(hr)) break;

                if (packetFrames == 0) {
                    idleMs += 5;
                    if (idleMs >= 40) {
                        // Decay meters when Windows output stream is completely silent/paused
                        processInput(silence.data(), 256);
                        idleMs = 0;
                    }
                    Sleep(5);
                    continue;
                }
                idleMs = 0;

                while (packetFrames > 0 && !m_loopbackStop.load()) {
                    BYTE* data = nullptr;
                    UINT32 numFrames = 0;
                    DWORD flags = 0;
                    hr = captureClient->GetBuffer(&data, &numFrames, &flags, nullptr, nullptr);
                    if (FAILED(hr)) break;

                    if (numFrames > 0) {
                        stereo.resize(static_cast<size_t>(numFrames) * 2);
                        if ((flags & AUDCLNT_BUFFERFLAGS_SILENT) || !data) {
                            std::fill(stereo.begin(), stereo.end(), 0.0f);
                        } else if (isFloat && bitsPerSample == 32) {
                            const float* f = reinterpret_cast<const float*>(data);
                            for (UINT32 i = 0; i < numFrames; i++) {
                                float l = f[i * srcChannels];
                                float r = (srcChannels > 1) ? f[i * srcChannels + 1] : l;
                                stereo[i * 2] = l;
                                stereo[i * 2 + 1] = r;
                            }
                        } else if (!isFloat && bitsPerSample == 16) {
                            const int16_t* s = reinterpret_cast<const int16_t*>(data);
                            for (UINT32 i = 0; i < numFrames; i++) {
                                float l = static_cast<float>(s[i * srcChannels]) / 32768.0f;
                                float r = (srcChannels > 1) ? static_cast<float>(s[i * srcChannels + 1]) / 32768.0f : l;
                                stereo[i * 2] = l;
                                stereo[i * 2 + 1] = r;
                            }
                        } else if (!isFloat && bitsPerSample == 24) {
                            const uint8_t* b = reinterpret_cast<const uint8_t*>(data);
                            const size_t stride = static_cast<size_t>(srcChannels) * 3;
                            auto read24 = [](const uint8_t* p) -> float {
                                int32_t v = (static_cast<int32_t>(p[0]) << 8) |
                                            (static_cast<int32_t>(p[1]) << 16) |
                                            (static_cast<int32_t>(p[2]) << 24);
                                return static_cast<float>(v) / 2147483648.0f;
                            };
                            for (UINT32 i = 0; i < numFrames; i++) {
                                const uint8_t* frame = b + static_cast<size_t>(i) * stride;
                                float l = read24(frame);
                                float r = (srcChannels > 1) ? read24(frame + 3) : l;
                                stereo[i * 2] = l;
                                stereo[i * 2 + 1] = r;
                            }
                        } else if (!isFloat && bitsPerSample == 32) {
                            const int32_t* s = reinterpret_cast<const int32_t*>(data);
                            for (UINT32 i = 0; i < numFrames; i++) {
                                float l = static_cast<float>(static_cast<double>(s[i * srcChannels]) / 2147483648.0);
                                float r = (srcChannels > 1) ? static_cast<float>(static_cast<double>(s[i * srcChannels + 1]) / 2147483648.0) : l;
                                stereo[i * 2] = l;
                                stereo[i * 2 + 1] = r;
                            }
                        }
                        processInput(stereo.data(), numFrames);
                    }

                    captureClient->ReleaseBuffer(numFrames);
                    hr = captureClient->GetNextPacketSize(&packetFrames);
                    if (FAILED(hr)) break;
                }
            }
            audioClient->Stop();
        }

        if (captureClient) captureClient->Release();
        if (audioClient) audioClient->Release();
        if (wfex) CoTaskMemFree(wfex);
        if (device) device->Release();
        if (enumerator) enumerator->Release();
        if (didCo) CoUninitialize();
    });

    {
        std::unique_lock<std::mutex> lk(initMtx);
        initCv.wait(lk, [&]() { return initDone; });
    }

    if (!initOk) {
        m_loopbackStop.store(true);
        if (m_loopbackThread.joinable()) m_loopbackThread.join();
        return false;
    }

    m_sampleRate = initRate;
    m_capturing = true;
    m_loopbackActive.store(true);
    m_currentDevice = assignedIdx;
    m_currentEndpointId = endpointId;
    m_currentDeviceName = initName;
    std::cout << "[AudioCapture] Capturing WASAPI loopback: " << m_currentDeviceName
              << " (" << m_sampleRate << " Hz, 2 ch)" << std::endl;
    return true;
}

#else

bool AudioCapture::isSystemLoopbackSupported() { return false; }
std::vector<AudioDeviceInfo> AudioCapture::getLoopbackDeviceList() const { return {}; }
bool AudioCapture::startSystemLoopback(const std::string&, int) { return false; }

#endif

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
    if (deviceIndex == kSystemLoopbackDefaultIndex) {
        return startSystemLoopback("", bufferSize);
    }
    if (deviceIndex >= kSystemLoopbackBaseIndex) {
        for (const auto& d : getLoopbackDeviceList()) {
            if (d.index == deviceIndex) {
                return startSystemLoopback(d.endpointId, bufferSize);
            }
        }
        return false;
    }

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
    m_loopbackStop.store(true);
    if (m_loopbackThread.joinable()) m_loopbackThread.join();
    m_loopbackActive.store(false);
    m_currentEndpointId.clear();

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
    std::cerr << "[AudioCapture] Built without PortAudio - mic input disabled" << std::endl;
    return isSystemLoopbackSupported();
}
void AudioCapture::shutdown() { stopCapture(); }
std::vector<AudioDeviceInfo> AudioCapture::getDeviceList() const { return {}; }
int AudioCapture::getDefaultDevice() const { return -1; }
bool AudioCapture::startCapture(int deviceIndex, int, int bufferSize) {
    if (deviceIndex == kSystemLoopbackDefaultIndex) {
        return startSystemLoopback("", bufferSize);
    }
    if (deviceIndex >= kSystemLoopbackBaseIndex) {
        for (const auto& d : getLoopbackDeviceList()) {
            if (d.index == deviceIndex) {
                return startSystemLoopback(d.endpointId, bufferSize);
            }
        }
    }
    return false;
}
void AudioCapture::stopCapture() {
    m_loopbackStop.store(true);
    if (m_loopbackThread.joinable()) m_loopbackThread.join();
    m_loopbackActive.store(false);
    m_currentEndpointId.clear();
    m_capturing = false;
    m_currentDevice = -1;
    m_currentDeviceName.clear();
    m_peakLevel.store(0.0f);
    m_rmsLevel.store(0.0f);
}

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
