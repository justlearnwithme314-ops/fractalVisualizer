// Visual3DModules.h - AudioTexture, AudioMeter, AudioRibbon, ParticleSystem, ProximityLines, Primitives3D, Ocean

#pragma once

#include "modules/Module.h"
#include <cstdint>
#include <vector>

namespace Fractal {

// 2D GPU Audio Spectrogram / Polar Spectrum / Oscilloscope
class AudioTextureModule : public Module {
public:
    AudioTextureModule();
    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;
    void shutdown() override;
private:
    uint32_t m_historyTex = 0;
    std::vector<float> m_rowBuf;
    int m_rows = 128;
    int m_cols = 256;
    int m_writeRow = 0;
};

// Broadcast 8-Band LED Spectrum + Stereo Peak/RMS VU + Beat Indicator
class AudioMeterModule : public Module {
public:
    AudioMeterModule();
    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;
    void shutdown() override;
private:
    float m_peaks[8] = {};
    float m_vuPeak[2] = {};
    uint32_t m_vao = 0, m_vbo = 0;
};

// 3D Flowing Audio-Reactive Ribbon Mesh
class AudioRibbonModule : public Module {
public:
    AudioRibbonModule();
    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;
    void shutdown() override;
    bool isGeometrySource() const override { return true; }
    void drawGeometry(Renderer* renderer, GeoState& state, float time) override;
private:
    static constexpr int kSlices = 48;
    static constexpr int kCols = 48;
    std::vector<std::vector<float>> m_history;
    std::vector<float> m_verts;
    uint32_t m_vao = 0, m_vbo = 0;
    int m_lastFrame = -1;
};

// 3D Particle System with Sphere/Ring/Point/Box emitters and beat burst
class ParticleSystemModule : public Module {
public:
    ParticleSystemModule();
    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;
    void shutdown() override;
    bool isGeometrySource() const override { return true; }
    void drawGeometry(Renderer* renderer, GeoState& state, float time) override;
private:
    struct Particle {
        float x, y, z;
        float vx, vy, vz;
        float life, maxLife;
    };
    void simulate(float dt, float time);
    void spawnOne(int emitter, float speed, float spread, float life);
    std::vector<Particle> m_particles;
    std::vector<float> m_verts;
    uint32_t m_vao = 0, m_vbo = 0;
    unsigned m_seed = 4242u;
    float m_carry = 0.0f;
    int m_lastFrame = -1;
};

// 3D Animated Plexus / Constellation Proximity Lines
class ProximityLinesModule : public Module {
public:
    ProximityLinesModule();
    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;
    void shutdown() override;
    bool isGeometrySource() const override { return true; }
    void drawGeometry(Renderer* renderer, GeoState& state, float time) override;
private:
    struct NodePt { float x, y, z, vx, vy, vz; };
    void ensureNodes(int count, float spread);
    std::vector<NodePt> m_nodes;
    std::vector<float> m_lineVerts;
    std::vector<float> m_dotVerts;
    uint32_t m_vao = 0, m_vbo = 0;
    float m_lastSpread = 1.0f;
    int m_lastFrame = -1;
};

// Procedural 3D Primitives (Sphere, Torus, TorusKnot, Cylinder, Cone, Plane, Icosahedron)
class Primitives3DModule : public Module {
public:
    Primitives3DModule();
    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;
    void shutdown() override;
    bool isGeometrySource() const override { return true; }
    void drawGeometry(Renderer* renderer, GeoState& state, float time) override;
private:
    void rebuildMesh(int shape, int detail, float displace, float freq, float time);
    uint32_t m_vao = 0, m_vbo = 0;
    int m_vertCount = 0;
    int m_lastShape = -1, m_lastDetail = -1;
    std::vector<float> m_verts;
};

// Procedural Gerstner-wave 3D Ocean Surface
class OceanModule : public Module {
public:
    OceanModule();
    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;
    void shutdown() override;
    bool isGeometrySource() const override { return true; }
    void drawGeometry(Renderer* renderer, GeoState& state, float time) override;
private:
    void rebuildGrid(int gridSize, float waveH, float chop, float time);
    uint32_t m_vao = 0, m_vbo = 0;
    int m_vertCount = 0;
    std::vector<float> m_verts;
};

} // namespace Fractal
