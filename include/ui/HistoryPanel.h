// HistoryPanel.h - Undo / Redo history browser (Shift+U)

#pragma once

namespace Fractal {

class Application;

class HistoryPanel {
public:
    void render(Application& app, bool& open);
};

} // namespace Fractal
