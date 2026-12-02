// SimulationModules.h - GPU Feedback, Fluid, ReactionDiffusion, OpticalFlow, Curves, LUT, ImageAnalyze, Palette

#pragma once

#include "modules/Module.h"
#include <array>
#include <memory>
#include <string>
#include <vector>

namespace Fractal {

class FeedbackModule : public Module {
public:
    FeedbackModule();
    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;
    void shutdown() override;
private:
    std::unique_ptr<RenderTarget> m_ping[2];
    int m_front = 0;
    bool m_hasHistory = false;
};

class FluidModule : public Module {
public:
    FluidModule();
    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;
    void shutdown() override;
private:
    void resetSim();
    std::unique_ptr<RenderTarget> m_vel[2];
    std::unique_ptr<RenderTarget> m_dye[2];
    std::unique_ptr<RenderTarget> m_div;
    std::unique_ptr<RenderTarget> m_press[2];
    std::unique_ptr<ShaderProgram> m_splatShader;
    std::unique_ptr<ShaderProgram> m_advectShader;
    std::unique_ptr<ShaderProgram> m_divShader;
    std::unique_ptr<ShaderProgram> m_jacobiShader;
    std::unique_ptr<ShaderProgram> m_gradShader;
    std::unique_ptr<ShaderProgram> m_vortShader;
    std::unique_ptr<ShaderProgram> m_displayShader;
    int m_simW = 256, m_simH = 144;
    bool m_needsSeed = true;
};

class ReactionDiffusionModule : public Module {
public:
    ReactionDiffusionModule();
    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;
    void shutdown() override;
private:
    void seedPattern();
    std::unique_ptr<RenderTarget> m_state[2];
    std::unique_ptr<ShaderProgram> m_seedShader;
    std::unique_ptr<ShaderProgram> m_stepShader;
    std::unique_ptr<ShaderProgram> m_displayShader;
    int m_front = 0;
    int m_lastPreset = -1;
    bool m_needsSeed = true;
};

class OpticalFlowModule : public Module {
public:
    OpticalFlowModule();
    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;
    void shutdown() override;
private:
    std::unique_ptr<RenderTarget> m_prevFrame;
    std::unique_ptr<RenderTarget> m_flowAccum[2];
    int m_front = 0;
    bool m_hasPrev = false;
};

class CurvesModule : public Module {
public:
    CurvesModule();
    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;
    void shutdown() override;
private:
    void rebuildLUT();
    uint32_t m_lutTex = 0;
    float m_lastHash = -999.0f;
};

class LUTModule : public Module {
public:
    LUTModule();
    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;
    void shutdown() override;
private:
    bool loadCubeFile(const std::string& path);
    void buildBuiltinLook(int lookIndex);
    uint32_t m_lut3D = 0;
    int m_lutSize = 16;
    std::string m_loadedFile;
    int m_loadedLook = -1;
};

class ImageAnalyzeModule : public Module {
public:
    ImageAnalyzeModule();
    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;
    void shutdown() override;
    int getPassthroughInput() const override { return 0; }
    float getLastLuma() const { return m_luma; }
    float getLastMotion() const { return m_motion; }
private:
    std::unique_ptr<RenderTarget> m_tiny;
    std::vector<uint8_t> m_currPx;
    std::vector<uint8_t> m_prevPx;
    float m_luma = 0.0f;
    float m_motion = 0.0f;
};

class PaletteModule : public Module {
public:
    PaletteModule();
    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;
    void shutdown() override;
private:
    void extractPalette(uint32_t tex, Renderer* renderer);
    std::unique_ptr<RenderTarget> m_tiny;
    std::vector<uint8_t> m_px;
    std::array<float, 15> m_colors{};
    int m_frameSkip = 0;
};

} // namespace Fractal
