// ParameterPanel.h - Module parameter editing UI

#pragma once

namespace Fractal {

class Module;
struct ModuleParameter;

// Displays and edits parameters for the selected module.
// Maps parameter types to ImGui widgets:
//   Float -> slider, Int -> int slider, Bool -> checkbox, Color -> color picker,
//   Point2D -> 2D slider, Enum -> dropdown, Event -> button

class ParameterPanel {
public:
    ParameterPanel();
    ~ParameterPanel();

    void render(Module* module);

private:
    void renderParameter(ModuleParameter& param, float width);
};

} // namespace Fractal
