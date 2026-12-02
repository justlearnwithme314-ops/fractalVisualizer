// PresetsPanel.h - Hot-loadable disk presets, 10 Quick Slots (F1..F10), & Scene Transitions (Shift+B)

#pragma once

namespace Fractal {

class Application;

class PresetsPanel {
public:
    void render(Application& app, bool& open);
};

} // namespace Fractal
