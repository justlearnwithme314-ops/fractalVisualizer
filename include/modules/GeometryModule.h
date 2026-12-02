// GeometryModule.h - 2D geometry sources: Polygon, SineWave, Waveform,
// Lissajous, Spectrum. They draw in the shared 3D frame space so Transforms,
// Color modules, DepthTest and Iterator downstream act on the geometry itself.

#pragma once

#include "modules/Module.h"
#include <cstdint>
#include <vector>

namespace Fractal {

enum class GeometryType {
    Polygon,
    Spectrum,
    Waveform,
    SineWave,
    Lissajous
};

class GeometryModule : public Module {
public:
    GeometryModule(GeometryType type, const std::string& name = "Geometry");
    ~GeometryModule() override;

    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;
    void shutdown() override;

    bool isGeometrySource() const override { return true; }
    void drawGeometry(Renderer* renderer, GeoState& state, float time) override;

    GeometryType getGeometryType() const { return m_geometryType; }
    static const char* typeToString(GeometryType type);

private:
    void buildPolygon(float aspect);
    void buildSpectrum(float aspect, float dt);
    void buildWaveform(float aspect);
    void buildSineWave(float aspect);
    void buildLissajous();

    // Geometry helpers (world units: frame height = 2)
    void tri(float x0, float y0, float x1, float y1, float x2, float y2);
    void polyline(const std::vector<float>& xy, float widthPx, bool closed);
    void fillUnder(const std::vector<float>& xy, float baseY);

    const std::vector<float>* waveOf(int source) const;

    GeometryType m_geometryType;
    uint32_t m_vao = 0;
    uint32_t m_vbo = 0;
    std::vector<float> m_tris;   // x, y triangles
    int m_targetHeight = 720;

    std::vector<float> m_spectrumSmoothed;
};

} // namespace Fractal
