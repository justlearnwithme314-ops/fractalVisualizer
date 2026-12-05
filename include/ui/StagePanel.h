// StagePanel.h - Live Stage Control Deck (Safety, Dual-Deck Crossfader, Cue List, Overlay, Track Player, Sync & Profiler)

#pragma once

namespace Fractal {

class Application;

class StagePanel {
public:
    void render(Application& app, bool& open);

private:
    int m_scenePadMode = 0; // 0 = Switch Live, 1 = Set Deck A, 2 = Set Deck B
    int m_selectedCue = -1;
    int m_lanMode = 0;
    int m_lanPort = 20808;
    bool m_lanUiInit = false;
};

} // namespace Fractal
