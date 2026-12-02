// TransformModules.cpp - Geometry chain modules (see header)

#include "modules/TransformModules.h"
#include "core/GL.h"
#include "core/ShaderProgram.h"
#include "core/RenderTarget.h"
#include "core/Renderer.h"

#include <algorithm>
#include <cmath>
#include <iostream>

namespace Fractal {

// ---------------------------------------------------------------------------
// Image card: draws a texture as a frame-filling quad with a model matrix
// ---------------------------------------------------------------------------

namespace {

const char* kCardVert = R"(#version 330 core
layout(location = 0) in vec2 position;
layout(location = 1) in vec2 texCoord;
uniform mat4 mvp;
uniform float aspect;
out vec2 vUV;
void main() {
    vUV = texCoord;
    gl_Position = mvp * vec4(position.x * aspect, position.y, 0.0, 1.0);
}
)";

const char* kCardFrag = R"(#version 330 core
uniform sampler2D tex;
uniform vec4 color;
uniform int overrideColor;
in vec2 vUV;
out vec4 fragColor;
void main() {
    vec4 c = texture(tex, vUV);
    if (overrideColor == 1) {
        float shape = c.a * max(max(c.r, c.g), c.b);
        fragColor = vec4(color.rgb, color.a * shape);
    } else {
        fragColor = c * color;
    }
}
)";

struct Card {
    std::unique_ptr<ShaderProgram> shader;
    uint32_t vao = 0, vbo = 0;
    bool ready = false;

    void init() {
        if (ready) return;
        shader = std::make_unique<ShaderProgram>();
        shader->compileFromSource(kCardVert, kCardFrag);
        const float v[] = {-1, -1, 0, 0,  1, -1, 1, 0,  -1, 1, 0, 1,  1, 1, 1, 1};
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof(v), v, GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 16, (void*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 16, (void*)8);
        glBindVertexArray(0);
        ready = true;
    }

    void draw(uint32_t tex, const GeoState& st) {
        init();
        if (!tex || !shader || !shader->isValid()) return;
        Mat4 mvp = frameViewProjection(st.width, st.height) * st.model;
        glEnable(GL_BLEND);
        if (st.additive) glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        else glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        shader->bind();
        shader->setMat4("mvp", mvp.m);
        shader->setFloat("aspect", float(st.width) / float(std::max(1, st.height)));
        shader->setVec4("color", st.color[0], st.color[1], st.color[2], st.color[3]);
        shader->setInt("overrideColor", st.colorOverride ? 1 : 0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, tex);
        shader->setInt("tex", 0);
        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        glBindVertexArray(0);
        glBindTexture(GL_TEXTURE_2D, 0);
        shader->unbind();
        glDisable(GL_BLEND);
    }
};

Card& card() {
    static Card c;
    return c;
}

void hsvToRgb(float h, float s, float v, float out[3]) {
    h = h - std::floor(h);
    float r = std::clamp(std::fabs(h * 6.0f - 3.0f) - 1.0f, 0.0f, 1.0f);
    float g = std::clamp(2.0f - std::fabs(h * 6.0f - 2.0f), 0.0f, 1.0f);
    float b = std::clamp(2.0f - std::fabs(h * 6.0f - 4.0f), 0.0f, 1.0f);
    out[0] = v * (1.0f + s * (r - 1.0f));
    out[1] = v * (1.0f + s * (g - 1.0f));
    out[2] = v * (1.0f + s * (b - 1.0f));
}

} // namespace

// ---------------------------------------------------------------------------
// GeometryPassModule
// ---------------------------------------------------------------------------

GeometryPassModule::GeometryPassModule(const std::string& name, ModuleCategory category)
    : Module(name, category)
{
    setInputCount(1);
}

void GeometryPassModule::forward(Renderer* renderer, const GeoState& state, float time) {
    Module* in = getInputModule(0);
    if (in && in != this && in->providesGeometry()) {
        GeoState s = state;
        in->drawGeometry(renderer, s, time);
    } else if (uint32_t tex = getInputTexture(0)) {
        card().draw(tex, state);
    }
}

void GeometryPassModule::drawGeometry(Renderer* renderer, GeoState& state, float time) {
    if (!isPowered()) return;
    applyIterationLinks();
    if (isBypassed()) { forward(renderer, state, time); return; }
    process(renderer, state, time);
}

void GeometryPassModule::render(Renderer* renderer, float time) {
    if (!m_outputTarget) return;
    m_outputTarget->bind();
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    GeoState state;
    state.width = m_outputTarget->getWidth();
    state.height = m_outputTarget->getHeight();
    drawGeometry(renderer, state, time);
    RenderTarget::unbind();
}

// ---------------------------------------------------------------------------
// Transforms
// ---------------------------------------------------------------------------

TransformModule::TransformModule(TransformType type)
    : GeometryPassModule("Transform", ModuleCategory::Transform), m_type(type)
{
    switch (type) {
        case TransformType::RotateAxis:
            m_name = "RotateAxis";
            m_description = "Rotate around the X, Y or Z axis (degrees)";
            addEnum("Axis", 2, {"X-Axis", "Y-Axis", "Z-Axis"});
            addFloat("Angle", 0.0f, -360.0f, 360.0f);
            break;
        case TransformType::RotateVector:
            m_name = "RotateVector";
            m_description = "Rotate around the vector (X, Y, Z) by Angle degrees";
            addFloat("Angle", 0.0f, -360.0f, 360.0f);
            addFloat("X", 0.0f, -1.0f, 1.0f);
            addFloat("Y", 0.0f, -1.0f, 1.0f);
            addFloat("Z", 0.0f, -1.0f, 1.0f);
            break;
        case TransformType::Scale:
            m_name = "Scale";
            m_description = "Scale (X For All = uniform scale by X)";
            addFloat("X", 1.0f, -10.0f, 10.0f);
            addFloat("Y", 1.0f, -10.0f, 10.0f);
            addFloat("Z", 1.0f, -10.0f, 10.0f);
            addBool("X For All", false);
            break;
        case TransformType::Translate:
            m_name = "Translate";
            m_description = "Move (frame height = 2 units)";
            addFloat("X", 0.0f, -4.0f, 4.0f);
            addFloat("Y", 0.0f, -4.0f, 4.0f);
            addFloat("Z", 0.0f, -20.0f, 4.0f);
            break;
    }
}

Mat4 TransformModule::matrix() const {
    auto f = [this](const char* n, float def) {
        for (const auto& p : m_parameters) if (p.name == n) return p.floatValue;
        return def;
    };
    switch (m_type) {
        case TransformType::RotateAxis: {
            int axis = 2;
            for (const auto& p : m_parameters) if (p.name == "Axis") axis = p.intValue;
            return Mat4::rotate(f("Angle", 0), axis == 0 ? 1.0f : 0.0f, axis == 1 ? 1.0f : 0.0f, axis == 2 ? 1.0f : 0.0f);
        }
        case TransformType::RotateVector:
            return Mat4::rotate(f("Angle", 0), f("X", 0), f("Y", 0), f("Z", 0));
        case TransformType::Scale: {
            bool uniform = false;
            for (const auto& p : m_parameters) if (p.name == "X For All") uniform = p.boolValue;
            float x = f("X", 1);
            return uniform ? Mat4::scale(x, x, x) : Mat4::scale(x, f("Y", 1), f("Z", 1));
        }
        case TransformType::Translate:
            return Mat4::translate(f("X", 0), f("Y", 0), f("Z", 0));
    }
    return Mat4::identity();
}

void TransformModule::process(Renderer* renderer, GeoState& state, float time) {
    GeoState s = state;
    s.model = state.model * matrix();
    forward(renderer, s, time);
}

// ---------------------------------------------------------------------------
// ColorHSB / ColorRGB
// ---------------------------------------------------------------------------

ColorModule::ColorModule(bool hsb)
    : GeometryPassModule(hsb ? "ColorHSB" : "ColorRGB", ModuleCategory::Color), m_hsb(hsb)
{
    if (hsb) {
        m_description = "Color the input by hue / saturation / brightness";
        addFloat("Hue", 1.0f, 0.0f, 1.0f);
        addFloat("Saturation", 1.0f, 0.0f, 1.0f);
        addFloat("Brightness", 1.0f, 0.0f, 2.0f);
    } else {
        m_description = "Color the input by red / green / blue";
        addFloat("Red", 1.0f, 0.0f, 2.0f);
        addFloat("Green", 1.0f, 0.0f, 2.0f);
        addFloat("Blue", 1.0f, 0.0f, 2.0f);
    }
    addFloat("Alpha", 1.0f, 0.0f, 1.0f);
    addBool("Override", false);
    addBool("Additive", true);
}

void ColorModule::process(Renderer* renderer, GeoState& state, float time) {
    float rgb[3];
    if (m_hsb) hsvToRgb(getFloat("Hue"), getFloat("Saturation"), getFloat("Brightness"), rgb);
    else { rgb[0] = getFloat("Red"); rgb[1] = getFloat("Green"); rgb[2] = getFloat("Blue"); }

    GeoState s = state;
    if (getBool("Override")) {
        // Replace the colors coming from upstream
        for (int i = 0; i < 3; i++) s.color[i] = rgb[i];
        s.colorOverride = true;
    } else if (!state.colorOverride) {
        for (int i = 0; i < 3; i++) s.color[i] = state.color[i] * rgb[i];
    }
    s.color[3] = state.color[3] * getFloat("Alpha");
    s.additive = state.additive || getBool("Additive");
    forward(renderer, s, time);
}

// ---------------------------------------------------------------------------
// DepthTest
// ---------------------------------------------------------------------------

DepthTestModule::DepthTestModule() : GeometryPassModule("DepthTest", ModuleCategory::Geometry) {
    m_description = "Draw the input geometry with depth testing (nearer parts hide farther ones)";
}

void DepthTestModule::process(Renderer* renderer, GeoState& state, float time) {
    renderer->attachSharedDepth(state.width, state.height);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    forward(renderer, state, time);
    glDisable(GL_DEPTH_TEST);
    renderer->detachDepth();
}

// ---------------------------------------------------------------------------
// Array
// ---------------------------------------------------------------------------

ArrayModule::ArrayModule() : GeometryPassModule("Array", ModuleCategory::Effect) {
    m_description = "Repeat the input in a grid (Amount = copies / 10, Distance = spacing)";
    addFloat("X Amount", 0.2f, 0.0f, 2.0f);
    addFloat("X Distance", 0.2f, 0.0f, 4.0f);
    addFloat("Y Amount", 0.2f, 0.0f, 2.0f);
    addFloat("Y Distance", 0.2f, 0.0f, 4.0f);
}

void ArrayModule::process(Renderer* renderer, GeoState& state, float time) {
    const int nx = 1 + int(std::lround(std::max(0.0f, getFloat("X Amount")) * 10.0f));
    const int ny = 1 + int(std::lround(std::max(0.0f, getFloat("Y Amount")) * 10.0f));
    const float dx = getFloat("X Distance") * 2.0f, dy = getFloat("Y Distance") * 2.0f;
    for (int j = 0; j < ny; j++) {
        for (int i = 0; i < nx; i++) {
            GeoState s = state;
            s.model = state.model * Mat4::translate((i - (nx - 1) * 0.5f) * dx, (j - (ny - 1) * 0.5f) * dy, 0.0f);
            forward(renderer, s, time);
        }
    }
}

// ---------------------------------------------------------------------------
// Iterator
// ---------------------------------------------------------------------------

IteratorModule::IteratorModule() : GeometryPassModule("Iterator", ModuleCategory::Special) {
    m_description = "Draws its input Iterations times; link upstream parameters to 'Iterator' to vary each copy";
    addInt("Iterations", 1, 1, 256);
    addFloat("Offset", 0.0f, -10.0f, 10.0f);
}

void IteratorModule::process(Renderer* renderer, GeoState& state, float time) {
    const int n = std::clamp(getInt("Iterations"), 1, 256);
    const IterationState saved = Module::s_iteration;
    for (int i = 0; i < n; i++) {
        Module::s_iteration.index = i;
        Module::s_iteration.count = n;
        Module::s_iteration.offset = getFloat("Offset");
        forward(renderer, state, time);
    }
    Module::s_iteration = saved;
}

// ---------------------------------------------------------------------------
// Antialias
// ---------------------------------------------------------------------------

static const char* kFxaaFrag = R"(#version 330 core
uniform sampler2D tex;
uniform vec2 texel;
in vec2 isf_FragNormCoord;
out vec4 fragColor;
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }
void main() {
    vec2 uv = isf_FragNormCoord;
    vec4 m = texture(tex, uv);
    float lN = luma(texture(tex, uv + vec2(0.0, texel.y)).rgb);
    float lS = luma(texture(tex, uv - vec2(0.0, texel.y)).rgb);
    float lE = luma(texture(tex, uv + vec2(texel.x, 0.0)).rgb);
    float lW = luma(texture(tex, uv - vec2(texel.x, 0.0)).rgb);
    float lM = luma(m.rgb);
    float range = max(max(max(lN, lS), max(lE, lW)), lM) - min(min(min(lN, lS), min(lE, lW)), lM);
    if (range < 0.05) { fragColor = m; return; }
    vec2 dir = normalize(vec2(-(lN - lS), lE - lW) + 1e-5) * texel;
    fragColor = 0.5 * (texture(tex, uv - dir * 0.5) + texture(tex, uv + dir * 0.5));
}
)";

AntialiasModule::AntialiasModule() : GeometryPassModule("Antialias", ModuleCategory::Special) {
    m_description = "Supersample geometry (SSAA); images get edge smoothing (FXAA)";
    addEnum("Quality", 1, {"Off", "SSAA 2x", "SSAA 3x", "SSAA 4x"});
}

AntialiasModule::~AntialiasModule() = default;

void AntialiasModule::shutdown() {
    m_big.reset();
    m_fxaa.reset();
    GeometryPassModule::shutdown();
}

void AntialiasModule::render(Renderer* renderer, float time) {
    if (!m_outputTarget) return;
    const int w = m_outputTarget->getWidth(), h = m_outputTarget->getHeight();
    const int factor = std::clamp(getInt("Quality"), 0, 3) + 1;
    Module* in = getInputModule(0);
    const bool geometry = in && in->providesGeometry() && !isBypassed();

    if (geometry && factor > 1) {
        // Render the chain at factor x resolution, then filter down with mipmaps
        if (!m_big || m_big->getWidth() != w * factor || m_big->getHeight() != h * factor) {
            m_big = std::make_unique<RenderTarget>();
            m_big->create(w * factor, h * factor);
        }
        m_big->bind();
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT);
        GeoState state;
        state.width = w * factor;
        state.height = h * factor;
        forward(renderer, state, time);
        glBindTexture(GL_TEXTURE_2D, m_big->getTextureID());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glGenerateMipmap(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, 0);
        m_outputTarget->bind();
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT);
        renderer->drawTexture(m_big->getTextureID(), 0, 0, w, h, false, true);
        RenderTarget::unbind();
        return;
    }
    if (geometry || factor == 1 || !getInputTexture(0)) {
        GeometryPassModule::render(renderer, time);
        return;
    }

    // Image input: FXAA
    if (!m_fxaa) {
        m_fxaa = std::make_unique<ShaderProgram>();
        m_fxaa->compileFromSource(ShaderProgram::getDefaultISFVertexShader(), kFxaaFrag);
    }
    m_outputTarget->bind();
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    m_fxaa->bind();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, getInputTexture(0));
    m_fxaa->setInt("tex", 0);
    m_fxaa->setVec2("texel", 1.0f / std::max(1, getInputWidth(0)), 1.0f / std::max(1, getInputHeight(0)));
    renderer->drawFullscreenQuad();
    glBindTexture(GL_TEXTURE_2D, 0);
    m_fxaa->unbind();
    RenderTarget::unbind();
}

} // namespace Fractal
