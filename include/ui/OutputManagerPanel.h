// OutputManagerPanel.h - Multi-Screen & Multi-Projector output configuration (Shift+O)

#pragma once

namespace Fractal {

class Application;

class OutputManagerPanel {
public:
    void render(Application& app, bool& open);
};

} // namespace Fractal
