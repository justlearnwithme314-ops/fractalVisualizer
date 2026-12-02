// Geometry3DModules.h - Geometry/Starfield and Geometry/Model (3D geometry
// sources; place/rotate them with Transforms, enable occlusion with DepthTest)

#pragma once

#include "modules/Module.h"
#include <vector>

namespace Fractal {

class StarfieldModule : public Module {
public:
    StarfieldModule();
    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;
    void shutdown() override;
    bool isGeometrySource() const override { return true; }
    void drawGeometry(Renderer* renderer, GeoState& state, float time) override;
private:
    void simulate(float dt);
    struct Star { float x, y, z; };
    std::vector<Star> m_stars;
    std::vector<float> m_verts;
    float m_spawnCarry = 0.0f;
    int m_lastFrame = -1;
    uint32_t m_vao = 0, m_vbo = 0;
    unsigned m_seed = 1;
};

// Wavefront .obj model. Input 1 (optional) textures it using the OBJ uvs.
class ModelModule : public Module {
public:
    ModelModule();
    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;
    void shutdown() override;
    bool isGeometrySource() const override { return true; }
    void drawGeometry(Renderer* renderer, GeoState& state, float time) override;
private:
    bool loadOBJ(const std::string& path);
    void buildDefaultCube();
    void upload(const std::vector<float>& verts);
    void reloadIfNeeded();

    std::string m_loadedPath;
    bool m_loadedCenter = true, m_loadedScale = true;
    uint32_t m_vao = 0, m_vbo = 0;
    int m_vertexCount = 0;
    std::vector<float> m_raw;   // as read from the file
};

} // namespace Fractal
