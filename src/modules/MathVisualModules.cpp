// MathVisualModules.cpp - Laser, Moving-Strobe, Oscilloscope & Math Visualizers

#include "modules/MathVisualModules.h"
#include "core/GL.h"
#include "core/MathUtil.h"
#include "core/RenderTarget.h"
#include "core/Renderer.h"
#include "core/ShaderProgram.h"

#include <algorithm>
#include <cmath>

namespace Fractal {

static constexpr float kPi = 3.14159265358979323846f;
static constexpr float kTau = 6.28318530717958647692f;

static const char* s_quadVert = R"(#version 330 core
layout(location = 0) in vec2 position;
layout(location = 1) in vec2 texCoord;
out vec2 vUV;
void main() {
    vUV = texCoord;
    gl_Position = vec4(position, 0.0, 1.0);
}
)";

// Screen-space / 3D-projected ribbon shader for glowing laser lines
static const char* s_ribbonVert = R"(#version 330 core
layout(location = 0) in vec3 aCurr;
layout(location = 1) in vec3 aNext;
layout(location = 2) in float aSide;
layout(location = 3) in float aU;
uniform mat4 uMVP;
uniform float uHalfWidth;
uniform float uAspect;
out float vSide;
out float vU;
void main() {
    vec4 pc = uMVP * vec4(aCurr, 1.0);
    vec4 pn = uMVP * vec4(aNext, 1.0);
    vec2 sc = pc.xy / max(0.001, abs(pc.w));
    vec2 sn = pn.xy / max(0.001, abs(pn.w));
    vec2 d = (sn - sc) * vec2(uAspect, 1.0);
    float len = length(d);
    vec2 dir = (len > 1e-5) ? (d / len) : vec2(1.0, 0.0);
    vec2 nrm = vec2(-dir.y, dir.x);
    vec4 pos = pc;
    pos.xy += nrm * aSide * uHalfWidth * max(0.001, abs(pc.w)) * vec2(1.0 / max(0.1, uAspect), 1.0);
    gl_Position = pos;
    vSide = aSide;
    vU = aU;
}
)";

static const char* s_ribbonFrag = R"(#version 330 core
uniform float uHue;
uniform float uHueSpread;
uniform float uGlow;
uniform float uAlpha;
uniform vec4 uColorMul;
uniform int uUseColorMul;
uniform int uFadeHead;
in float vSide;
in float vU;
out vec4 fragColor;

vec3 hsv2rgb(vec3 c) {
    vec3 p = abs(fract(c.xxx + vec3(1.0, 2.0 / 3.0, 1.0 / 3.0)) * 6.0 - 3.0);
    return c.z * mix(vec3(1.0), clamp(p - 1.0, 0.0, 1.0), c.y);
}

void main() {
    float d = abs(vSide);
    float core = smoothstep(0.32, 0.0, d);
    float halo = exp(-d * d * 4.5) * uGlow;
    float fade = (uFadeHead == 1) ? smoothstep(0.0, 0.25, vU) : 1.0;
    vec3 col = hsv2rgb(vec3(fract(uHue + vU * uHueSpread), 0.9, 1.0));
    if (uUseColorMul == 1) col = uColorMul.rgb;
    vec3 rgb = col * (core * 1.4 + halo) + vec3(1.0) * (core * core * 0.75);
    float a = clamp((core + halo * 0.65) * uAlpha * fade, 0.0, 1.0);
    fragColor = vec4(rgb * fade, a);
}
)";

// Extrude a sequence of 3D points into a triangle-strip ribbon compatible with s_ribbonVert
// Vertex layout: [curr.xyz, next.xyz, side, u] = 8 floats
static void buildRibbonStrip(const std::vector<float>& xyz, std::vector<float>& outVerts, bool closed) {
    outVerts.clear();
    const size_t n = xyz.size() / 3;
    if (n < 2) return;
    outVerts.reserve((n + (closed ? 1 : 0)) * 16);
    for (size_t i = 0; i < n; i++) {
        size_t iNext = (i + 1 < n) ? (i + 1) : (closed ? (1 % n) : i);
        size_t iPrev = (i > 0) ? (i - 1) : (closed ? n - 1 : 0);
        float cx = xyz[i * 3 + 0], cy = xyz[i * 3 + 1], cz = xyz[i * 3 + 2];
        float nx = xyz[iNext * 3 + 0], ny = xyz[iNext * 3 + 1], nz = xyz[iNext * 3 + 2];
        if (i + 1 == n && !closed) {
            // Extrapolate tangent forward cleanly for final endpoint
            nx = cx + (cx - xyz[iPrev * 3 + 0]);
            ny = cy + (cy - xyz[iPrev * 3 + 1]);
            nz = cz + (cz - xyz[iPrev * 3 + 2]);
        }
        float u = (n > 1) ? float(i) / float(n - 1) : 0.0f;
        outVerts.insert(outVerts.end(), {cx, cy, cz, nx, ny, nz, -1.0f, u});
        outVerts.insert(outVerts.end(), {cx, cy, cz, nx, ny, nz,  1.0f, u});
    }
    if (closed) {
        size_t iNext = (n > 1) ? 1 : 0;
        outVerts.insert(outVerts.end(), {xyz[0], xyz[1], xyz[2], xyz[iNext * 3], xyz[iNext * 3 + 1], xyz[iNext * 3 + 2], -1.0f, 1.0f});
        outVerts.insert(outVerts.end(), {xyz[0], xyz[1], xyz[2], xyz[iNext * 3], xyz[iNext * 3 + 1], xyz[iNext * 3 + 2],  1.0f, 1.0f});
    }
}

static bool initRibbonGL(std::unique_ptr<ShaderProgram>& shader, uint32_t& vao, uint32_t& vbo) {
    shader = std::make_unique<ShaderProgram>();
    if (!shader->compileFromSource(s_ribbonVert, s_ribbonFrag)) return false;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 32, (void*)0);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 32, (void*)12);
    glEnableVertexAttribArray(2); glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, 32, (void*)24);
    glEnableVertexAttribArray(3); glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, 32, (void*)28);
    glBindVertexArray(0);
    return true;
}

// ===========================================================================
// 1. BeamStrobeModule - Projector Moving-Point "Fake Strobe" & Laser Fans
// ===========================================================================

static const char* s_beamFrag = R"(#version 330 core
uniform vec2 uRes;
uniform float uTime;
uniform int uMode;
uniform int uCount;
uniform float uSize;
uniform float uHardness;
uniform vec2 uCenter;
uniform float uSpread;
uniform float uSpeed;
uniform float uRotation;
uniform float uStrobeHz;
uniform float uDuty;
uniform float uHue;
uniform float uSat;
uniform float uWhiteCore;
uniform float uAudio;
in vec2 vUV;
out vec4 fragColor;

vec3 hsv2rgb(vec3 c) {
    vec3 p = abs(fract(c.xxx + vec3(1.0, 2.0 / 3.0, 1.0 / 3.0)) * 6.0 - 3.0);
    return c.z * mix(vec3(1.0), clamp(p - 1.0, 0.0, 1.0), c.y);
}

float hash11(float p) {
    p = fract(p * 0.1031);
    p *= p + 33.33;
    p *= p + p;
    return fract(p);
}

float sdSegment(vec2 p, vec2 a, vec2 b) {
    vec2 pa = p - a, ba = b - a;
    float h = clamp(dot(pa, ba) / max(1e-6, dot(ba, ba)), 0.0, 1.0);
    return length(pa - ba * h);
}

void main() {
    float aspect = uRes.x / max(1.0, uRes.y);
    vec2 uv = (vUV * 2.0 - 1.0);
    uv.x *= aspect;

    // Strobe gate (uStrobeHz == 0 -> always on; >0 -> crisp strobe duty cycle)
    float gate = 1.0;
    if (uStrobeHz > 0.05) {
        float ph = fract(uTime * uStrobeHz);
        gate = (ph < clamp(uDuty, 0.03, 0.98)) ? 1.0 : 0.0;
    }

    vec2 cOff = (uCenter * 2.0 - 1.0) * vec2(aspect, 1.0);
    float ca = cos(uRotation), sa = sin(uRotation);
    mat2 rot = mat2(ca, -sa, sa, ca);
    vec2 p = rot * (uv - cOff);

    float t = uTime * uSpeed;
    float size = max(0.005, uSize * (1.0 + uAudio * 0.6));
    float hard = mix(2.0, 18.0, clamp(uHardness, 0.0, 1.0));
    float intensity = 0.0;
    vec3 accum = vec3(0.0);

    int n = clamp(uCount, 1, 32);
    for (int i = 0; i < 32; i++) {
        if (i >= n) break;
        float fi = float(i);
        float frac = (n > 1) ? fi / float(n - 1) : 0.0;
        vec3 col = hsv2rgb(vec3(fract(uHue + frac * 0.18), uSat, 1.0));

        if (uMode == 0) {
            // Moving points (Lissajous / orbital projector dots)
            float ang = t * 1.3 + fi * (6.2831853 / float(n));
            vec2 pos = (n == 1)
                ? vec2(0.0)
                : vec2(cos(ang + sin(t * 0.7) * 0.6), sin(ang * 1.5)) * uSpread * vec2(aspect * 0.65, 0.65);
            float d = length(p - pos);
            float b = exp(-pow(d / size, 1.4) * hard * 0.35) + smoothstep(size * 0.45, 0.0, d) * 0.7;
            accum += col * b;
            intensity = max(intensity, b);
        } else if (uMode == 1) {
            // Laser Fans from emitter origin
            float span = uSpread * 1.35;
            float a = -span + 2.0 * span * frac + sin(t * 1.8 + fi * 0.35) * 0.25 * uSpread;
            vec2 dir = vec2(sin(a), -cos(a));
            vec2 o = vec2(0.0, 0.85);
            float d = sdSegment(p, o, o + dir * 3.5);
            float b = exp(-d / (size * 0.45) * hard * 0.28) + smoothstep(size * 0.22, 0.0, d);
            accum += col * b;
            intensity = max(intensity, b);
        } else if (uMode == 2) {
            // Cross Beams (sweeping scanning blades)
            float a = t + fi * (3.14159265 / float(n));
            vec2 dir = vec2(cos(a), sin(a));
            float d = abs(dot(p, vec2(-dir.y, dir.x)));
            float b = exp(-d / (size * 0.4) * hard * 0.25) + smoothstep(size * 0.18, 0.0, d);
            accum += col * b;
            intensity = max(intensity, b);
        } else if (uMode == 3) {
            // Ring Scanner (orbiting laser ring dots + radial beams)
            float a = t * 1.5 + fi * (6.2831853 / float(n));
            vec2 pt = vec2(cos(a), sin(a)) * uSpread * 0.75;
            float d = length(p - pt);
            float b = exp(-d / size * hard * 0.32) + smoothstep(size * 0.35, 0.0, d);
            accum += col * b;
            intensity = max(intensity, b);
        } else {
            // Random Strobe Jump (snapping stage strobe positions at strobe ticks)
            float stepIdx = floor(uTime * max(1.0, uStrobeHz > 0.05 ? uStrobeHz : (uSpeed * 6.0)));
            float rx = (hash11(stepIdx * 13.7 + fi * 3.1) * 2.0 - 1.0) * uSpread * aspect * 0.75;
            float ry = (hash11(stepIdx * 29.3 + fi * 7.9) * 2.0 - 1.0) * uSpread * 0.75;
            float d = length(p - vec2(rx, ry));
            float b = exp(-d / size * hard * 0.3) + smoothstep(size * 0.45, 0.0, d);
            accum += col * b;
            intensity = max(intensity, b);
        }
    }

    vec3 outCol = mix(accum, vec3(length(accum) * 0.75 + intensity * 0.4), uWhiteCore * smoothstep(0.35, 1.1, intensity));
    outCol *= gate;
    fragColor = vec4(clamp(outCol, 0.0, 1.0), 1.0);
}
)";

BeamStrobeModule::BeamStrobeModule() : Module("BeamStrobe", ModuleCategory::Geometry) {
    m_description = "Projector moving-point fake strobe, laser fans, cross beams & ring scanner (link Move X/Y to audio or Math Funcs)";
    addEnum("Pattern", 0, {"Moving Points", "Laser Fans", "Cross Beams", "Ring Scanner", "Random Jump"});
    addInt("Count", 6, 1, 32);
    addFloat("Spot Size", 0.08f, 0.01f, 0.45f);
    addFloat("Hardness", 0.75f, 0.0f, 1.0f);
    addFloat("Move X", 0.5f, 0.0f, 1.0f);
    addFloat("Move Y", 0.5f, 0.0f, 1.0f);
    addFloat("Spread", 0.75f, 0.0f, 1.5f);
    addFloat("Speed", 1.2f, 0.0f, 8.0f);
    addFloat("Rotation", 0.0f, -6.283f, 6.283f);
    addFloat("Strobe Hz", 0.0f, 0.0f, 30.0f);
    addFloat("Duty Cycle", 0.35f, 0.05f, 0.95f);
    addFloat("Hue", 0.55f, 0.0f, 1.0f);
    addFloat("Saturation", 0.85f, 0.0f, 1.0f);
    addFloat("White Core", 0.75f, 0.0f, 1.0f);
}

bool BeamStrobeModule::initialize(int width, int height) {
    if (!Module::initialize(width, height)) return false;
    m_shader = std::make_unique<ShaderProgram>();
    return m_shader->compileFromSource(s_quadVert, s_beamFrag);
}

void BeamStrobeModule::render(Renderer* renderer, float time) {
    if (!m_outputTarget || !m_shader) return;
    m_outputTarget->bind();
    const int w = m_outputTarget->getWidth(), h = m_outputTarget->getHeight();
    glViewport(0, 0, w, h);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    m_shader->bind();
    m_shader->setVec2("uRes", float(w), float(h));
    m_shader->setFloat("uTime", time);
    m_shader->setInt("uMode", getInt("Pattern"));
    m_shader->setInt("uCount", getInt("Count"));
    m_shader->setFloat("uSize", getFloat("Spot Size"));
    m_shader->setFloat("uHardness", getFloat("Hardness"));
    m_shader->setVec2("uCenter", getFloat("Move X"), getFloat("Move Y"));
    m_shader->setFloat("uSpread", getFloat("Spread"));
    m_shader->setFloat("uSpeed", getFloat("Speed"));
    m_shader->setFloat("uRotation", getFloat("Rotation"));
    m_shader->setFloat("uStrobeHz", getFloat("Strobe Hz"));
    m_shader->setFloat("uDuty", getFloat("Duty Cycle"));
    m_shader->setFloat("uHue", getFloat("Hue"));
    m_shader->setFloat("uSat", getFloat("Saturation"));
    m_shader->setFloat("uWhiteCore", getFloat("White Core"));
    m_shader->setFloat("uAudio", m_audio.volume);

    renderer->drawFullscreenQuad();
    m_shader->unbind();
    RenderTarget::unbind();
}

// ===========================================================================
// 2. LaserScopeModule - Glowing Laser Soundwave & XY Vectorscope
// ===========================================================================

LaserScopeModule::LaserScopeModule() : Module("LaserScope", ModuleCategory::Geometry) {
    m_description = "Glowing neon laser soundwave visualizer, stereo XY vectorscope & polar laser ring";
    addEnum("Mode", 0, {"Laser Soundwave", "Stereo XY Vectorscope", "Polar Laser Ring", "Harmonic Tunnel", "Dual Stereo Trace"});
    addFloat("Gain", 1.8f, 0.1f, 8.0f);
    addFloat("Beam Width", 0.022f, 0.004f, 0.09f);
    addFloat("Glow", 1.3f, 0.0f, 3.0f);
    addFloat("Scale", 0.88f, 0.2f, 1.8f);
    addFloat("Rotation", 0.0f, -6.283f, 6.283f);
    addFloat("Hue", 0.38f, 0.0f, 1.0f);
    addFloat("Hue Spread", 0.25f, 0.0f, 1.5f);
    addInt("Echoes", 2, 1, 5);
    addBool("Trigger Sync", true);
}

bool LaserScopeModule::initialize(int width, int height) {
    if (!Module::initialize(width, height)) return false;
    return initRibbonGL(m_shader, m_vao, m_vbo);
}

void LaserScopeModule::shutdown() {
    if (m_vao) { glDeleteVertexArrays(1, &m_vao); m_vao = 0; }
    if (m_vbo) { glDeleteBuffers(1, &m_vbo); m_vbo = 0; }
    Module::shutdown();
}

void LaserScopeModule::render(Renderer*, float time) {
    if (!m_outputTarget || !m_shader) return;
    const int w = m_outputTarget->getWidth(), h = m_outputTarget->getHeight();
    const float aspect = float(w) / float(std::max(1, h));

    m_outputTarget->bind();
    glViewport(0, 0, w, h);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    const auto* left = m_audio.sourceWave[0] && !m_audio.sourceWave[0]->empty() ? m_audio.sourceWave[0] : m_audio.wave;
    const auto* right = m_audio.sourceWave[1] && !m_audio.sourceWave[1]->empty() ? m_audio.sourceWave[1] : left;

    const int mode = getInt("Mode");
    const float gain = getFloat("Gain");
    const float beamW = getFloat("Beam Width");
    const float glow = getFloat("Glow");
    const float scale = getFloat("Scale");
    const float rot = getFloat("Rotation");
    const float hue = getFloat("Hue");
    const float hueSpread = getFloat("Hue Spread");
    const int echoes = std::clamp(getInt("Echoes"), 1, 5);
    const bool trigSync = getBool("Trigger Sync");

    auto sampleL = [&](int i) -> float { return (left && i < int(left->size())) ? (*left)[i] : 0.0f; };
    auto sampleR = [&](int i) -> float { return (right && i < int(right->size())) ? (*right)[i] : 0.0f; };

    int nSrc = left ? int(left->size()) : 0;
    int startIdx = 0;
    if (trigSync && nSrc > 128) {
        for (int i = 1; i < nSrc / 2; i++) {
            if (sampleL(i - 1) <= 0.0f && sampleL(i) > 0.0f) { startIdx = i; break; }
        }
    }

    const int N = 220;
    const float cr = std::cos(rot), sr = std::sin(rot);
    Mat4 proj = Mat4::ortho(-aspect, aspect, -1.0f, 1.0f, -1.0f, 1.0f);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    m_shader->bind();
    m_shader->setMat4("uMVP", proj.m);
    m_shader->setFloat("uAspect", aspect);
    m_shader->setInt("uUseColorMul", 0);
    m_shader->setInt("uFadeHead", 0);
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);

    std::vector<float> pts;
    pts.reserve(N * 3);

    auto drawTrace = [&](float sc, float hOff, float alpha, bool closed, int channelMode) {
        pts.clear();
        for (int i = 0; i < N; i++) {
            float u = float(i) / float(N - 1);
            int idx = (nSrc > 0) ? (startIdx + (i * std::max(1, nSrc - startIdx - 1)) / (N - 1)) % nSrc : 0;
            float l = sampleL(idx) * gain;
            float r = sampleR(idx) * gain;
            // Subtle idle breath when audio is completely quiet so laser beam stays visibly alive
            if (nSrc == 0 || (std::fabs(l) < 1e-4f && std::fabs(r) < 1e-4f)) {
                l = 0.04f * std::sin(u * kTau * 2.0f + time * 3.0f);
                r = 0.04f * std::cos(u * kTau * 2.0f + time * 3.0f);
            }
            float x = 0.0f, y = 0.0f;
            if (mode == 0 || mode == 4) {
                // Soundwave (or Dual Stereo Trace)
                x = (u * 2.0f - 1.0f) * aspect * 0.92f;
                float val = (channelMode == 1) ? r : l;
                y = std::clamp(val, -1.1f, 1.1f) * 0.65f + (mode == 4 ? (channelMode == 0 ? 0.32f : -0.32f) : 0.0f);
            } else if (mode == 1) {
                // Stereo XY Vectorscope (45 deg rotated Lissajous audio phase)
                x = (l - r) * 0.55f * aspect;
                y = (l + r) * 0.55f;
            } else if (mode == 2) {
                // Polar Laser Ring
                float ang = u * kTau;
                float rad = 0.45f + l * 0.32f;
                x = std::cos(ang) * rad;
                y = std::sin(ang) * rad;
            } else {
                // Harmonic Tunnel
                float ang = u * kTau * 2.0f + time * 0.8f;
                float rad = 0.35f + 0.35f * (0.5f + 0.5f * std::sin(u * kTau * 3.0f - time * 2.0f)) + l * 0.25f;
                x = std::cos(ang) * rad;
                y = std::sin(ang) * rad;
            }
            float rx = (x * cr - y * sr) * sc;
            float ry = (x * sr + y * cr) * sc;
            pts.insert(pts.end(), {rx, ry, 0.0f});
        }
        buildRibbonStrip(pts, m_verts, closed);
        if (!m_verts.empty()) {
            m_shader->setFloat("uHalfWidth", beamW);
            m_shader->setFloat("uGlow", glow);
            m_shader->setFloat("uHue", std::fmod(hue + hOff + 10.0f, 1.0f));
            m_shader->setFloat("uHueSpread", hueSpread);
            m_shader->setFloat("uAlpha", alpha);
            glBufferData(GL_ARRAY_BUFFER, m_verts.size() * sizeof(float), m_verts.data(), GL_STREAM_DRAW);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, GLsizei(m_verts.size() / 8));
        }
    };

    const bool isClosed = (mode == 2);
    for (int e = 0; e < echoes; e++) {
        float sc = scale * (1.0f - float(e) * 0.12f);
        float alpha = 1.0f / float(e + 1);
        drawTrace(sc, float(e) * 0.08f, alpha, isClosed, 0);
        if (mode == 4) drawTrace(sc, float(e) * 0.08f + 0.45f, alpha, false, 1);
    }

    glBindVertexArray(0);
    m_shader->unbind();
    glDisable(GL_BLEND);
    RenderTarget::unbind();
}

// ===========================================================================
// 3. StrangeAttractorModule - 3D Chaos Attractors
// ===========================================================================

StrangeAttractorModule::StrangeAttractorModule() : Module("StrangeAttractor", ModuleCategory::Geometry) {
    m_description = "3D Chaos math attractors (Lorenz, Rossler, Aizawa, Thomas, Halvorsen, Dadras) as glowing laser trails";
    addEnum("System", 0, {"Lorenz", "Rossler", "Aizawa", "Thomas", "Halvorsen", "Dadras"});
    addInt("Points", 1400, 200, 4000);
    addFloat("Chaos Param", 1.0f, 0.6f, 1.5f);
    addFloat("Step Size", 0.008f, 0.002f, 0.025f);
    addFloat("Scale", 1.0f, 0.3f, 2.5f);
    addFloat("Rotate Speed", 0.45f, -3.0f, 3.0f);
    addFloat("Beam Width", 0.012f, 0.003f, 0.05f);
    addFloat("Glow", 1.0f, 0.0f, 2.5f);
    addFloat("Hue", 0.58f, 0.0f, 1.0f);
    addFloat("Hue Range", 0.45f, 0.0f, 1.5f);
    addFloat("Audio Displace", 0.12f, 0.0f, 0.6f);
}

bool StrangeAttractorModule::initialize(int width, int height) {
    if (!Module::initialize(width, height)) return false;
    return initRibbonGL(m_shader, m_vao, m_vbo);
}

void StrangeAttractorModule::shutdown() {
    if (m_vao) { glDeleteVertexArrays(1, &m_vao); m_vao = 0; }
    if (m_vbo) { glDeleteBuffers(1, &m_vbo); m_vbo = 0; }
    Module::shutdown();
}

void StrangeAttractorModule::rebuildTrail(int model, int count, float chaos, float stepDt, float scale, float displace) {
    m_pts.clear();
    m_pts.reserve(size_t(count) * 3);
    double x = 0.1, y = 0.0, z = 0.0;
    if (model == 0) { x = 0.1; y = 0.0; z = 0.0; }
    else if (model == 1) { x = 0.1; y = 0.1; z = 0.1; }
    else if (model == 2) { x = 0.1; y = 0.0; z = 0.0; }
    else if (model == 3) { x = 1.1; y = 1.1; z = -0.01; }
    else if (model == 4) { x = -1.48; y = -1.51; z = 2.04; }
    else { x = 1.1; y = 2.1; z = -2.0; }

    const float audioBoost = m_audio.bass * displace;
    auto step = [&](double dt) {
        double dx = 0, dy = 0, dz = 0;
        if (model == 0) {
            const double s = 10.0, r = 28.0 * chaos, b = 8.0 / 3.0;
            dx = s * (y - x); dy = x * (r - z) - y; dz = x * y - b * z;
        } else if (model == 1) {
            const double a = 0.2 * chaos, b = 0.2, c = 5.7;
            dx = -y - z; dy = x + a * y; dz = b + z * (x - c);
        } else if (model == 2) {
            const double a = 0.95 * chaos, b = 0.7, c = 0.6, d = 3.5, e = 0.25, f = 0.1;
            dx = (z - b) * x - d * y; dy = d * x + (z - b) * y;
            dz = c + a * z - (z * z * z) / 3.0 - (x * x + y * y) * (1.0 + e * z) + f * z * x * x * x;
        } else if (model == 3) {
            const double b = 0.208186 / std::max(0.4, double(chaos));
            dx = std::sin(y) - b * x; dy = std::sin(z) - b * y; dz = std::sin(x) - b * z;
        } else if (model == 4) {
            const double a = 1.4 * chaos;
            dx = -a * x - 4.0 * y - 4.0 * z - y * y;
            dy = -a * y - 4.0 * z - 4.0 * x - z * z;
            dz = -a * z - 4.0 * x - 4.0 * y - x * x;
        } else {
            const double a = 3.0 * chaos, b = 2.7, c = 1.7, d = 2.0, e = 9.0;
            dx = y - a * x + b * y * z;
            dy = c * y - x * z + z;
            dz = d * x * y - e * z;
        }
        x += dx * dt; y += dy * dt; z += dz * dt;
        // Safety clamp against divergence
        double r2 = x * x + y * y + z * z;
        if (!std::isfinite(r2) || r2 > 1e5) { x = 0.1; y = 0.1; z = 0.1; }
    };

    double dt = stepDt;
    if (model == 3) dt *= 6.0;
    if (model == 1) dt *= 2.5;
    // Settle initial transient
    for (int i = 0; i < 120; i++) step(dt);

    float normScale = scale;
    float zOff = 0.0f;
    if (model == 0) { normScale *= 0.036f; zOff = -25.0f; }
    else if (model == 1) { normScale *= 0.065f; zOff = -1.0f; }
    else if (model == 2) { normScale *= 0.55f; zOff = -0.6f; }
    else if (model == 3) { normScale *= 0.26f; }
    else if (model == 4) { normScale *= 0.11f; }
    else { normScale *= 0.095f; }

    for (int i = 0; i < count; i++) {
        step(dt);
        float j = (i % 5 == 0) ? audioBoost * std::sin(float(i) * 0.25f) : 0.0f;
        m_pts.push_back(float(x) * normScale + j);
        m_pts.push_back(float(y) * normScale + j);
        m_pts.push_back((float(z) + zOff) * normScale);
    }
    buildRibbonStrip(m_pts, m_verts, false);
}

void StrangeAttractorModule::drawGeometry(Renderer*, GeoState& state, float time) {
    if (!m_shader) return;
    applyIterationLinks();
    rebuildTrail(getInt("System"), std::clamp(getInt("Points"), 200, 4000),
                 getFloat("Chaos Param"), getFloat("Step Size"), getFloat("Scale"), getFloat("Audio Displace"));

    const float aspect = float(state.width) / float(std::max(1, state.height));
    Mat4 spin = Mat4::rotate(time * getFloat("Rotate Speed") * 57.2958f, 0.25f, 1.0f, 0.15f);
    Mat4 mvp = frameViewProjection(state.width, state.height) * state.model * spin;

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    m_shader->bind();
    m_shader->setMat4("uMVP", mvp.m);
    m_shader->setFloat("uHalfWidth", getFloat("Beam Width"));
    m_shader->setFloat("uAspect", aspect);
    m_shader->setFloat("uGlow", getFloat("Glow"));
    m_shader->setFloat("uHue", getFloat("Hue"));
    m_shader->setFloat("uHueSpread", getFloat("Hue Range"));
    m_shader->setFloat("uAlpha", state.color[3]);
    m_shader->setVec4("uColorMul", state.color[0], state.color[1], state.color[2], state.color[3]);
    m_shader->setInt("uUseColorMul", state.colorOverride ? 1 : 0);
    m_shader->setInt("uFadeHead", 0);

    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    if (!m_verts.empty()) {
        glBufferData(GL_ARRAY_BUFFER, m_verts.size() * sizeof(float), m_verts.data(), GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, GLsizei(m_verts.size() / 8));
    }
    glBindVertexArray(0);
    m_shader->unbind();
    glDisable(GL_BLEND);
}

void StrangeAttractorModule::render(Renderer* renderer, float time) {
    if (!m_outputTarget) return;
    m_outputTarget->bind();
    glViewport(0, 0, m_outputTarget->getWidth(), m_outputTarget->getHeight());
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    GeoState state;
    state.width = m_outputTarget->getWidth();
    state.height = m_outputTarget->getHeight();
    drawGeometry(renderer, state, time);
    RenderTarget::unbind();
}

// ===========================================================================
// 4. ParametricMathModule - Polar & Parametric Laser Curves
// ===========================================================================

ParametricMathModule::ParametricMathModule() : Module("ParametricMath", ModuleCategory::Geometry) {
    m_description = "Parametric & polar math curves (Rose, Maurer Rose, Spirograph, Superformula, Harmonograph, Torus Knot)";
    addEnum("Curve", 0, {"Rose r=cos(A*t)", "Maurer Rose", "Hypotrochoid", "Epitrochoid", "Superformula", "Harmonograph", "Torus Knot 3D"});
    addFloat("Param A", 5.0f, 1.0f, 16.0f);
    addFloat("Param B", 3.0f, 0.2f, 16.0f);
    addFloat("Param C", 71.0f, 1.0f, 180.0f);
    addInt("Samples", 720, 64, 2000);
    addFloat("Scale", 0.78f, 0.15f, 1.5f);
    addFloat("Rotation", 0.0f, -6.283f, 6.283f);
    addFloat("Speed", 0.6f, -4.0f, 4.0f);
    addFloat("Beam Width", 0.014f, 0.003f, 0.06f);
    addFloat("Glow", 1.15f, 0.0f, 2.5f);
    addFloat("Hue", 0.85f, 0.0f, 1.0f);
    addFloat("Hue Spread", 0.6f, 0.0f, 2.0f);
    addFloat("Audio Morph", 0.25f, 0.0f, 1.5f);
}

bool ParametricMathModule::initialize(int width, int height) {
    if (!Module::initialize(width, height)) return false;
    return initRibbonGL(m_shader, m_vao, m_vbo);
}

void ParametricMathModule::shutdown() {
    if (m_vao) { glDeleteVertexArrays(1, &m_vao); m_vao = 0; }
    if (m_vbo) { glDeleteBuffers(1, &m_vbo); m_vbo = 0; }
    Module::shutdown();
}

void ParametricMathModule::render(Renderer*, float time) {
    if (!m_outputTarget || !m_shader) return;
    const int w = m_outputTarget->getWidth(), h = m_outputTarget->getHeight();
    const float aspect = float(w) / float(std::max(1, h));

    const int curve = getInt("Curve");
    const float A = getFloat("Param A");
    const float B = getFloat("Param B") + m_audio.bass * getFloat("Audio Morph") * 1.5f;
    const float C = getFloat("Param C");
    const int N = std::clamp(getInt("Samples"), 64, 2000);
    const float sc = getFloat("Scale") * (1.0f + m_audio.volume * getFloat("Audio Morph") * 0.25f);
    const float rot = getFloat("Rotation") + time * getFloat("Speed") * 0.5f;
    const float tPhase = time * getFloat("Speed");

    m_pts.clear();
    m_pts.reserve(size_t(N) * 3);

    for (int i = 0; i < N; i++) {
        float u = float(i) / float(N - 1);
        float x = 0.0f, y = 0.0f, z = 0.0f;
        if (curve == 0) {
            float th = u * kTau * 2.0f;
            float r = std::cos(A * th + tPhase * 0.5f);
            x = r * std::cos(th); y = r * std::sin(th);
        } else if (curve == 1) {
            float deg = float(i) * (360.0f / float(N - 1)) * C;
            float th = deg * kPi / 180.0f;
            float r = std::sin(A * th + tPhase * 0.35f);
            x = r * std::cos(th); y = r * std::sin(th);
        } else if (curve == 2 || curve == 3) {
            float R = A, r = std::max(0.2f, B), d = C * 0.05f;
            float th = u * kTau * 6.0f + tPhase * 0.4f;
            if (curve == 2) {
                x = (R - r) * std::cos(th) + d * std::cos(((R - r) / r) * th);
                y = (R - r) * std::sin(th) - d * std::sin(((R - r) / r) * th);
            } else {
                x = (R + r) * std::cos(th) - d * std::cos(((R + r) / r) * th);
                y = (R + r) * std::sin(th) - d * std::sin(((R + r) / r) * th);
            }
            float norm = 1.0f / std::max(1.0f, std::fabs(R) + std::fabs(r) + std::fabs(d));
            x *= norm; y *= norm;
        } else if (curve == 4) {
            // Superformula
            float th = u * kTau;
            float m = A, n1 = std::max(0.25f, B), n2 = std::max(0.25f, std::fmod(C, 12.0f) + 0.5f), n3 = n2;
            float t1 = std::pow(std::fabs(std::cos(m * th * 0.25f)), n2);
            float t2 = std::pow(std::fabs(std::sin(m * th * 0.25f)), n3);
            float r = std::pow(std::max(1e-4f, t1 + t2), -1.0f / n1);
            r = std::clamp(r, 0.0f, 1.5f) * 0.7f;
            x = r * std::cos(th); y = r * std::sin(th);
        } else if (curve == 5) {
            // Harmonograph
            float th = u * 45.0f;
            float damp = std::exp(-0.025f * th);
            x = damp * (std::sin(A * th + tPhase) + 0.5f * std::sin(B * th));
            y = damp * (std::sin((B + 0.03f) * th + 1.1f) + 0.5f * std::cos(th));
            x *= 0.68f; y *= 0.68f;
        } else {
            // 3D Torus Knot projected
            int p = std::max(1, int(std::round(A)));
            int q = std::max(1, int(std::round(B)));
            float th = u * kTau;
            float rr = std::cos(q * th) + 2.0f;
            x = rr * std::cos(p * th) * 0.34f;
            y = rr * std::sin(p * th) * 0.34f;
            z = -std::sin(q * th) * 0.34f;
        }
        m_pts.insert(m_pts.end(), {x * sc, y * sc, z * sc});
    }

    buildRibbonStrip(m_pts, m_verts, curve == 6 || curve == 0 || curve == 4);

    m_outputTarget->bind();
    glViewport(0, 0, w, h);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    Mat4 mvp = frameViewProjection(w, h) * Mat4::rotate(rot * 57.2958f, 0.2f * (curve == 6 ? 1.0f : 0.0f), 0.3f * (curve == 6 ? 1.0f : 0.0f), 1.0f);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    m_shader->bind();
    m_shader->setMat4("uMVP", mvp.m);
    m_shader->setFloat("uHalfWidth", getFloat("Beam Width"));
    m_shader->setFloat("uAspect", aspect);
    m_shader->setFloat("uGlow", getFloat("Glow"));
    m_shader->setFloat("uHue", getFloat("Hue"));
    m_shader->setFloat("uHueSpread", getFloat("Hue Spread"));
    m_shader->setFloat("uAlpha", 1.0f);
    m_shader->setInt("uUseColorMul", 0);
    m_shader->setInt("uFadeHead", 0);

    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    if (!m_verts.empty()) {
        glBufferData(GL_ARRAY_BUFFER, m_verts.size() * sizeof(float), m_verts.data(), GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, GLsizei(m_verts.size() / 8));
    }
    glBindVertexArray(0);
    m_shader->unbind();
    glDisable(GL_BLEND);
    RenderTarget::unbind();
}

// ===========================================================================
// 5. CymaticsModule - Mathematical Standing Waves & Complex Domain Coloring
// ===========================================================================

static const char* s_cymFrag = R"(#version 330 core
uniform vec2 uRes;
uniform float uTime;
uniform int uMode;
uniform float uN;
uniform float uM;
uniform float uFreq;
uniform float uSpeed;
uniform float uSharp;
uniform int uSources;
uniform float uHue;
uniform int uStyle;
in vec2 vUV;
out vec4 fragColor;

vec3 hsv2rgb(vec3 c) {
    vec3 p = abs(fract(c.xxx + vec3(1.0, 2.0 / 3.0, 1.0 / 3.0)) * 6.0 - 3.0);
    return c.z * mix(vec3(1.0), clamp(p - 1.0, 0.0, 1.0), c.y);
}

vec2 cmul(vec2 a, vec2 b) { return vec2(a.x * b.x - a.y * b.y, a.x * b.y + a.y * b.x); }
vec2 cdiv(vec2 a, vec2 b) { float d = max(1e-5, dot(b, b)); return vec2(a.x * b.x + a.y * b.y, a.y * b.x - a.x * b.y) / d; }

void main() {
    float aspect = uRes.x / max(1.0, uRes.y);
    vec2 p = (vUV * 2.0 - 1.0) * vec2(aspect, 1.0);
    float t = uTime * uSpeed;
    float pi = 3.14159265;
    float field = 0.0;
    vec3 col = vec3(0.0);

    if (uMode == 0) {
        // Chladni nodal plate: a*sin(pi*n*x)*sin(pi*m*y) + b*sin(pi*m*x)*sin(pi*n*y)
        float n = floor(max(1.0, uN));
        float m = floor(max(1.0, uM));
        vec2 q = p * (0.45 * uFreq * 0.25);
        float a = cos(t * 0.7), b = sin(t * 0.7);
        float f = a * sin(pi * n * q.x) * sin(pi * m * q.y) + b * sin(pi * m * q.x) * sin(pi * n * q.y);
        field = f;
        float nodeLine = exp(-abs(f) * uSharp * 8.0);
        col = hsv2rgb(vec3(fract(uHue + abs(f) * 0.25), 0.8, 1.0)) * (nodeLine + 0.12 * abs(f));
    } else if (uMode == 1) {
        // Multi-source wave interference
        int cnt = clamp(uSources, 2, 12);
        float sum = 0.0;
        for (int i = 0; i < 12; i++) {
            if (i >= cnt) break;
            float ang = float(i) * (6.2831853 / float(cnt)) + t * 0.2;
            vec2 s = vec2(cos(ang), sin(ang)) * 0.65;
            float d = length(p - s);
            sum += sin(d * uFreq * 3.5 - t * 3.0);
        }
        sum /= float(cnt);
        field = sum;
        float crest = smoothstep(0.0, 1.0, abs(sum)) * (uStyle == 1 ? 1.4 : 1.0);
        float zero = exp(-abs(sum) * uSharp * 12.0);
        col = (uStyle == 0)
            ? hsv2rgb(vec3(fract(uHue + sum * 0.3), 0.85, clamp(zero + crest * 0.45, 0.0, 1.0)))
            : hsv2rgb(vec3(fract(uHue + sum * 0.25), 0.9, clamp(crest, 0.0, 1.0)));
    } else if (uMode == 2) {
        // Circular standing drumhead modes cos(m*theta) * J-approx(k*r)
        float r = length(p);
        float th = atan(p.y, p.x);
        float m = floor(max(0.0, uM));
        float radial = cos(r * uFreq * 2.5 - uN * 0.3) / (1.0 + r * 1.4);
        float f = radial * cos(m * th + t * 0.8);
        float nodeLine = exp(-abs(f) * uSharp * 10.0) * smoothstep(1.35, 0.85, r);
        col = hsv2rgb(vec3(fract(uHue + f * 0.35), 0.85, 1.0)) * (nodeLine + abs(f) * 0.45 * smoothstep(1.35, 0.85, r));
    } else if (uMode == 3) {
        // Complex plane domain coloring f(z) = (z^n - 1) / (z^m + e^(it))
        vec2 z = p * (0.4 + 0.12 * uFreq);
        vec2 zn = vec2(1.0, 0.0);
        int nPow = clamp(int(round(uN)), 1, 8);
        for (int i = 0; i < 8; i++) if (i < nPow) zn = cmul(zn, z);
        vec2 zm = z;
        int mPow = clamp(int(round(uM)), 1, 6);
        for (int i = 1; i < 6; i++) if (i < mPow) zm = cmul(zm, z);
        vec2 num = zn - vec2(cos(t * 0.5), sin(t * 0.5));
        vec2 den = zm + vec2(0.55 * cos(-t * 0.7), 0.55 * sin(-t * 0.7));
        vec2 w = cdiv(num, den);
        float arg = atan(w.y, w.x) / 6.2831853 + 0.5;
        float mag = length(w);
        float rings = 0.7 + 0.3 * sin(log2(mag + 1e-4) * 6.2831853 * 2.0);
        float contours = smoothstep(0.08, 0.0, abs(fract(mag * 2.0) - 0.5));
        col = hsv2rgb(vec3(fract(arg + uHue), 0.88, clamp(rings * 0.85 + contours * 0.4, 0.0, 1.0)));
    } else {
        // Hyperbolic / Poincare disc harmonic lattice
        float r2 = dot(p, p);
        if (r2 > 0.995) {
            col = vec3(0.0);
        } else {
            vec2 hyp = p / max(0.05, 1.0 - r2);
            float g = abs(sin(hyp.x * uFreq * 1.1 + t) * sin(hyp.y * uFreq * 1.1 - t * 0.7));
            float line = exp(-g * uSharp * 8.0);
            col = hsv2rgb(vec3(fract(uHue + length(hyp) * 0.08), 0.85, 1.0)) * line * smoothstep(1.0, 0.9, r2);
        }
    }

    fragColor = vec4(clamp(col, 0.0, 1.0), 1.0);
}
)";

CymaticsModule::CymaticsModule() : Module("Cymatics", ModuleCategory::Geometry) {
    m_description = "Mathematical standing waves, Chladni plates, wave interference, complex domain f(z) & Poincare lattice";
    addEnum("Mode", 0, {"Chladni Plate", "Multi-Source Ripples", "Drumhead Modes", "Complex Domain f(z)", "Hyperbolic Lattice"});
    addFloat("Mode N", 4.0f, 1.0f, 12.0f);
    addFloat("Mode M", 7.0f, 1.0f, 12.0f);
    addFloat("Frequency", 6.0f, 0.5f, 20.0f);
    addFloat("Phase Speed", 1.0f, -5.0f, 5.0f);
    addFloat("Sharpness", 1.8f, 0.3f, 6.0f);
    addInt("Sources", 5, 2, 12);
    addFloat("Hue", 0.55f, 0.0f, 1.0f);
    addEnum("Color Style", 0, {"Laser Nodes", "Plasma Field"});
    addFloat("Audio Drive", 0.5f, 0.0f, 2.0f);
}

bool CymaticsModule::initialize(int width, int height) {
    if (!Module::initialize(width, height)) return false;
    m_shader = std::make_unique<ShaderProgram>();
    return m_shader->compileFromSource(s_quadVert, s_cymFrag);
}

void CymaticsModule::render(Renderer* renderer, float time) {
    if (!m_outputTarget || !m_shader) return;
    const int w = m_outputTarget->getWidth(), h = m_outputTarget->getHeight();
    m_outputTarget->bind();
    glViewport(0, 0, w, h);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    const float drv = getFloat("Audio Drive");
    m_shader->bind();
    m_shader->setVec2("uRes", float(w), float(h));
    m_shader->setFloat("uTime", time);
    m_shader->setInt("uMode", getInt("Mode"));
    m_shader->setFloat("uN", getFloat("Mode N"));
    m_shader->setFloat("uM", getFloat("Mode M"));
    m_shader->setFloat("uFreq", getFloat("Frequency") + m_audio.bass * drv * 4.0f);
    m_shader->setFloat("uSpeed", getFloat("Phase Speed") * (1.0f + m_audio.high * drv));
    m_shader->setFloat("uSharp", getFloat("Sharpness"));
    m_shader->setInt("uSources", getInt("Sources"));
    m_shader->setFloat("uHue", getFloat("Hue"));
    m_shader->setInt("uStyle", getInt("Color Style"));
    renderer->drawFullscreenQuad();
    m_shader->unbind();
    RenderTarget::unbind();
}

// ===========================================================================
// 6. FourierEpicyclesModule - Rotating Epicycles + Vector Arms + Traced Curve
// ===========================================================================

FourierEpicyclesModule::FourierEpicyclesModule() : Module("FourierEpicycles", ModuleCategory::Geometry) {
    m_description = "Rotating Fourier epicycle circles, vector arms & glowing traced waveform/spiro curve";
    addEnum("Preset", 0, {"Live Audio FFT", "Square Wave", "Sawtooth Wave", "Triangle Wave", "Star Polygon", "Harmonic Spiro"});
    addInt("Harmonics", 8, 1, 24);
    addFloat("Speed", 1.0f, -4.0f, 4.0f);
    addFloat("Scale", 0.55f, 0.15f, 1.2f);
    addFloat("Beam Width", 0.013f, 0.003f, 0.05f);
    addFloat("Glow", 1.1f, 0.0f, 2.5f);
    addFloat("Hue", 0.12f, 0.0f, 1.0f);
    addFloat("Audio Gain", 1.5f, 0.0f, 5.0f);
    addBool("Show Circles", true);
    addBool("Show Arms", true);
}

bool FourierEpicyclesModule::initialize(int width, int height) {
    if (!Module::initialize(width, height)) return false;
    return initRibbonGL(m_shader, m_vao, m_vbo);
}

void FourierEpicyclesModule::shutdown() {
    if (m_vao) { glDeleteVertexArrays(1, &m_vao); m_vao = 0; }
    if (m_vbo) { glDeleteBuffers(1, &m_vbo); m_vbo = 0; }
    Module::shutdown();
}

void FourierEpicyclesModule::render(Renderer*, float time) {
    if (!m_outputTarget || !m_shader) return;
    const int w = m_outputTarget->getWidth(), h = m_outputTarget->getHeight();
    const float aspect = float(w) / float(std::max(1, h));

    const int preset = getInt("Preset");
    const int harmonics = std::clamp(getInt("Harmonics"), 1, 24);
    const float speed = getFloat("Speed");
    const float sc = getFloat("Scale");
    const float beamW = getFloat("Beam Width");
    const float glow = getFloat("Glow");
    const float hue = getFloat("Hue");
    const float gain = getFloat("Audio Gain");
    const bool showCircles = getBool("Show Circles");
    const bool showArms = getBool("Show Arms");

    struct Term { float freq; float amp; float phase; };
    std::vector<Term> terms;
    terms.reserve(size_t(harmonics));

    for (int k = 0; k < harmonics; k++) {
        Term t{};
        if (preset == 0) {
            // Live Audio FFT spectrum bins mapped to harmonic epicycles (plus baseline carrier)
            float binVal = 0.0f;
            if (m_audio.fft && !m_audio.fft->empty()) {
                size_t bi = std::min(m_audio.fft->size() - 1, size_t(1 + k * 4));
                binVal = (*m_audio.fft)[bi] * gain;
            }
            float base = 0.45f / float(k + 1);
            t.freq = float((k % 2 == 0) ? (k + 1) : -(k + 1));
            t.amp = (base * 0.45f + binVal * 0.65f / std::sqrt(float(k + 1))) * sc;
            t.phase = float(k) * 0.4f;
        } else if (preset == 1) {
            int n = 2 * k + 1;
            t.freq = float(n);
            t.amp = sc * (4.0f / (kPi * float(n))) * 0.65f;
        } else if (preset == 2) {
            int n = k + 1;
            t.freq = float(n);
            t.amp = sc * (2.0f / (kPi * float(n))) * ((n % 2 == 0) ? 1.0f : -1.0f) * 0.65f;
        } else if (preset == 3) {
            int n = 2 * k + 1;
            t.freq = float(n);
            t.amp = sc * (8.0f / (kPi * kPi * float(n * n))) * ((k % 2 == 0) ? 1.0f : -1.0f);
        } else if (preset == 4) {
            t.freq = (k % 2 == 0) ? float(k + 1) : -float(k * 2 + 1);
            t.amp = sc * (0.55f / float(k + 1));
        } else {
            t.freq = float(k + 1) * ((k % 3 == 0) ? 1.0f : -1.5f);
            t.amp = sc * 0.48f / std::pow(float(k + 1), 0.75f);
            t.phase = float(k) * 0.8f;
        }
        terms.push_back(t);
    }

    auto evalChain = [&](float tVal, std::vector<float>& joints) -> std::pair<float, float> {
        joints.clear();
        float x = 0.0f, y = 0.0f;
        joints.insert(joints.end(), {x, y, 0.0f});
        for (const auto& tm : terms) {
            float a = tm.freq * tVal + tm.phase;
            x += tm.amp * std::cos(a);
            y += tm.amp * std::sin(a);
            joints.insert(joints.end(), {x, y, 0.0f});
        }
        return {x, y};
    };

    const float curT = time * speed;
    std::vector<float> tracePts, dummyJoints, arms;
    const int trailN = 280;
    tracePts.reserve(size_t(trailN) * 3);
    for (int i = 0; i < trailN; i++) {
        float dt = float(trailN - 1 - i) / float(trailN - 1) * kTau;
        auto pt = evalChain(curT - dt, dummyJoints);
        tracePts.insert(tracePts.end(), {pt.first, pt.second, 0.0f});
    }
    evalChain(curT, arms);

    m_outputTarget->bind();
    glViewport(0, 0, w, h);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    Mat4 proj = Mat4::ortho(-aspect, aspect, -1.0f, 1.0f, -1.0f, 1.0f);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    m_shader->bind();
    m_shader->setMat4("uMVP", proj.m);
    m_shader->setFloat("uAspect", aspect);
    m_shader->setInt("uUseColorMul", 0);
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);

    // 1. Concentric epicycle circles
    if (showCircles) {
        std::vector<float> circlePts;
        const int cSeg = 48;
        circlePts.reserve(size_t(cSeg + 1) * 3);
        m_shader->setFloat("uHalfWidth", beamW * 0.4f);
        m_shader->setFloat("uGlow", glow * 0.45f);
        m_shader->setFloat("uHue", std::fmod(hue + 0.45f, 1.0f));
        m_shader->setFloat("uHueSpread", 0.0f);
        m_shader->setFloat("uAlpha", 0.35f);
        m_shader->setInt("uFadeHead", 0);
        for (size_t k = 0; k < terms.size(); k++) {
            float r = std::fabs(terms[k].amp);
            if (r < 0.005f) continue;
            float cx = arms[k * 3 + 0], cy = arms[k * 3 + 1];
            circlePts.clear();
            for (int s = 0; s <= cSeg; s++) {
                float a = float(s) / float(cSeg) * kTau;
                circlePts.insert(circlePts.end(), {cx + r * std::cos(a), cy + r * std::sin(a), 0.0f});
            }
            buildRibbonStrip(circlePts, m_verts, true);
            glBufferData(GL_ARRAY_BUFFER, m_verts.size() * sizeof(float), m_verts.data(), GL_STREAM_DRAW);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, GLsizei(m_verts.size() / 8));
        }
    }

    // 2. Rotating vector arms
    if (showArms && arms.size() >= 6) {
        buildRibbonStrip(arms, m_verts, false);
        m_shader->setFloat("uHalfWidth", beamW * 0.6f);
        m_shader->setFloat("uGlow", glow * 0.7f);
        m_shader->setFloat("uHue", std::fmod(hue + 0.25f, 1.0f));
        m_shader->setFloat("uHueSpread", 0.1f);
        m_shader->setFloat("uAlpha", 0.65f);
        m_shader->setInt("uFadeHead", 0);
        glBufferData(GL_ARRAY_BUFFER, m_verts.size() * sizeof(float), m_verts.data(), GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, GLsizei(m_verts.size() / 8));
    }

    // 3. Traced epicycle curve
    buildRibbonStrip(tracePts, m_verts, false);
    if (!m_verts.empty()) {
        m_shader->setFloat("uHalfWidth", beamW);
        m_shader->setFloat("uGlow", glow);
        m_shader->setFloat("uHue", hue);
        m_shader->setFloat("uHueSpread", 0.45f);
        m_shader->setFloat("uAlpha", 1.0f);
        m_shader->setInt("uFadeHead", 1);
        glBufferData(GL_ARRAY_BUFFER, m_verts.size() * sizeof(float), m_verts.data(), GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, GLsizei(m_verts.size() / 8));
    }

    glBindVertexArray(0);
    m_shader->unbind();
    glDisable(GL_BLEND);
    RenderTarget::unbind();
}

} // namespace Fractal
