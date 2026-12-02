// InteractiveModules.cpp - Live GLSL Formula, PaintCanvas, and Sticky Comment node

#include "modules/InteractiveModules.h"
#include "core/GL.h"
#include "core/RenderTarget.h"
#include "core/Renderer.h"
#include "core/ShaderProgram.h"

#include <algorithm>
#include <cmath>

namespace Fractal {

static const char* s_intVert = R"(#version 330 core
layout(location = 0) in vec2 position;
layout(location = 1) in vec2 texCoord;
out vec2 vUV;
void main() {
    vUV = texCoord;
    gl_Position = vec4(position, 0.0, 1.0);
}
)";

// ===========================================================================
// FormulaModule
// ===========================================================================

const char* FormulaModule::presetCode(int index) {
    static const char* kPresets[] = {
        // 0: Plasma
        "vec3 col = 0.5 + 0.5 * cos(t * speed + uv.xyx * (3.0 + paramA * 6.0) + vec3(0.0, 2.0, 4.0));\n"
        "float wave = sin(uv.x * 10.0 + t * 2.0) * cos(uv.y * 10.0 - t * 1.5);\n"
        "col *= 0.75 + 0.25 * wave + audioBass * paramB;\n"
        "return vec4(col, 1.0);",
        // 1: Audio Rings
        "vec2 p = (uv - 0.5) * vec2(res.x / res.y, 1.0) * 2.0;\n"
        "float r = length(p);\n"
        "float a = atan(p.y, p.x);\n"
        "float ring = abs(sin(r * (8.0 + paramA * 14.0) - t * speed * 3.0 + sin(a * 5.0) * paramB));\n"
        "float glow = 0.08 / max(0.02, ring);\n"
        "vec3 col = mix(vec3(0.04, 0.06, 0.14), vec3(0.2, 0.85, 1.0), clamp(glow * (0.6 + audioVolume), 0.0, 1.0));\n"
        "col += vec3(1.0, 0.3, 0.6) * clamp(glow * audioBass * paramC, 0.0, 1.0);\n"
        "return vec4(col, 1.0);",
        // 2: Neon Tunnel
        "vec2 p = (uv - 0.5) * vec2(res.x / res.y, 1.0);\n"
        "float r = max(0.05, length(p));\n"
        "float a = atan(p.y, p.x) / 3.14159;\n"
        "vec2 tuv = vec2(a * 3.0 + paramB * t * 0.2, 0.4 / r + t * speed);\n"
        "float grid = max(smoothstep(0.9, 0.98, abs(sin(tuv.x * 6.283))), smoothstep(0.9, 0.98, abs(sin(tuv.y * 6.283))));\n"
        "vec3 col = mix(vec3(0.03, 0.02, 0.08), vec3(0.15 + paramA, 0.8, 1.0), grid) * clamp(r * 2.5, 0.0, 1.2);\n"
        "return vec4(col, 1.0);",
        // 3: Interference Grid
        "vec2 p = (uv - 0.5) * (6.0 + paramA * 12.0);\n"
        "float v = sin(p.x + sin(p.y + t * speed)) + cos(p.y + cos(p.x - t * speed));\n"
        "float m = smoothstep(0.0, 0.35 + paramB * 0.5, abs(v));\n"
        "vec3 col = mix(vec3(1.0, 0.35, 0.2), vec3(0.05, 0.08, 0.18), m);\n"
        "return vec4(col, 1.0);"
    };
    return kPresets[std::clamp(index, 0, 3)];
}

FormulaModule::FormulaModule() : Module("Formula", ModuleCategory::Special) {
    m_description = "Live editable GLSL pixel formula (double-click/Parameters to edit code)";
    setInputCount(1);
    addEnum("Preset", 0, {"Plasma", "Audio Rings", "Neon Tunnel", "Interference", "Custom"});
    addFloat("Speed", 1.0f, -5.0f, 5.0f);
    addFloat("Param A", 0.35f, 0.0f, 1.0f);
    addFloat("Param B", 0.50f, 0.0f, 1.0f);
    addFloat("Param C", 0.50f, 0.0f, 1.0f);
    addString("Code", presetCode(0)).hidden = true;
}

bool FormulaModule::compileCode(const std::string& code) {
    std::string frag = R"(#version 330 core
uniform sampler2D inputImage;
uniform vec2 res;
uniform float t;
uniform float speed;
uniform float paramA;
uniform float paramB;
uniform float paramC;
uniform float audioVolume;
uniform float audioBass;
uniform float audioMid;
uniform float audioTreble;
uniform float audioOnset;
in vec2 vUV;
out vec4 fragColor;

vec4 formulaMain(vec2 uv) {
)" + code + R"(
}
void main() {
    fragColor = formulaMain(vUV);
}
)";
    auto prog = std::make_unique<ShaderProgram>();
    if (!prog->compileFromSource(s_intVert, frag)) {
        m_error = prog->getLastError();
        return false;
    }
    m_shader = std::move(prog);
    m_compiledCode = code;
    m_error.clear();
    if (auto* p = getParameter("Code")) p->stringValue = code;
    return true;
}

bool FormulaModule::initialize(int width, int height) {
    if (!Module::initialize(width, height)) return false;
    std::string code = getString("Code");
    if (code.empty()) code = presetCode(0);
    m_lastPreset = getInt("Preset");
    return compileCode(code);
}

void FormulaModule::shutdown() {
    Module::shutdown();
}

void FormulaModule::render(Renderer* renderer, float time) {
    if (!m_outputTarget) return;
    int preset = getInt("Preset");
    if (preset != m_lastPreset) {
        m_lastPreset = preset;
        if (preset >= 0 && preset <= 3) {
            compileCode(presetCode(preset));
        }
    }
    const std::string& code = getString("Code");
    if (code != m_compiledCode && !code.empty()) {
        compileCode(code);
    }

    m_outputTarget->bind();
    glClearColor(0.05f, 0.02f, 0.05f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    if (m_shader) {
        m_shader->bind();
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, getInputTexture(0) ? getInputTexture(0) : renderer->getBlackTexture());
        m_shader->setInt("inputImage", 0);
        m_shader->setVec2("res", float(m_outputTarget->getWidth()), float(m_outputTarget->getHeight()));
        m_shader->setFloat("t", time);
        m_shader->setFloat("speed", getFloat("Speed"));
        m_shader->setFloat("paramA", getFloat("Param A"));
        m_shader->setFloat("paramB", getFloat("Param B"));
        m_shader->setFloat("paramC", getFloat("Param C"));
        m_shader->setFloat("audioVolume", m_audio.volume);
        m_shader->setFloat("audioBass", m_audio.bass);
        m_shader->setFloat("audioMid", m_audio.mid);
        m_shader->setFloat("audioTreble", m_audio.high);
        m_shader->setFloat("audioOnset", m_audio.onset);
        renderer->drawFullscreenQuad();
        m_shader->unbind();
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, 0);
    }
    RenderTarget::unbind();
}

// ===========================================================================
// PaintCanvasModule
// ===========================================================================

static const char* s_paintDabFrag = R"(#version 330 core
uniform vec2 uP0;
uniform vec2 uP1;
uniform float uRadius;
uniform float uSoftness;
uniform float uAspect;
uniform vec4 uColor;
in vec2 vUV;
out vec4 fragColor;
void main() {
    vec2 p = vUV;
    vec2 a = uP0, b = uP1;
    p.x *= uAspect; a.x *= uAspect; b.x *= uAspect;
    vec2 pa = p - a, ba = b - a;
    float h = clamp(dot(pa, ba) / max(1e-6, dot(ba, ba)), 0.0, 1.0);
    float d = length(pa - ba * h);
    float alpha = 1.0 - smoothstep(uRadius * (1.0 - uSoftness), uRadius + 0.001, d);
    fragColor = vec4(uColor.rgb, uColor.a * alpha);
}
)";

static const char* s_paintFadeFrag = R"(#version 330 core
uniform sampler2D uTex;
uniform float uDecay;
in vec2 vUV;
out vec4 fragColor;
void main() {
    fragColor = texture(uTex, vUV) * (1.0 - uDecay);
}
)";

PaintCanvasModule::PaintCanvasModule() : Module("PaintCanvas", ModuleCategory::Media) {
    m_description = "Interactive persistent paint canvas (draw in the Parameters panel)";
    addFloat("Brush Size", 0.035f, 0.004f, 0.25f);
    addFloat("Softness", 0.4f, 0.05f, 1.0f);
    addColor("Brush Color", 0.3f, 0.85f, 1.0f, 1.0f);
    addFloat("Fade", 0.0f, 0.0f, 0.08f);
    addEvent("Clear");
}

bool PaintCanvasModule::initialize(int width, int height) {
    if (!Module::initialize(width, height)) return false;
    m_dabShader = std::make_unique<ShaderProgram>();
    m_fadeShader = std::make_unique<ShaderProgram>();
    if (!m_dabShader->compileFromSource(s_intVert, s_paintDabFrag)) return false;
    if (!m_fadeShader->compileFromSource(s_intVert, s_paintFadeFrag)) return false;
    m_canvas = std::make_unique<RenderTarget>();
    m_canvas->create(width, height);
    m_canvas->clear(0, 0, 0, 0);
    return true;
}

void PaintCanvasModule::shutdown() {
    m_canvas.reset();
    m_dabShader.reset();
    m_fadeShader.reset();
    Module::shutdown();
}

void PaintCanvasModule::paintAt(float nx, float ny, bool resetPrev) {
    nx = std::clamp(nx, 0.0f, 1.0f);
    ny = std::clamp(ny, 0.0f, 1.0f);
    if (resetPrev || m_prevX < 0.0f) {
        m_prevX = nx;
        m_prevY = ny;
    }
    m_pendingDabs.push_back({m_prevX, m_prevY, nx, ny});
    m_prevX = nx;
    m_prevY = ny;
}

void PaintCanvasModule::clearCanvas() {
    m_clearRequested = true;
    m_pendingDabs.clear();
}

void PaintCanvasModule::render(Renderer* renderer, float) {
    if (!m_outputTarget || !m_canvas) return;
    if (getBool("Clear") || m_clearRequested) {
        m_canvas->clear(0, 0, 0, 0);
        m_clearRequested = false;
    }
    resetEvents();

    const int w = m_outputTarget->getWidth(), h = m_outputTarget->getHeight();
    float decay = getFloat("Fade");
    if (decay > 0.0001f) {
        m_outputTarget->bind();
        m_fadeShader->bind();
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, m_canvas->getTextureID());
        m_fadeShader->setInt("uTex", 0);
        m_fadeShader->setFloat("uDecay", decay);
        renderer->drawFullscreenQuad();
        m_fadeShader->unbind();
        m_canvas->blitFrom(m_outputTarget.get());
    }

    if (!m_pendingDabs.empty() && m_dabShader) {
        m_canvas->bind();
        glEnable(GL_BLEND);
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        m_dabShader->bind();
        m_dabShader->setFloat("uRadius", getFloat("Brush Size"));
        m_dabShader->setFloat("uSoftness", getFloat("Softness"));
        m_dabShader->setFloat("uAspect", float(w) / std::max(1, h));
        if (auto* c = getParameter("Brush Color")) {
            m_dabShader->setVec4("uColor", c->colorValue[0], c->colorValue[1], c->colorValue[2], c->colorValue[3]);
        }
        for (const auto& d : m_pendingDabs) {
            m_dabShader->setVec2("uP0", d.x0, d.y0);
            m_dabShader->setVec2("uP1", d.x1, d.y1);
            renderer->drawFullscreenQuad();
        }
        m_dabShader->unbind();
        glDisable(GL_BLEND);
        m_pendingDabs.clear();
    }

    m_outputTarget->bind();
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    renderer->drawTexture(m_canvas->getTextureID(), 0, 0, w, h, false, true);
    RenderTarget::unbind();
}

// ===========================================================================
// CommentModule
// ===========================================================================

CommentModule::CommentModule() : Module("Comment", ModuleCategory::Special) {
    m_description = "Sticky annotation note on the node canvas";
    addString("Title", "Note");
    addString("Text", "Double-click or edit in Parameters");
    addColor("Color", 0.25f, 0.35f, 0.55f, 1.0f);
}

void CommentModule::render(Renderer*, float) {
    if (m_outputTarget) m_outputTarget->clear(0, 0, 0, 0);
}

} // namespace Fractal
