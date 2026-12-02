// TemplatesWindow.h - Built-in starter templates & Keyboard Shortcuts reference window

#pragma once

namespace Fractal {

class Application;

class TemplatesWindow {
public:
    void renderTemplates(Application& app, bool& open);
    void renderShortcuts(bool& open);
};

} // namespace Fractal
