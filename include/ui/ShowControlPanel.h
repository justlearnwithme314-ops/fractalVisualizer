// ShowControlPanel.h - Master VJ controls, Key/MIDI bindings, MIDI I/O & Serial/Arduino forwarder (Shift+K)

#pragma once

namespace Fractal {

class Application;

class ShowControlPanel {
public:
    void render(Application& app, bool& open);
    bool isWaitingForKeyBind() const { return m_waitingKeyIndex >= 0; }
    bool handleKeyCapture(int key, int mods);

private:
    int m_waitingKeyIndex = -1;
};

} // namespace Fractal
