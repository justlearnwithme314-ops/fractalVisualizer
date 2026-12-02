// PerformancePanel.h - Live Performance macros, XY pads, MIDI learn & 8-band meter (Shift+P)

#pragma once

namespace Fractal {

class Application;

class PerformancePanel {
public:
    void render(Application& app, bool& open);
};

} // namespace Fractal
