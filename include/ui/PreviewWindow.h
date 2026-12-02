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
    bool m_showSelected = true;
};

} // namespace Fractal
