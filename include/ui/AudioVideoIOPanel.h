// AudioVideoIOPanel.h - Unified Audio (System Loopback + Devices) & Video Input/Output manager

#pragma once

#include "audio/AudioCapture.h"
#include <string>
#include <vector>

namespace Fractal {

class Application;

class AudioVideoIOPanel {
public:
    void render(Application& app, bool& open);
    void refreshAll(Application& app);

private:
    void renderAudioTab(Application& app);
    void renderVideoInputTab(Application& app);
    void renderVideoOutputTab(Application& app);

    bool m_cacheInitialized = false;
    std::vector<AudioDeviceInfo> m_loopbackDevices;
    std::vector<AudioDeviceInfo> m_captureDevices;
    std::vector<std::string> m_videoCaptureDevices;
    std::vector<std::string> m_spoutSenders;
    char m_streamUrl[1024] = {};
    int m_recFps = 30;
};

} // namespace Fractal
