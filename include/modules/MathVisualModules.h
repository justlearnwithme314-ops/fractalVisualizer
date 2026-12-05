// MathVisualModules.h - Laser, Moving-Strobe, Oscilloscope & Math Visualizers:
// BeamStrobe, LaserScope, StrangeAttractor, ParametricMath, Cymatics, FourierEpicycles

#pragma once

#include "modules/Module.h"
#include <cstdint>
#include <vector>

namespace Fractal {

// Moving-point projector "fake strobe" & laser beam scanner
class BeamStrobeModule : public Module {
public:
    BeamStrobeModule();
    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;
};

// Glowing laser soundwave visualizer & XY stereo vectorscope
class LaserScopeModule : public Module {
public:
    LaserScopeModule();
    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;
    void shutdown() override;

private:
    std::vector<float> m_verts;
    uint32_t m_vao = 0, m_vbo = 0;
};

// 3D Strange Attractors (Lorenz, Rossler, Aizawa, Thomas, Halvorsen, Dadras)
class StrangeAttractorModule : public Module {
public:
    StrangeAttractorModule();
    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;
    void shutdown() override;
    bool isGeometrySource() const override { return true; }
    void drawGeometry(Renderer* renderer, GeoState& state, float time) override;

private:
    void rebuildTrail(int model, int count, float chaos, float stepDt, float scale, float displace);
    std::vector<float> m_pts;
    std::vector<float> m_verts;
    uint32_t m_vao = 0, m_vbo = 0;
};

// Parametric & Polar Math Curves (Rose, Maurer Rose, Spirograph, Superformula, Harmonograph, Torus Knot)
class ParametricMathModule : public Module {
public:
    ParametricMathModule();
    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;
    void shutdown() override;

private:
    std::vector<float> m_pts;
    std::vector<float> m_verts;
    uint32_t m_vao = 0, m_vbo = 0;
};

// Mathematical Wave & Complex Analysis Visualizer (Chladni, Interference, Bessel, Domain Coloring, Lattice)
class CymaticsModule : public Module {
public:
    CymaticsModule();
    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;
};

// Rotating Fourier Epicycles + Arm Vectors + Traced Curve (FFT or Analytic Waves)
class FourierEpicyclesModule : public Module {
public:
    FourierEpicyclesModule();
    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;
    void shutdown() override;

private:
    std::vector<float> m_verts;
    uint32_t m_vao = 0, m_vbo = 0;
};

} // namespace Fractal
