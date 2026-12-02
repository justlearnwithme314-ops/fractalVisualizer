// ModMatrixPanel.h - Unified Modulation Matrix panel (Shift+M)

#pragma once

namespace Fractal {

class Application;
class Module;

class ModMatrixPanel {
public:
    void render(Application& app, Module*& selected, bool& open);
};

} // namespace Fractal
