// BasicModules.h - Small native modules: Resolution, DepthTest, InputSelector,
//                  Null, Restart

#pragma once

#include "modules/Module.h"

#include <memory>

namespace Fractal {

class RenderTarget;

// Effects2D/Resolution: renders the input into a target of a chosen size
// (lower = chunkier/faster, higher = supersampled), output keeps that size.
class ResolutionModule : public Module {
public:
    ResolutionModule();
    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;
    uint32_t shownTexture() const;
private:
    int m_curW = 0, m_curH = 0;
    bool m_curSmooth = true;
    int m_frameW = 0, m_frameH = 0;
    std::unique_ptr<RenderTarget> m_frameTarget;
};

// Layers/InputSelector: forwards one of 8 inputs (no rendering cost)
class InputSelectorModule : public Module {
public:
    InputSelectorModule();
    void render(Renderer*, float) override {}
    int getPassthroughInput() const override;
};

// Layers/Null: forwards its input unchanged (useful as a patch point)
class NullModule : public Module {
public:
    NullModule();
    void render(Renderer*, float) override {}
    int getPassthroughInput() const override { return 0; }
};

// Special/Restart: restarts the scene clock on a trigger / beat / interval
class RestartModule : public Module {
public:
    RestartModule();
    void render(Renderer* renderer, float time) override;
    int getPassthroughInput() const override { return 0; }
private:
    float m_sinceRestart = 0.0f;
};

// The scene output ("Output" node). Composites every connected input in pin
// order (first pin at the back) with alpha blending. Pins grow as they are used.
class OutputModule : public Module {
public:
    static constexpr int kMaxInputs = 64;
    OutputModule();
    void render(Renderer* renderer, float time) override;
    bool hasDynamicInputs() const override { return true; }
};

// Layers/MultiMix: shows one of its inputs selected by a (fractional) index.
// Smooth crossfades between neighbours, Repeat wraps the index around.
class MultiMixModule : public Module {
public:
    static constexpr int kMaxInputs = 32;
    MultiMixModule();
    void render(Renderer* renderer, float time) override;
    bool hasDynamicInputs() const override { return true; }
};

// Placeholder for a module that could not be created when loading a project
// (missing shader/file, unknown type). Keeps the original data so saving the
// project does not lose it; outputs nothing.
class MissingModule : public Module {
public:
    MissingModule(const std::string& type, const std::string& savedJson);
    void render(Renderer* renderer, float time) override;
    const std::string& savedJson() const { return m_json; }
private:
    std::string m_json;
};

} // namespace Fractal
