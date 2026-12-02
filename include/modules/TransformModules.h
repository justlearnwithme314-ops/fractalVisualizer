// TransformModules.h - Modules that work on the geometry chain:
//   Transforms (RotateAxis, RotateVector, Scale, Translate), Color (ColorHSB,
//   ColorRGB), Geometry/DepthTest, Effects2D/Array, Special/Iterator,
//   Special/Antialias.
// When their input is a geometry source, they modify the geometry itself
// (matrix, color, depth, repetitions). When the input is an image, the image is
// treated as a flat card filling the frame, so the same chains work for both.

#pragma once

#include "modules/Module.h"
#include "core/MathUtil.h"

namespace Fractal {

class RenderTarget;

enum class TransformType { RotateAxis, RotateVector, Scale, Translate };

// Base for all modules that pass geometry through
class GeometryPassModule : public Module {
public:
    GeometryPassModule(const std::string& name, ModuleCategory category);
    bool passesGeometry() const override { return true; }
    void render(Renderer* renderer, float time) override;
    void drawGeometry(Renderer* renderer, GeoState& state, float time) override;

protected:
    // Change the state / draw. Default forwards to the input.
    virtual void process(Renderer* renderer, GeoState& state, float time) { forward(renderer, state, time); }
    // Draw input 0 with `state` (geometry chain or image card)
    void forward(Renderer* renderer, const GeoState& state, float time);
};

class TransformModule : public GeometryPassModule {
public:
    explicit TransformModule(TransformType type);
protected:
    void process(Renderer* renderer, GeoState& state, float time) override;
private:
    Mat4 matrix() const;
    TransformType m_type;
};

class ColorModule : public GeometryPassModule {
public:
    explicit ColorModule(bool hsb);
protected:
    void process(Renderer* renderer, GeoState& state, float time) override;
private:
    bool m_hsb;
};

class DepthTestModule : public GeometryPassModule {
public:
    DepthTestModule();
protected:
    void process(Renderer* renderer, GeoState& state, float time) override;
};

class ArrayModule : public GeometryPassModule {
public:
    ArrayModule();
protected:
    void process(Renderer* renderer, GeoState& state, float time) override;
};

class IteratorModule : public GeometryPassModule {
public:
    IteratorModule();
protected:
    void process(Renderer* renderer, GeoState& state, float time) override;
};

class AntialiasModule : public GeometryPassModule {
public:
    AntialiasModule();
    ~AntialiasModule() override;
    void render(Renderer* renderer, float time) override;
    void shutdown() override;
private:
    std::unique_ptr<RenderTarget> m_big;
    std::unique_ptr<ShaderProgram> m_fxaa;
};

} // namespace Fractal
