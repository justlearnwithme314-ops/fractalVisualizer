// PreviewWindow.h - Render output preview

#pragma once

namespace Fractal {

class Application;
class Module;

// Shows the selected module's output (or the scene output) in an ImGui image.
class PreviewWindow {
public:
    PreviewWindow();
    ~PreviewWindow();

    void render(Application& app, Module* selected);

private:
    int m_mode = 0; // 0 = Selected module, 1 = Scene / Master output, 2 = Deck B / Next cue
};

} // namespace Fractal
