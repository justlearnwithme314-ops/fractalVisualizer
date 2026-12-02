// InteractiveModules.h - Live-code GLSL Formula, PaintCanvas, and Sticky Comment node

#pragma once

#include "modules/Module.h"
#include <memory>
#include <string>

namespace Fractal {

class FormulaModule : public Module {
public:
    FormulaModule();
    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;
    void shutdown() override;

    bool compileCode(const std::string& code);
    const std::string& getError() const { return m_error; }
    static const char* presetCode(int index);

private:
    std::string m_compiledCode;
    std::string m_error;
    int m_lastPreset = -1;
};

class PaintCanvasModule : public Module {
public:
    PaintCanvasModule();
    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;
    void shutdown() override;

    // Normalized [0..1] canvas stroke coordinates
    void paintAt(float nx, float ny, bool resetPrev = false);
    void clearCanvas();

private:
    std::unique_ptr<RenderTarget> m_canvas;
    std::unique_ptr<ShaderProgram> m_dabShader;
    std::unique_ptr<ShaderProgram> m_fadeShader;
    float m_prevX = -1.0f, m_prevY = -1.0f;
    struct Dab { float x0, y0, x1, y1; };
    std::vector<Dab> m_pendingDabs;
    bool m_clearRequested = false;
};

class CommentModule : public Module {
public:
    CommentModule();
    void render(Renderer* renderer, float time) override;
};

} // namespace Fractal
