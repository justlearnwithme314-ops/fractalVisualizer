// SimulationModules.cpp - GPU Feedback, Fluid, ReactionDiffusion, OpticalFlow, Curves, LUT, ImageAnalyze, Palette

#include "modules/SimulationModules.h"
#include "core/GL.h"
#include "core/Platform.h"
#include "core/RenderTarget.h"
#include "core/Renderer.h"
#include "core/ShaderProgram.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

namespace fs = std::filesystem;

namespace Fractal {

static const char* s_simVert = R"(#version 330 core
layout(location = 0) in vec2 position;
layout(location = 1) in vec2 texCoord;
out vec2 vUV;
void main() {
    vUV = texCoord;
    gl_Position = vec4(position, 0.0, 1.0);
}
)";

// ===========================================================================
// FeedbackModule
// ===========================================================================

static const char* s_feedbackFrag = R"(#version 330 core
uniform sampler2D uInput;
uniform sampler2D uHistory;
uniform float uAmount;
uniform float uZoom;
uniform float uRotate;
uniform vec2 uOffset;
uniform float uHueShift;
uniform int uBlendMode;
uniform int uHasHistory;
in vec2 vUV;
out vec4 fragColor;

vec3 hueShift3(vec3 col, float shift) {
    const vec3 k = vec3(0.57735);
    float a = shift * 6.2831853;
    float c = cos(a), s = sin(a);
    return col * c + cross(k, col) * s + k * dot(k, col) * (1.0 - c);
}

void main() {
    vec4 src = texture(uInput, vUV);
    if (uHasHistory == 0) {
        fragColor = src;
        return;
    }
    vec2 p = vUV - 0.5 - uOffset;
    float a = uRotate * 6.2831853;
    float c = cos(a), s = sin(a);
    p = mat2(c, -s, s, c) * (p / max(0.05, uZoom)) + 0.5;
    vec4 hist = (p.x >= 0.0 && p.x <= 1.0 && p.y >= 0.0 && p.y <= 1.0)
              ? texture(uHistory, p) : vec4(0.0);
    hist.rgb = hueShift3(hist.rgb, uHueShift) * uAmount;
    hist.a *= uAmount;

    vec3 outRgb = src.rgb;
    if (uBlendMode == 0) outRgb = mix(hist.rgb, src.rgb, src.a);
    else if (uBlendMode == 1) outRgb = clamp(hist.rgb + src.rgb * src.a, 0.0, 1.0);
    else if (uBlendMode == 2) outRgb = 1.0 - (1.0 - hist.rgb) * (1.0 - src.rgb * src.a);
    else outRgb = max(hist.rgb, src.rgb * src.a);
    fragColor = vec4(outRgb, max(src.a, hist.a));
}
)";

FeedbackModule::FeedbackModule() : Module("Feedback", ModuleCategory::Effect) {
    m_description = "Persistent ping-pong frame feedback loop with zoom, rotation, and hue drift";
    setInputCount(1);
    addFloat("Amount", 0.90f, 0.0f, 0.995f);
    addFloat("Zoom", 1.015f, 0.85f, 1.15f);
    addFloat("Rotate", 0.004f, -0.1f, 0.1f);
    addFloat("Offset X", 0.0f, -0.1f, 0.1f);
    addFloat("Offset Y", 0.0f, -0.1f, 0.1f);
    addFloat("Hue Shift", 0.01f, -0.25f, 0.25f);
    addEnum("Blend Mode", 2, {"Over", "Add", "Screen", "Max"});
    addEvent("Reset");
}

bool FeedbackModule::initialize(int width, int height) {
    if (!Module::initialize(width, height)) return false;
    m_shader = std::make_unique<ShaderProgram>();
    if (!m_shader->compileFromSource(s_simVert, s_feedbackFrag)) return false;
    for (int i = 0; i < 2; i++) {
        m_ping[i] = std::make_unique<RenderTarget>();
        m_ping[i]->create(width, height);
        m_ping[i]->clear(0, 0, 0, 0);
    }
    m_hasHistory = false;
    return true;
}

void FeedbackModule::shutdown() {
    m_ping[0].reset();
    m_ping[1].reset();
    Module::shutdown();
}

void FeedbackModule::render(Renderer* renderer, float) {
    if (!m_outputTarget || !m_shader) return;
    if (getBool("Reset")) m_hasHistory = false;
    resetEvents();

    const int w = m_outputTarget->getWidth(), h = m_outputTarget->getHeight();
    RenderTarget* dst = m_ping[1 - m_front].get();
    RenderTarget* prev = m_ping[m_front].get();

    dst->bind();
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    m_shader->bind();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, getInputTexture(0) ? getInputTexture(0) : renderer->getBlackTexture());
    m_shader->setInt("uInput", 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, prev->getTextureID());
    m_shader->setInt("uHistory", 1);
    m_shader->setFloat("uAmount", getFloat("Amount"));
    m_shader->setFloat("uZoom", getFloat("Zoom"));
    m_shader->setFloat("uRotate", getFloat("Rotate"));
    m_shader->setVec2("uOffset", getFloat("Offset X"), getFloat("Offset Y"));
    m_shader->setFloat("uHueShift", getFloat("Hue Shift"));
    m_shader->setInt("uBlendMode", getInt("Blend Mode"));
    m_shader->setInt("uHasHistory", m_hasHistory ? 1 : 0);
    renderer->drawFullscreenQuad();
    m_shader->unbind();
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, 0);

    m_front = 1 - m_front;
    m_hasHistory = true;

    m_outputTarget->bind();
    renderer->drawTexture(m_ping[m_front]->getTextureID(), 0, 0, w, h, false, true);
    RenderTarget::unbind();
}

// ===========================================================================
// FluidModule (2D Navier-Stokes Stable Fluids)
// ===========================================================================

static const char* s_fluidSplatFrag = R"(#version 330 core
uniform sampler2D uTarget;
uniform vec2 uPoint;
uniform vec3 uValue;
uniform float uRadius;
uniform float uAspect;
in vec2 vUV;
out vec4 fragColor;
void main() {
    vec4 base = texture(uTarget, vUV);
    vec2 p = vUV - uPoint;
    p.x *= uAspect;
    float splat = exp(-dot(p, p) / max(1e-5, uRadius));
    fragColor = vec4(base.rgb + splat * uValue, 1.0);
}
)";

static const char* s_fluidAdvectFrag = R"(#version 330 core
uniform sampler2D uVelocity;
uniform sampler2D uSource;
uniform vec2 uTexel;
uniform float uDt;
uniform float uDissipation;
in vec2 vUV;
out vec4 fragColor;
void main() {
    vec2 vel = texture(uVelocity, vUV).xy;
    vec2 coord = clamp(vUV - uDt * vel * uTexel * 120.0, vec2(0.002), vec2(0.998));
    fragColor = texture(uSource, coord) * uDissipation;
}
)";

static const char* s_fluidDivFrag = R"(#version 330 core
uniform sampler2D uVelocity;
uniform vec2 uTexel;
in vec2 vUV;
out vec4 fragColor;
void main() {
    float L = texture(uVelocity, vUV - vec2(uTexel.x, 0.0)).x;
    float R = texture(uVelocity, vUV + vec2(uTexel.x, 0.0)).x;
    float B = texture(uVelocity, vUV - vec2(0.0, uTexel.y)).y;
    float T = texture(uVelocity, vUV + vec2(0.0, uTexel.y)).y;
    float div = 0.5 * (R - L + T - B);
    fragColor = vec4(div, 0.0, 0.0, 1.0);
}
)";

static const char* s_fluidJacobiFrag = R"(#version 330 core
uniform sampler2D uPressure;
uniform sampler2D uDivergence;
uniform vec2 uTexel;
in vec2 vUV;
out vec4 fragColor;
void main() {
    float L = texture(uPressure, vUV - vec2(uTexel.x, 0.0)).x;
    float R = texture(uPressure, vUV + vec2(uTexel.x, 0.0)).x;
    float B = texture(uPressure, vUV - vec2(0.0, uTexel.y)).x;
    float T = texture(uPressure, vUV + vec2(0.0, uTexel.y)).x;
    float div = texture(uDivergence, vUV).x;
    fragColor = vec4((L + R + B + T - div) * 0.25, 0.0, 0.0, 1.0);
}
)";

static const char* s_fluidGradFrag = R"(#version 330 core
uniform sampler2D uPressure;
uniform sampler2D uVelocity;
uniform vec2 uTexel;
in vec2 vUV;
out vec4 fragColor;
void main() {
    float L = texture(uPressure, vUV - vec2(uTexel.x, 0.0)).x;
    float R = texture(uPressure, vUV + vec2(uTexel.x, 0.0)).x;
    float B = texture(uPressure, vUV - vec2(0.0, uTexel.y)).x;
    float T = texture(uPressure, vUV + vec2(0.0, uTexel.y)).x;
    vec2 vel = texture(uVelocity, vUV).xy - vec2(R - L, T - B) * 0.5;
    fragColor = vec4(vel, 0.0, 1.0);
}
)";

static const char* s_fluidDisplayFrag = R"(#version 330 core
uniform sampler2D uDye;
uniform sampler2D uInput;
uniform float uInputMix;
uniform float uGain;
in vec2 vUV;
out vec4 fragColor;
void main() {
    vec3 dye = clamp(texture(uDye, vUV).rgb * uGain, 0.0, 1.0);
    vec4 src = texture(uInput, vUV);
    vec3 col = clamp(dye + src.rgb * uInputMix, 0.0, 1.0);
    fragColor = vec4(col, 1.0);
}
)";

FluidModule::FluidModule() : Module("Fluid", ModuleCategory::Effect) {
    m_description = "Real-time GPU Navier-Stokes fluid & dye simulation";
    setInputCount(1);
    addFloat("Dissipation", 0.988f, 0.90f, 0.999f);
    addFloat("Velocity Decay", 0.985f, 0.85f, 0.999f);
    addFloat("Splat Radius", 0.012f, 0.002f, 0.08f);
    addFloat("Splat Force", 1.2f, 0.0f, 4.0f);
    addFloat("Swirl Speed", 1.0f, 0.0f, 4.0f);
    addFloat("Audio Drive", 1.0f, 0.0f, 4.0f);
    addFloat("Input Mix", 0.25f, 0.0f, 1.0f);
    addFloat("Gain", 1.2f, 0.2f, 3.0f);
    addEvent("Reset");
}

bool FluidModule::initialize(int width, int height) {
    if (!Module::initialize(width, height)) return false;
    m_splatShader = std::make_unique<ShaderProgram>();
    m_advectShader = std::make_unique<ShaderProgram>();
    m_divShader = std::make_unique<ShaderProgram>();
    m_jacobiShader = std::make_unique<ShaderProgram>();
    m_gradShader = std::make_unique<ShaderProgram>();
    m_displayShader = std::make_unique<ShaderProgram>();

    if (!m_splatShader->compileFromSource(s_simVert, s_fluidSplatFrag)) return false;
    if (!m_advectShader->compileFromSource(s_simVert, s_fluidAdvectFrag)) return false;
    if (!m_divShader->compileFromSource(s_simVert, s_fluidDivFrag)) return false;
    if (!m_jacobiShader->compileFromSource(s_simVert, s_fluidJacobiFrag)) return false;
    if (!m_gradShader->compileFromSource(s_simVert, s_fluidGradFrag)) return false;
    if (!m_displayShader->compileFromSource(s_simVert, s_fluidDisplayFrag)) return false;

    for (int i = 0; i < 2; i++) {
        m_vel[i] = std::make_unique<RenderTarget>();
        m_vel[i]->create(m_simW, m_simH, true);
        m_dye[i] = std::make_unique<RenderTarget>();
        m_dye[i]->create(width / 2, height / 2, true);
        m_press[i] = std::make_unique<RenderTarget>();
        m_press[i]->create(m_simW, m_simH, true);
    }
    m_div = std::make_unique<RenderTarget>();
    m_div->create(m_simW, m_simH, true);
    resetSim();
    return true;
}

void FluidModule::resetSim() {
    for (int i = 0; i < 2; i++) {
        if (m_vel[i]) m_vel[i]->clear(0, 0, 0, 1);
        if (m_dye[i]) m_dye[i]->clear(0, 0, 0, 1);
        if (m_press[i]) m_press[i]->clear(0, 0, 0, 1);
    }
    if (m_div) m_div->clear(0, 0, 0, 1);
    m_needsSeed = true;
}

void FluidModule::shutdown() {
    for (int i = 0; i < 2; i++) { m_vel[i].reset(); m_dye[i].reset(); m_press[i].reset(); }
    m_div.reset();
    m_splatShader.reset(); m_advectShader.reset(); m_divShader.reset();
    m_jacobiShader.reset(); m_gradShader.reset(); m_displayShader.reset();
    Module::shutdown();
}

void FluidModule::render(Renderer* renderer, float time) {
    if (!m_outputTarget || !m_splatShader) return;
    if (getBool("Reset")) resetSim();
    resetEvents();

    const float dt = std::clamp(renderer->getDeltaTime(), 1.0f / 120.0f, 1.0f / 20.0f);
    const float aspect = float(m_outputTarget->getWidth()) / std::max(1, m_outputTarget->getHeight());
    const float radius = getFloat("Splat Radius");
    const float force = getFloat("Splat Force") * (1.0f + m_audio.bass * getFloat("Audio Drive") * 2.5f);
    const float swirl = getFloat("Swirl Speed");

    auto splat = [&](RenderTarget* src, RenderTarget* dst, float px, float py, float vx, float vy, float vz) {
        dst->bind();
        m_splatShader->bind();
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, src->getTextureID());
        m_splatShader->setInt("uTarget", 0);
        m_splatShader->setVec2("uPoint", px, py);
        m_splatShader->setVec3("uValue", vx, vy, vz);
        m_splatShader->setFloat("uRadius", radius);
        m_splatShader->setFloat("uAspect", aspect);
        renderer->drawFullscreenQuad();
        m_splatShader->unbind();
    };

    // Inject animated emitters (two counter-orbiting colorful jets)
    const int emitters = m_needsSeed ? 4 : 2;
    m_needsSeed = false;
    for (int e = 0; e < emitters; e++) {
        float ang = time * swirl * (e % 2 == 0 ? 1.1f : -0.9f) + e * 1.570796f;
        float px = 0.5f + 0.25f * std::cos(ang);
        float py = 0.5f + 0.25f * std::sin(ang * 1.3f);
        float fx = -std::sin(ang) * force * 1.8f;
        float fy = std::cos(ang * 1.3f) * force * 1.8f;
        splat(m_vel[0].get(), m_vel[1].get(), px, py, fx, fy, 0.0f);
        std::swap(m_vel[0], m_vel[1]);

        float cr = 0.5f + 0.5f * std::sin(time * 0.8f + e * 2.1f);
        float cg = 0.5f + 0.5f * std::sin(time * 0.8f + e * 2.1f + 2.09f);
        float cb = 0.5f + 0.5f * std::sin(time * 0.8f + e * 2.1f + 4.18f);
        float dyeBoost = 0.45f + m_audio.volume * getFloat("Audio Drive") * 0.9f;
        splat(m_dye[0].get(), m_dye[1].get(), px, py, cr * dyeBoost, cg * dyeBoost, cb * dyeBoost);
        std::swap(m_dye[0], m_dye[1]);
    }

    const float tx = 1.0f / float(m_simW), ty = 1.0f / float(m_simH);

    // Divergence
    m_div->bind();
    m_divShader->bind();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m_vel[0]->getTextureID());
    m_divShader->setInt("uVelocity", 0);
    m_divShader->setVec2("uTexel", tx, ty);
    renderer->drawFullscreenQuad();
    m_divShader->unbind();

    // Jacobi pressure solve
    m_press[0]->clear(0, 0, 0, 1);
    m_jacobiShader->bind();
    m_jacobiShader->setVec2("uTexel", tx, ty);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, m_div->getTextureID());
    m_jacobiShader->setInt("uDivergence", 1);
    for (int it = 0; it < 8; it++) {
        m_press[1]->bind();
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, m_press[0]->getTextureID());
        m_jacobiShader->setInt("uPressure", 0);
        renderer->drawFullscreenQuad();
        std::swap(m_press[0], m_press[1]);
    }
    m_jacobiShader->unbind();

    // Subtract pressure gradient
    m_vel[1]->bind();
    m_gradShader->bind();
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, m_press[0]->getTextureID()); m_gradShader->setInt("uPressure", 0);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, m_vel[0]->getTextureID()); m_gradShader->setInt("uVelocity", 1);
    m_gradShader->setVec2("uTexel", tx, ty);
    renderer->drawFullscreenQuad();
    m_gradShader->unbind();
    std::swap(m_vel[0], m_vel[1]);

    // Advect velocity
    m_vel[1]->bind();
    m_advectShader->bind();
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, m_vel[0]->getTextureID()); m_advectShader->setInt("uVelocity", 0);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, m_vel[0]->getTextureID()); m_advectShader->setInt("uSource", 1);
    m_advectShader->setVec2("uTexel", tx, ty);
    m_advectShader->setFloat("uDt", dt);
    m_advectShader->setFloat("uDissipation", getFloat("Velocity Decay"));
    renderer->drawFullscreenQuad();
    std::swap(m_vel[0], m_vel[1]);

    // Advect dye
    m_dye[1]->bind();
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, m_vel[0]->getTextureID()); m_advectShader->setInt("uVelocity", 0);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, m_dye[0]->getTextureID()); m_advectShader->setInt("uSource", 1);
    m_advectShader->setVec2("uTexel", 1.0f / float(m_dye[0]->getWidth()), 1.0f / float(m_dye[0]->getHeight()));
    m_advectShader->setFloat("uDt", dt);
    m_advectShader->setFloat("uDissipation", getFloat("Dissipation"));
    renderer->drawFullscreenQuad();
    m_advectShader->unbind();
    std::swap(m_dye[0], m_dye[1]);

    // Display composite
    m_outputTarget->bind();
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    m_displayShader->bind();
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, m_dye[0]->getTextureID()); m_displayShader->setInt("uDye", 0);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, getInputTexture(0) ? getInputTexture(0) : renderer->getBlackTexture()); m_displayShader->setInt("uInput", 1);
    m_displayShader->setFloat("uInputMix", getInputTexture(0) ? getFloat("Input Mix") : 0.0f);
    m_displayShader->setFloat("uGain", getFloat("Gain"));
    renderer->drawFullscreenQuad();
    m_displayShader->unbind();
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, 0);
    RenderTarget::unbind();
}

// ===========================================================================
// ReactionDiffusionModule (Gray-Scott)
// ===========================================================================

static const char* s_rdSeedFrag = R"(#version 330 core
in vec2 vUV;
out vec4 fragColor;
void main() {
    vec2 p = vUV - 0.5;
    float d = length(p);
    float ring = smoothstep(0.16, 0.14, d) * smoothstep(0.05, 0.07, d);
    float dots = step(0.92, fract(sin(dot(floor(vUV * 64.0), vec2(12.9898, 78.233))) * 43758.5453));
    float b = clamp(ring + dots * 0.75 * smoothstep(0.45, 0.1, d), 0.0, 1.0);
    fragColor = vec4(1.0, b, 0.0, 1.0);
}
)";

static const char* s_rdStepFrag = R"(#version 330 core
uniform sampler2D uState;
uniform sampler2D uInput;
uniform vec2 uTexel;
uniform float uFeed;
uniform float uKill;
uniform float uSeedMix;
in vec2 vUV;
out vec4 fragColor;
void main() {
    vec2 ab = texture(uState, vUV).rg;
    float a = ab.x, b = ab.y;
    vec2 sum = -ab;
    sum += texture(uState, vUV + vec2(-uTexel.x,  0.0)).rg * 0.2;
    sum += texture(uState, vUV + vec2( uTexel.x,  0.0)).rg * 0.2;
    sum += texture(uState, vUV + vec2( 0.0, -uTexel.y)).rg * 0.2;
    sum += texture(uState, vUV + vec2( 0.0,  uTexel.y)).rg * 0.2;
    sum += texture(uState, vUV + vec2(-uTexel.x, -uTexel.y)).rg * 0.05;
    sum += texture(uState, vUV + vec2( uTexel.x, -uTexel.y)).rg * 0.05;
    sum += texture(uState, vUV + vec2(-uTexel.x,  uTexel.y)).rg * 0.05;
    sum += texture(uState, vUV + vec2( uTexel.x,  uTexel.y)).rg * 0.05;

    float abb = a * b * b;
    float na = a + (1.0 * sum.x - abb + uFeed * (1.0 - a));
    float nb = b + (0.5 * sum.y + abb - (uKill + uFeed) * b);
    if (uSeedMix > 0.001) {
        vec3 inp = texture(uInput, vUV).rgb;
        float lum = dot(inp, vec3(0.299, 0.587, 0.114));
        nb = max(nb, lum * uSeedMix);
    }
    fragColor = vec4(clamp(na, 0.0, 1.0), clamp(nb, 0.0, 1.0), 0.0, 1.0);
}
)";

static const char* s_rdDisplayFrag = R"(#version 330 core
uniform sampler2D uState;
uniform vec4 uColorA;
uniform vec4 uColorB;
in vec2 vUV;
out vec4 fragColor;
void main() {
    vec2 ab = texture(uState, vUV).rg;
    float v = smoothstep(0.08, 0.48, ab.y);
    fragColor = mix(uColorA, uColorB, v);
}
)";

ReactionDiffusionModule::ReactionDiffusionModule() : Module("ReactionDiffusion", ModuleCategory::Effect) {
    m_description = "Gray-Scott GPU reaction-diffusion cellular simulation";
    setInputCount(1);
    addEnum("Preset", 0, {"Coral", "Mitosis", "Maze", "Spots", "Waves", "Custom"});
    addFloat("Feed", 0.0545f, 0.01f, 0.09f);
    addFloat("Kill", 0.0620f, 0.03f, 0.075f);
    addInt("Steps/Frame", 8, 1, 24);
    addFloat("Input Seed", 0.05f, 0.0f, 0.5f);
    addColor("Color A", 0.04f, 0.05f, 0.10f, 1.0f);
    addColor("Color B", 0.20f, 0.90f, 0.82f, 1.0f);
    addEvent("Reset");
}

bool ReactionDiffusionModule::initialize(int width, int height) {
    if (!Module::initialize(width, height)) return false;
    m_seedShader = std::make_unique<ShaderProgram>();
    m_stepShader = std::make_unique<ShaderProgram>();
    m_displayShader = std::make_unique<ShaderProgram>();
    if (!m_seedShader->compileFromSource(s_simVert, s_rdSeedFrag)) return false;
    if (!m_stepShader->compileFromSource(s_simVert, s_rdStepFrag)) return false;
    if (!m_displayShader->compileFromSource(s_simVert, s_rdDisplayFrag)) return false;

    int sw = std::max(128, width / 2), sh = std::max(128, height / 2);
    for (int i = 0; i < 2; i++) {
        m_state[i] = std::make_unique<RenderTarget>();
        m_state[i]->create(sw, sh, true);
    }
    m_needsSeed = true;
    return true;
}

void ReactionDiffusionModule::shutdown() {
    m_state[0].reset(); m_state[1].reset();
    m_seedShader.reset(); m_stepShader.reset(); m_displayShader.reset();
    Module::shutdown();
}

void ReactionDiffusionModule::seedPattern() {
    if (!m_state[0] || !m_seedShader) return;
    m_state[m_front]->bind();
    m_seedShader->bind();
    // Draw a quad via glDrawArrays using currently bound quad? Let's just use render's quad
    m_seedShader->unbind();
    m_needsSeed = true;
}

void ReactionDiffusionModule::render(Renderer* renderer, float) {
    if (!m_outputTarget || !m_stepShader) return;

    int preset = getInt("Preset");
    if (preset != m_lastPreset) {
        m_lastPreset = preset;
        static const float kF[5] = {0.0545f, 0.0367f, 0.0290f, 0.0350f, 0.0140f};
        static const float kK[5] = {0.0620f, 0.0649f, 0.0570f, 0.0650f, 0.0540f};
        if (preset >= 0 && preset < 5) {
            if (auto* pf = getParameter("Feed")) pf->floatValue = kF[preset];
            if (auto* pk = getParameter("Kill")) pk->floatValue = kK[preset];
        }
    }

    if (getBool("Reset")) m_needsSeed = true;
    resetEvents();

    if (m_needsSeed) {
        m_needsSeed = false;
        m_state[m_front]->bind();
        m_seedShader->bind();
        renderer->drawFullscreenQuad();
        m_seedShader->unbind();
        // Pre-run 12 steps on first frame so pattern is visibly developed immediately
        m_stepShader->bind();
        m_stepShader->setVec2("uTexel", 1.0f / float(m_state[0]->getWidth()), 1.0f / float(m_state[0]->getHeight()));
        m_stepShader->setFloat("uFeed", getFloat("Feed"));
        m_stepShader->setFloat("uKill", getFloat("Kill"));
        m_stepShader->setFloat("uSeedMix", 0.0f);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, renderer->getBlackTexture());
        m_stepShader->setInt("uInput", 1);
        for (int s = 0; s < 12; s++) {
            m_state[1 - m_front]->bind();
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, m_state[m_front]->getTextureID());
            m_stepShader->setInt("uState", 0);
            renderer->drawFullscreenQuad();
            m_front = 1 - m_front;
        }
        m_stepShader->unbind();
    }

    int steps = std::clamp(getInt("Steps/Frame"), 1, 24);
    m_stepShader->bind();
    m_stepShader->setVec2("uTexel", 1.0f / float(m_state[0]->getWidth()), 1.0f / float(m_state[0]->getHeight()));
    m_stepShader->setFloat("uFeed", getFloat("Feed"));
    m_stepShader->setFloat("uKill", getFloat("Kill"));
    uint32_t inTex = getInputTexture(0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, inTex ? inTex : renderer->getBlackTexture());
    m_stepShader->setInt("uInput", 1);
    for (int s = 0; s < steps; s++) {
        m_state[1 - m_front]->bind();
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, m_state[m_front]->getTextureID());
        m_stepShader->setInt("uState", 0);
        m_stepShader->setFloat("uSeedMix", (s == 0 && inTex) ? getFloat("Input Seed") : 0.0f);
        renderer->drawFullscreenQuad();
        m_front = 1 - m_front;
    }
    m_stepShader->unbind();

    m_outputTarget->bind();
    m_displayShader->bind();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m_state[m_front]->getTextureID());
    m_displayShader->setInt("uState", 0);
    if (auto* ca = getParameter("Color A")) m_displayShader->setVec4("uColorA", ca->colorValue[0], ca->colorValue[1], ca->colorValue[2], ca->colorValue[3]);
    if (auto* cb = getParameter("Color B")) m_displayShader->setVec4("uColorB", cb->colorValue[0], cb->colorValue[1], cb->colorValue[2], cb->colorValue[3]);
    renderer->drawFullscreenQuad();
    m_displayShader->unbind();
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, 0);
    RenderTarget::unbind();
}

// ===========================================================================
// OpticalFlowModule
// ===========================================================================

static const char* s_optFlowFrag = R"(#version 330 core
uniform sampler2D uCurr;
uniform sampler2D uPrev;
uniform sampler2D uAccum;
uniform vec2 uTexel;
uniform float uGain;
uniform float uThreshold;
uniform float uSmooth;
uniform int uMode;
in vec2 vUV;
out vec4 fragColor;
float lum(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }
void main() {
    float c = lum(texture(uCurr, vUV).rgb);
    float p = lum(texture(uPrev, vUV).rgb);
    float dt = c - p;
    float dx = (lum(texture(uCurr, vUV + vec2(uTexel.x, 0.0)).rgb) - lum(texture(uCurr, vUV - vec2(uTexel.x, 0.0)).rgb)) * 0.5;
    float dy = (lum(texture(uCurr, vUV + vec2(0.0, uTexel.y)).rgb) - lum(texture(uCurr, vUV - vec2(0.0, uTexel.y)).rgb)) * 0.5;
    float mag = dx * dx + dy * dy + 0.01;
    vec2 flow = vec2(-dt * dx / mag, -dt * dy / mag) * uGain;
    float len = length(flow);
    if (len < uThreshold) flow = vec2(0.0);
    vec2 prevFlow = texture(uAccum, vUV).xy;
    flow = mix(flow, prevFlow, uSmooth);

    if (uMode == 0) {
        fragColor = vec4(clamp(flow * 0.5 + 0.5, 0.0, 1.0), clamp(length(flow), 0.0, 1.0), 1.0);
    } else if (uMode == 1) {
        float m = clamp(length(flow), 0.0, 1.0);
        fragColor = vec4(vec3(m), 1.0);
    } else {
        vec2 uv = clamp(vUV + flow * 0.05, vec2(0.0), vec2(1.0));
        fragColor = texture(uCurr, uv);
    }
}
)";

OpticalFlowModule::OpticalFlowModule() : Module("OpticalFlow", ModuleCategory::Effect) {
    m_description = "Gradient optical flow motion vectors and flow distortion";
    setInputCount(1);
    addFloat("Gain", 4.0f, 0.1f, 20.0f);
    addFloat("Threshold", 0.02f, 0.0f, 0.5f);
    addFloat("Smooth", 0.5f, 0.0f, 0.95f);
    addEnum("Mode", 0, {"Flow Color", "Motion Mask", "Distort Input"});
}

bool OpticalFlowModule::initialize(int width, int height) {
    if (!Module::initialize(width, height)) return false;
    m_shader = std::make_unique<ShaderProgram>();
    if (!m_shader->compileFromSource(s_simVert, s_optFlowFrag)) return false;
    m_prevFrame = std::make_unique<RenderTarget>();
    m_prevFrame->create(width, height);
    for (int i = 0; i < 2; i++) {
        m_flowAccum[i] = std::make_unique<RenderTarget>();
        m_flowAccum[i]->create(width, height);
        m_flowAccum[i]->clear(0.5f, 0.5f, 0.0f, 1.0f);
    }
    m_hasPrev = false;
    return true;
}

void OpticalFlowModule::shutdown() {
    m_prevFrame.reset(); m_flowAccum[0].reset(); m_flowAccum[1].reset();
    Module::shutdown();
}

void OpticalFlowModule::render(Renderer* renderer, float) {
    if (!m_outputTarget || !m_shader) return;
    uint32_t inTex = getInputTexture(0);
    const int w = m_outputTarget->getWidth(), h = m_outputTarget->getHeight();
    if (!inTex) { m_outputTarget->clear(0, 0, 0, 0); return; }

    if (!m_hasPrev) {
        m_prevFrame->bind();
        renderer->drawTexture(inTex, 0, 0, w, h, false, true);
        m_hasPrev = true;
    }

    m_outputTarget->bind();
    m_shader->bind();
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, inTex); m_shader->setInt("uCurr", 0);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, m_prevFrame->getTextureID()); m_shader->setInt("uPrev", 1);
    glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, m_flowAccum[m_front]->getTextureID()); m_shader->setInt("uAccum", 2);
    m_shader->setVec2("uTexel", 1.0f / float(w), 1.0f / float(h));
    m_shader->setFloat("uGain", getFloat("Gain"));
    m_shader->setFloat("uThreshold", getFloat("Threshold"));
    m_shader->setFloat("uSmooth", getFloat("Smooth"));
    m_shader->setInt("uMode", getInt("Mode"));
    renderer->drawFullscreenQuad();
    m_shader->unbind();

    m_prevFrame->bind();
    renderer->drawTexture(inTex, 0, 0, w, h, false, true);
    m_flowAccum[1 - m_front]->blitFrom(m_outputTarget.get());
    m_front = 1 - m_front;

    glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, 0);
    RenderTarget::unbind();
}

// ===========================================================================
// CurvesModule
// ===========================================================================

static const char* s_curvesFrag = R"(#version 330 core
uniform sampler2D uInput;
uniform sampler2D uLut;
uniform float uSat;
in vec2 vUV;
out vec4 fragColor;
void main() {
    vec4 c = texture(uInput, vUV);
    float r = texture(uLut, vec2(clamp(c.r, 0.0, 1.0), 0.5)).r;
    float g = texture(uLut, vec2(clamp(c.g, 0.0, 1.0), 0.5)).g;
    float b = texture(uLut, vec2(clamp(c.b, 0.0, 1.0), 0.5)).b;
    vec3 rgb = vec3(r, g, b);
    float l = dot(rgb, vec3(0.299, 0.587, 0.114));
    rgb = clamp(mix(vec3(l), rgb, uSat), 0.0, 1.0);
    fragColor = vec4(rgb, c.a);
}
)";

CurvesModule::CurvesModule() : Module("Curves", ModuleCategory::Effect) {
    m_description = "5-point tone curve grading (Shadows / Midtones / Highlights + RGB bias)";
    setInputCount(1);
    addFloat("Black", 0.0f, 0.0f, 0.5f);
    addFloat("Shadows", 0.25f, 0.0f, 1.0f);
    addFloat("Midtones", 0.50f, 0.0f, 1.0f);
    addFloat("Highlights", 0.75f, 0.0f, 1.0f);
    addFloat("White", 1.0f, 0.5f, 1.0f);
    addFloat("Red Bias", 0.0f, -0.5f, 0.5f);
    addFloat("Green Bias", 0.0f, -0.5f, 0.5f);
    addFloat("Blue Bias", 0.0f, -0.5f, 0.5f);
    addFloat("Saturation", 1.0f, 0.0f, 2.0f);
}

static float catmullRom(float p0, float p1, float p2, float p3, float t) {
    float t2 = t * t, t3 = t2 * t;
    return 0.5f * ((2.0f * p1) + (-p0 + p2) * t +
                   (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2 +
                   (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t3);
}

void CurvesModule::rebuildLUT() {
    float y[5] = {getFloat("Black"), getFloat("Shadows"), getFloat("Midtones"), getFloat("Highlights"), getFloat("White")};
    float rb = getFloat("Red Bias"), gb = getFloat("Green Bias"), bb = getFloat("Blue Bias");
    uint8_t px[256 * 4];
    for (int i = 0; i < 256; i++) {
        float x = float(i) / 255.0f;
        float s = x * 4.0f;
        int idx = std::clamp(int(s), 0, 3);
        float t = s - float(idx);
        float p0 = y[std::max(0, idx - 1)];
        float p1 = y[idx];
        float p2 = y[std::min(4, idx + 1)];
        float p3 = y[std::min(4, idx + 2)];
        float m = std::clamp(catmullRom(p0, p1, p2, p3, t), 0.0f, 1.0f);
        float bell = 4.0f * x * (1.0f - x);
        px[i * 4 + 0] = uint8_t(std::clamp(m + rb * bell, 0.0f, 1.0f) * 255.0f);
        px[i * 4 + 1] = uint8_t(std::clamp(m + gb * bell, 0.0f, 1.0f) * 255.0f);
        px[i * 4 + 2] = uint8_t(std::clamp(m + bb * bell, 0.0f, 1.0f) * 255.0f);
        px[i * 4 + 3] = 255;
    }
    glBindTexture(GL_TEXTURE_2D, m_lutTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 256, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glBindTexture(GL_TEXTURE_2D, 0);
}

bool CurvesModule::initialize(int width, int height) {
    if (!Module::initialize(width, height)) return false;
    m_shader = std::make_unique<ShaderProgram>();
    if (!m_shader->compileFromSource(s_simVert, s_curvesFrag)) return false;
    glGenTextures(1, &m_lutTex);
    glBindTexture(GL_TEXTURE_2D, m_lutTex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
    m_lastHash = -999.0f;
    return true;
}

void CurvesModule::shutdown() {
    if (m_lutTex) { glDeleteTextures(1, &m_lutTex); m_lutTex = 0; }
    Module::shutdown();
}

void CurvesModule::render(Renderer* renderer, float) {
    if (!m_outputTarget || !m_shader) return;
    float h = getFloat("Black") * 1.1f + getFloat("Shadows") * 2.3f + getFloat("Midtones") * 3.7f +
              getFloat("Highlights") * 5.1f + getFloat("White") * 7.3f +
              getFloat("Red Bias") * 11.0f + getFloat("Green Bias") * 13.0f + getFloat("Blue Bias") * 17.0f;
    if (std::fabs(h - m_lastHash) > 1e-5f) {
        m_lastHash = h;
        rebuildLUT();
    }
    m_outputTarget->bind();
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    m_shader->bind();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, getInputTexture(0) ? getInputTexture(0) : renderer->getBlackTexture());
    m_shader->setInt("uInput", 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, m_lutTex);
    m_shader->setInt("uLut", 1);
    m_shader->setFloat("uSat", getFloat("Saturation"));
    renderer->drawFullscreenQuad();
    m_shader->unbind();
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, 0);
    RenderTarget::unbind();
}

// ===========================================================================
// LUTModule (.cube 3D LUT + built-in cinematic looks)
// ===========================================================================

static const char* s_lutFrag = R"(#version 330 core
uniform sampler2D uInput;
uniform sampler3D uLut;
uniform float uStrength;
uniform float uLutSize;
in vec2 vUV;
out vec4 fragColor;
void main() {
    vec4 src = texture(uInput, vUV);
    float scale = (uLutSize - 1.0) / uLutSize;
    float offset = 0.5 / uLutSize;
    vec3 uvw = clamp(src.rgb, 0.0, 1.0) * scale + offset;
    vec3 graded = texture(uLut, uvw).rgb;
    fragColor = vec4(mix(src.rgb, graded, uStrength), src.a);
}
)";

LUTModule::LUTModule() : Module("LUT", ModuleCategory::Color) {
    m_description = "3D Color Lookup Table (.cube file or built-in film looks)";
    setInputCount(1);
    addFile("File", "3D LUT|*.cube|All files|*.*");
    addEnum("Built-in Look", 1, {"Neutral", "Teal & Orange", "Cyberpunk Neon", "Noir Contrast", "Warm Film", "Bleach Bypass"});
    addFloat("Strength", 1.0f, 0.0f, 1.0f);
}

bool LUTModule::initialize(int width, int height) {
    if (!Module::initialize(width, height)) return false;
    m_shader = std::make_unique<ShaderProgram>();
    if (!m_shader->compileFromSource(s_simVert, s_lutFrag)) return false;
    glGenTextures(1, &m_lut3D);
    glBindTexture(GL_TEXTURE_3D, m_lut3D);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_3D, 0);
    buildBuiltinLook(getInt("Built-in Look"));
    return true;
}

void LUTModule::shutdown() {
    if (m_lut3D) { glDeleteTextures(1, &m_lut3D); m_lut3D = 0; }
    Module::shutdown();
}

void LUTModule::buildBuiltinLook(int lookIndex) {
    const int N = 16;
    m_lutSize = N;
    std::vector<float> data(size_t(N) * N * N * 3);
    for (int b = 0; b < N; b++) {
        for (int g = 0; g < N; g++) {
            for (int r = 0; r < N; r++) {
                float fr = r / float(N - 1), fg = g / float(N - 1), fb = b / float(N - 1);
                float lum = 0.299f * fr + 0.587f * fg + 0.114f * fb;
                float or_ = fr, og = fg, ob = fb;
                if (lookIndex == 1) { // Teal & Orange
                    or_ = std::clamp(fr + 0.18f * lum - 0.08f * (1.0f - lum), 0.0f, 1.0f);
                    og = std::clamp(fg + 0.03f * (1.0f - lum), 0.0f, 1.0f);
                    ob = std::clamp(fb + 0.22f * (1.0f - lum) - 0.14f * lum, 0.0f, 1.0f);
                } else if (lookIndex == 2) { // Cyberpunk Neon
                    or_ = std::clamp(std::pow(fr, 0.85f) * 1.1f + 0.12f * (1.0f - lum), 0.0f, 1.0f);
                    og = std::clamp(fg * 0.82f + 0.06f * lum, 0.0f, 1.0f);
                    ob = std::clamp(fb * 1.15f + 0.16f * (1.0f - lum), 0.0f, 1.0f);
                } else if (lookIndex == 3) { // Noir
                    float c = std::clamp((lum - 0.5f) * 1.45f + 0.5f, 0.0f, 1.0f);
                    or_ = og = ob = c;
                } else if (lookIndex == 4) { // Warm Film
                    or_ = std::clamp(std::pow(fr, 0.9f) * 1.06f, 0.0f, 1.0f);
                    og = std::clamp(std::pow(fg, 0.95f) * 1.01f, 0.0f, 1.0f);
                    ob = std::clamp(std::pow(fb, 1.12f) * 0.92f + 0.03f, 0.0f, 1.0f);
                } else if (lookIndex == 5) { // Bleach Bypass
                    float c = std::clamp((lum - 0.5f) * 1.35f + 0.5f, 0.0f, 1.0f);
                    or_ = 0.5f * fr + 0.5f * c;
                    og = 0.5f * fg + 0.5f * c;
                    ob = 0.5f * fb + 0.5f * c;
                }
                size_t idx = (size_t(b) * N * N + size_t(g) * N + size_t(r)) * 3;
                data[idx + 0] = or_; data[idx + 1] = og; data[idx + 2] = ob;
            }
        }
    }
    glBindTexture(GL_TEXTURE_3D, m_lut3D);
    glTexImage3D(GL_TEXTURE_3D, 0, GL_RGB16F, N, N, N, 0, GL_RGB, GL_FLOAT, data.data());
    glBindTexture(GL_TEXTURE_3D, 0);
    m_loadedLook = lookIndex;
}

bool LUTModule::loadCubeFile(const std::string& path) {
    std::ifstream f(fs::u8path(Platform::resolvePath(path)));
    if (!f) return false;
    int size = 0;
    std::vector<float> data;
    std::string line;
    while (std::getline(f, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ss(line);
        std::string tok;
        ss >> tok;
        if (tok == "LUT_3D_SIZE") {
            ss >> size;
            if (size < 2 || size > 65) return false;
            data.reserve(size_t(size) * size * size * 3);
        } else if (tok == "TITLE" || tok == "DOMAIN_MIN" || tok == "DOMAIN_MAX") {
            continue;
        } else {
            try {
                float r = std::stof(tok), g = 0.0f, b = 0.0f;
                if (ss >> g >> b) { data.push_back(r); data.push_back(g); data.push_back(b); }
            } catch (...) {}
        }
    }
    if (size < 2 || data.size() != size_t(size) * size * size * 3) return false;
    m_lutSize = size;
    glBindTexture(GL_TEXTURE_3D, m_lut3D);
    glTexImage3D(GL_TEXTURE_3D, 0, GL_RGB16F, size, size, size, 0, GL_RGB, GL_FLOAT, data.data());
    glBindTexture(GL_TEXTURE_3D, 0);
    std::cout << "[LUT] Loaded " << path << " (" << size << "^3)" << std::endl;
    return true;
}

void LUTModule::render(Renderer* renderer, float) {
    if (!m_outputTarget || !m_shader) return;
    const std::string& file = getString("File");
    int look = getInt("Built-in Look");
    if (file != m_loadedFile) {
        m_loadedFile = file;
        if (file.empty() || !loadCubeFile(file)) buildBuiltinLook(look);
    } else if (file.empty() && look != m_loadedLook) {
        buildBuiltinLook(look);
    }
    m_outputTarget->bind();
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    m_shader->bind();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, getInputTexture(0) ? getInputTexture(0) : renderer->getBlackTexture());
    m_shader->setInt("uInput", 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_3D, m_lut3D);
    m_shader->setInt("uLut", 1);
    m_shader->setFloat("uStrength", getFloat("Strength"));
    m_shader->setFloat("uLutSize", float(m_lutSize));
    renderer->drawFullscreenQuad();
    m_shader->unbind();
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_3D, 0);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, 0);
    RenderTarget::unbind();
}

// ===========================================================================
// ImageAnalyzeModule
// ===========================================================================

ImageAnalyzeModule::ImageAnalyzeModule() : Module("ImageAnalyze", ModuleCategory::Special) {
    m_description = "Measures input luminance & motion for LinkSource::ImageLuma / ImageMotion";
    setInputCount(1);
    addFloat("Smoothing", 0.4f, 0.0f, 0.95f);
    addFloat("Motion Gain", 4.0f, 0.5f, 16.0f);
}

bool ImageAnalyzeModule::initialize(int width, int height) {
    if (!Module::initialize(width, height)) return false;
    m_tiny = std::make_unique<RenderTarget>();
    m_tiny->create(32, 18);
    m_currPx.assign(32 * 18 * 4, 0);
    m_prevPx.assign(32 * 18 * 4, 0);
    return true;
}

void ImageAnalyzeModule::shutdown() {
    m_tiny.reset();
    Module::shutdown();
}

void ImageAnalyzeModule::render(Renderer* renderer, float) {
    uint32_t tex = getInputTexture(0);
    if (!tex || !m_tiny) return;
    m_tiny->bind();
    renderer->drawTexture(tex, 0, 0, 32, 18, false, true);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, 32, 18, GL_RGBA, GL_UNSIGNED_BYTE, m_currPx.data());
    RenderTarget::unbind();

    double lumSum = 0.0, diffSum = 0.0;
    const size_t n = 32 * 18;
    for (size_t i = 0; i < n; i++) {
        float r = m_currPx[i * 4 + 0] / 255.0f;
        float g = m_currPx[i * 4 + 1] / 255.0f;
        float b = m_currPx[i * 4 + 2] / 255.0f;
        float pr = m_prevPx[i * 4 + 0] / 255.0f;
        float pg = m_prevPx[i * 4 + 1] / 255.0f;
        float pb = m_prevPx[i * 4 + 2] / 255.0f;
        lumSum += 0.299 * r + 0.587 * g + 0.114 * b;
        diffSum += (std::fabs(r - pr) + std::fabs(g - pg) + std::fabs(b - pb)) / 3.0;
    }
    std::swap(m_currPx, m_prevPx);
    float sm = std::clamp(getFloat("Smoothing"), 0.0f, 0.95f);
    float instLuma = std::clamp(float(lumSum / n), 0.0f, 1.0f);
    float instMotion = std::clamp(float(diffSum / n) * getFloat("Motion Gain"), 0.0f, 1.0f);
    m_luma = m_luma * sm + instLuma * (1.0f - sm);
    m_motion = m_motion * sm + instMotion * (1.0f - sm);
    if (m_context.imageLumaOut) *m_context.imageLumaOut = m_luma;
    if (m_context.imageMotionOut) *m_context.imageMotionOut = m_motion;
}

// ===========================================================================
// PaletteModule
// ===========================================================================

static const char* s_paletteFrag = R"(#version 330 core
uniform sampler2D uInput;
uniform vec3 uPal[5];
uniform int uMode;
in vec2 vUV;
out vec4 fragColor;
void main() {
    if (uMode == 0) {
        int idx = clamp(int(vUV.x * 5.0), 0, 4);
        fragColor = vec4(uPal[idx], 1.0);
    } else {
        vec4 src = texture(uInput, vUV);
        vec3 best = uPal[0];
        float bestD = 1e9;
        for (int i = 0; i < 5; i++) {
            vec3 d = src.rgb - uPal[i];
            float dist = dot(d, d);
            if (dist < bestD) { bestD = dist; best = uPal[i]; }
        }
        fragColor = vec4(best, src.a);
    }
}
)";

PaletteModule::PaletteModule() : Module("Palette", ModuleCategory::Color) {
    m_description = "Extract a 5-color palette from the input or quantize to it";
    setInputCount(1);
    addEnum("Mode", 0, {"Palette Swatches", "Quantize Input"});
    addFloat("Smoothing", 0.5f, 0.0f, 0.95f);
}

bool PaletteModule::initialize(int width, int height) {
    if (!Module::initialize(width, height)) return false;
    m_shader = std::make_unique<ShaderProgram>();
    if (!m_shader->compileFromSource(s_simVert, s_paletteFrag)) return false;
    m_tiny = std::make_unique<RenderTarget>();
    m_tiny->create(24, 16);
    m_px.assign(24 * 16 * 4, 0);
    m_colors = {0.1f,0.1f,0.2f, 0.2f,0.5f,0.8f, 0.9f,0.3f,0.5f, 0.95f,0.8f,0.2f, 0.95f,0.95f,0.95f};
    return true;
}

void PaletteModule::shutdown() {
    m_tiny.reset();
    Module::shutdown();
}

void PaletteModule::extractPalette(uint32_t tex, Renderer* renderer) {
    m_tiny->bind();
    renderer->drawTexture(tex, 0, 0, 24, 16, false, true);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, 24, 16, GL_RGBA, GL_UNSIGNED_BYTE, m_px.data());
    RenderTarget::unbind();

    const int N = 24 * 16;
    float cents[5][3];
    for (int k = 0; k < 5; k++) {
        size_t idx = size_t((k * N) / 5) * 4;
        cents[k][0] = m_px[idx + 0] / 255.0f;
        cents[k][1] = m_px[idx + 1] / 255.0f;
        cents[k][2] = m_px[idx + 2] / 255.0f;
    }
    for (int it = 0; it < 4; it++) {
        float sum[5][3] = {};
        int cnt[5] = {};
        for (int i = 0; i < N; i++) {
            float r = m_px[i * 4 + 0] / 255.0f;
            float g = m_px[i * 4 + 1] / 255.0f;
            float b = m_px[i * 4 + 2] / 255.0f;
            int best = 0;
            float bestD = 1e9f;
            for (int k = 0; k < 5; k++) {
                float dr = r - cents[k][0], dg = g - cents[k][1], db = b - cents[k][2];
                float d = dr * dr + dg * dg + db * db;
                if (d < bestD) { bestD = d; best = k; }
            }
            sum[best][0] += r; sum[best][1] += g; sum[best][2] += b;
            cnt[best]++;
        }
        for (int k = 0; k < 5; k++) {
            if (cnt[k] > 0) {
                cents[k][0] = sum[k][0] / cnt[k];
                cents[k][1] = sum[k][1] / cnt[k];
                cents[k][2] = sum[k][2] / cnt[k];
            }
        }
    }
    float sm = std::clamp(getFloat("Smoothing"), 0.0f, 0.95f);
    for (int k = 0; k < 5; k++) {
        for (int c = 0; c < 3; c++) {
            m_colors[k * 3 + c] = m_colors[k * 3 + c] * sm + cents[k][c] * (1.0f - sm);
        }
    }
}

void PaletteModule::render(Renderer* renderer, float) {
    if (!m_outputTarget || !m_shader) return;
    uint32_t tex = getInputTexture(0);
    if (tex && (m_frameSkip++ % 3 == 0)) extractPalette(tex, renderer);

    m_outputTarget->bind();
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    m_shader->bind();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex ? tex : renderer->getBlackTexture());
    m_shader->setInt("uInput", 0);
    for (int i = 0; i < 5; i++) {
        m_shader->setVec3("uPal[" + std::to_string(i) + "]",
                          m_colors[i * 3 + 0], m_colors[i * 3 + 1], m_colors[i * 3 + 2]);
    }
    m_shader->setInt("uMode", getInt("Mode"));
    renderer->drawFullscreenQuad();
    m_shader->unbind();
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, 0);
    RenderTarget::unbind();
}

} // namespace Fractal
