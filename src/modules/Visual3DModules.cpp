// Visual3DModules.cpp - AudioTexture, AudioMeter, AudioRibbon, ParticleSystem, ProximityLines, Primitives3D, Ocean

#include "modules/Visual3DModules.h"
#include "core/GL.h"
#include "core/MathUtil.h"
#include "core/RenderTarget.h"
#include "core/Renderer.h"
#include "core/ShaderProgram.h"

#include <algorithm>
#include <cmath>

namespace Fractal {

static float frand3D(unsigned& s) {
    s = s * 1664525u + 1013904223u;
    return float(s >> 8) / float(1u << 24);
}

static const char* s_fsVert = R"(#version 330 core
layout(location = 0) in vec2 position;
layout(location = 1) in vec2 texCoord;
out vec2 vUV;
void main() {
    vUV = texCoord;
    gl_Position = vec4(position, 0.0, 1.0);
}
)";

// ===========================================================================
// AudioTextureModule (Spectrogram / Polar Spectrum / Oscilloscope / Mirrored)
// ===========================================================================

static const char* s_audioTexFrag = R"(#version 330 core
uniform sampler2D uHistory;
uniform sampler2D uFFT;
uniform sampler2D uWave;
uniform int uMode;
uniform int uScheme;
uniform float uHead;
uniform float uGain;
uniform float uGlow;
in vec2 vUV;
out vec4 fragColor;

vec3 palette(float t, int s) {
    t = clamp(t, 0.0, 1.0);
    if (s == 0) return mix(mix(vec3(0.03,0.03,0.12), vec3(0.85,0.18,0.45), smoothstep(0.0,0.55,t)),
                           vec3(1.0,0.95,0.55), smoothstep(0.5,1.0,t));
    if (s == 1) return mix(mix(vec3(0.02,0.08,0.16), vec3(0.10,0.82,0.92), smoothstep(0.0,0.5,t)),
                           vec3(0.95,0.35,0.95), smoothstep(0.5,1.0,t));
    return 0.5 + 0.5 * cos(6.28318 * (t * 0.8 + vec3(0.0, 0.33, 0.67)));
}

void main() {
    vec2 uv = vUV;
    if (uMode == 0) {
        // Scrolling waterfall spectrogram
        float row = fract(uHead - (1.0 - uv.y));
        float val = texture(uHistory, vec2(pow(uv.x, 1.4), row)).r * uGain;
        vec3 col = palette(val, uScheme);
        float grid = step(0.985, fract(uv.x * 8.0)) * 0.15;
        fragColor = vec4(col + grid, 1.0);
    } else if (uMode == 1) {
        // Polar circular spectrum
        vec2 p = uv * 2.0 - 1.0;
        float r = length(p);
        float a = atan(p.y, p.x) / 6.2831853 + 0.5;
        float spec = texture(uFFT, vec2(abs(a * 2.0 - 1.0) * 0.7, 0.5)).r * uGain;
        float rad = 0.28 + spec * 0.52;
        float ring = smoothstep(0.03, 0.0, abs(r - rad));
        float fill = smoothstep(rad, rad - 0.06, r) * smoothstep(0.24, 0.28, r);
        float glow = uGlow * exp(-abs(r - rad) * 14.0);
        vec3 col = palette(spec + 0.15, uScheme) * (ring + fill * 0.65 + glow);
        float baseRing = smoothstep(0.01, 0.0, abs(r - 0.27)) * 0.35;
        col += vec3(0.25, 0.45, 0.75) * baseRing;
        fragColor = vec4(clamp(col, 0.0, 1.0), clamp(ring + fill + glow + baseRing, 0.15, 1.0));
    } else if (uMode == 2) {
        // Oscilloscope
        float w = (texture(uWave, vec2(uv.x, 0.5)).r - 0.5) * 2.0 * uGain;
        float y = 0.5 + w * 0.4;
        float d = abs(uv.y - y);
        float line = smoothstep(0.015, 0.002, d);
        float glow = uGlow * exp(-d * 30.0) * 0.6;
        float axis = smoothstep(0.004, 0.0, abs(uv.y - 0.5)) * 0.25;
        vec3 col = palette(abs(w) + 0.2, uScheme) * (line + glow) + vec3(0.2, 0.3, 0.5) * axis;
        fragColor = vec4(clamp(col, 0.0, 1.0), 1.0);
    } else {
        // Mirrored spectrum bars
        float bx = floor(uv.x * 32.0) / 32.0;
        float gap = step(0.15, fract(uv.x * 32.0));
        float v = texture(uFFT, vec2(bx * 0.75, 0.5)).r * uGain;
        float d = abs(uv.y - 0.5) * 2.0;
        float bar = step(d, max(0.03, v)) * gap;
        vec3 col = palette(d, uScheme) * bar;
        col += vec3(0.12, 0.16, 0.24) * smoothstep(0.01, 0.0, abs(uv.y - 0.5));
        fragColor = vec4(col, 1.0);
    }
}
)";

AudioTextureModule::AudioTextureModule() : Module("AudioTexture", ModuleCategory::Geometry) {
    m_description = "GPU audio spectrogram waterfall, polar spectrum, and oscilloscope";
    addEnum("Mode", 0, {"Spectrogram", "Polar Spectrum", "Oscilloscope", "Mirrored Bars"});
    addEnum("Palette", 0, {"Fire", "Cyber", "Rainbow"});
    addFloat("Gain", 1.2f, 0.2f, 4.0f);
    addFloat("Glow", 0.5f, 0.0f, 2.0f);
}

bool AudioTextureModule::initialize(int width, int height) {
    if (!Module::initialize(width, height)) return false;
    m_shader = std::make_unique<ShaderProgram>();
    if (!m_shader->compileFromSource(s_fsVert, s_audioTexFrag)) return false;
    m_rowBuf.assign(m_cols, 0.0f);
    glGenTextures(1, &m_historyTex);
    glBindTexture(GL_TEXTURE_2D, m_historyTex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    std::vector<float> zeros(size_t(m_cols) * m_rows, 0.0f);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, m_cols, m_rows, 0, GL_RED, GL_FLOAT, zeros.data());
    glBindTexture(GL_TEXTURE_2D, 0);
    return true;
}

void AudioTextureModule::shutdown() {
    if (m_historyTex) { glDeleteTextures(1, &m_historyTex); m_historyTex = 0; }
    Module::shutdown();
}

void AudioTextureModule::render(Renderer* renderer, float) {
    if (!m_outputTarget || !m_shader) return;
    if (m_audio.fft && !m_audio.fft->empty()) {
        const auto& f = *m_audio.fft;
        for (int i = 0; i < m_cols; i++) {
            size_t idx = (size_t(i) * f.size()) / size_t(m_cols);
            m_rowBuf[i] = f[std::min(idx, f.size() - 1)];
        }
    } else {
        std::fill(m_rowBuf.begin(), m_rowBuf.end(), 0.0f);
    }
    glBindTexture(GL_TEXTURE_2D, m_historyTex);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, m_writeRow, m_cols, 1, GL_RED, GL_FLOAT, m_rowBuf.data());
    glBindTexture(GL_TEXTURE_2D, 0);
    float headNorm = float(m_writeRow + 1) / float(m_rows);
    m_writeRow = (m_writeRow + 1) % m_rows;

    m_outputTarget->bind();
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    m_shader->bind();
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, m_historyTex); m_shader->setInt("uHistory", 0);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, m_audio.fftTexture ? m_audio.fftTexture : renderer->getBlackTexture()); m_shader->setInt("uFFT", 1);
    glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, m_audio.waveTexture ? m_audio.waveTexture : renderer->getBlackTexture()); m_shader->setInt("uWave", 2);
    m_shader->setInt("uMode", getInt("Mode"));
    m_shader->setInt("uScheme", getInt("Palette"));
    m_shader->setFloat("uHead", headNorm);
    m_shader->setFloat("uGain", getFloat("Gain"));
    m_shader->setFloat("uGlow", getFloat("Glow"));
    renderer->drawFullscreenQuad();
    m_shader->unbind();
    glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, 0);
    RenderTarget::unbind();
}

// ===========================================================================
// AudioMeterModule (8-Band LED + Stereo VU + Beat LED)
// ===========================================================================

static const char* s_meterFrag = R"(#version 330 core
uniform float uBands[8];
uniform float uPeaks[8];
uniform float uVol;
uniform float uPeak;
uniform float uOnset;
uniform float uBeat;
uniform int uMode;
uniform float uOpacity;
in vec2 vUV;
out vec4 fragColor;

vec3 meterColor(float y) {
    if (y > 0.82) return vec3(1.0, 0.22, 0.18);
    if (y > 0.60) return vec3(1.0, 0.78, 0.15);
    return vec3(0.18, 0.92, 0.45);
}

void main() {
    vec2 uv = vUV;
    vec3 col = vec3(0.05, 0.06, 0.08);
    float alpha = uOpacity;

    // Subtle frame border
    float border = max(step(0.985, max(uv.x, uv.y)), step(min(uv.x, uv.y), 0.015));
    col = mix(col, vec3(0.28, 0.32, 0.42), border);

    if (uMode == 0 || uMode == 2) {
        float xSpan = (uMode == 2) ? 0.74 : 0.92;
        if (uv.x >= 0.04 && uv.x <= 0.04 + xSpan && uv.y >= 0.08 && uv.y <= 0.90) {
            float u = (uv.x - 0.04) / xSpan;
            float v = (uv.y - 0.08) / 0.82;
            int idx = clamp(int(u * 8.0), 0, 7);
            float cell = fract(u * 8.0);
            float seg = fract(v * 20.0);
            if (cell > 0.12 && cell < 0.88 && seg > 0.18) {
                float lv = uBands[idx];
                float pk = uPeaks[idx];
                bool lit = v <= lv;
                bool isPeak = abs(v - pk) < 0.035;
                col = lit ? meterColor(v) : (isPeak ? vec3(1.0) : vec3(0.10, 0.12, 0.15));
            }
        }
    }
    if (uMode == 1 || uMode == 2) {
        float x0 = (uMode == 2) ? 0.80 : 0.25;
        float xw = (uMode == 2) ? 0.15 : 0.50;
        if (uv.x >= x0 && uv.x <= x0 + xw && uv.y >= 0.08 && uv.y <= 0.78) {
            float u = (uv.x - x0) / xw;
            float v = (uv.y - 0.08) / 0.70;
            int ch = (u < 0.45) ? 0 : (u > 0.55 ? 1 : -1);
            if (ch >= 0 && fract(v * 24.0) > 0.2) {
                float val = (ch == 0) ? uVol : uPeak;
                col = (v <= val) ? meterColor(v) : vec3(0.10, 0.12, 0.15);
            }
        }
        // Beat LED at top-right
        vec2 lp = uv - vec2(x0 + xw * 0.5, 0.86);
        if (length(lp) < 0.045) {
            col = mix(vec3(0.25, 0.12, 0.10), vec3(1.0, 0.45, 0.15), max(uBeat, uOnset));
        }
    }
    fragColor = vec4(col, alpha);
}
)";

AudioMeterModule::AudioMeterModule() : Module("AudioMeter", ModuleCategory::Geometry) {
    m_description = "Broadcast 8-band LED spectrum + peak/RMS VU + beat indicator";
    addEnum("Mode", 2, {"8-Band LED", "VU + Beat", "Combined"});
    addFloat("Peak Hold", 0.6f, 0.0f, 1.0f);
    addFloat("Opacity", 0.95f, 0.1f, 1.0f);
}

bool AudioMeterModule::initialize(int width, int height) {
    if (!Module::initialize(width, height)) return false;
    m_shader = std::make_unique<ShaderProgram>();
    return m_shader->compileFromSource(s_fsVert, s_meterFrag);
}

void AudioMeterModule::shutdown() {
    Module::shutdown();
}

void AudioMeterModule::render(Renderer* renderer, float) {
    if (!m_outputTarget || !m_shader) return;
    float dt = renderer ? renderer->getDeltaTime() : (1.0f / 60.0f);
    float decay = (1.1f - getFloat("Peak Hold")) * 0.9f * dt;
    for (int i = 0; i < 8; i++) {
        m_peaks[i] = std::max(m_audio.bands[i], std::max(0.0f, m_peaks[i] - decay));
    }

    m_outputTarget->bind();
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    m_shader->bind();
    for (int i = 0; i < 8; i++) {
        m_shader->setFloat("uBands[" + std::to_string(i) + "]", m_audio.bands[i]);
        m_shader->setFloat("uPeaks[" + std::to_string(i) + "]", m_peaks[i]);
    }
    m_shader->setFloat("uVol", m_audio.volume);
    m_shader->setFloat("uPeak", m_audio.peak);
    m_shader->setFloat("uOnset", m_audio.onset);
    m_shader->setFloat("uBeat", m_audio.beat ? 1.0f : 0.0f);
    m_shader->setInt("uMode", getInt("Mode"));
    m_shader->setFloat("uOpacity", getFloat("Opacity"));
    renderer->drawFullscreenQuad();
    m_shader->unbind();
    RenderTarget::unbind();
}

// ===========================================================================
// Shared 3D lit / vertex-color shader
// ===========================================================================

static const char* s_3dLitVert = R"(#version 330 core
layout(location = 0) in vec3 pos;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec2 uv;
uniform mat4 mvp;
uniform mat4 model;
out vec3 vNormal;
out vec2 vUV;
out vec3 vPos;
void main() {
    gl_Position = mvp * vec4(pos, 1.0);
    vNormal = mat3(model) * normal;
    vUV = uv;
    vPos = pos;
}
)";

static const char* s_3dLitFrag = R"(#version 330 core
uniform vec4 uColor;
uniform vec4 uColor2;
uniform int uLit;
uniform int uTextured;
uniform int uHeightTint;
uniform sampler2D uTex;
in vec3 vNormal;
in vec2 vUV;
in vec3 vPos;
out vec4 fragColor;
void main() {
    vec4 base = uColor;
    if (uHeightTint == 1) {
        float t = clamp(vPos.y * 1.5 + 0.5, 0.0, 1.0);
        base = mix(uColor, uColor2, t);
    }
    if (uTextured == 1) base *= texture(uTex, vUV);
    if (uLit == 1) {
        vec3 n = normalize(vNormal);
        if (!gl_FrontFacing) n = -n;
        float d1 = max(dot(n, normalize(vec3(0.5, 0.8, 0.6))), 0.0);
        float d2 = max(dot(n, normalize(vec3(-0.7, -0.3, 0.5))), 0.0) * 0.45;
        float rim = pow(1.0 - abs(n.z), 2.5) * 0.35;
        base.rgb *= (0.22 + d1 * 0.85 + d2);
        base.rgb += uColor2.rgb * rim;
    }
    fragColor = vec4(clamp(base.rgb, 0.0, 1.0), base.a);
}
)";

// ===========================================================================
// AudioRibbonModule
// ===========================================================================

AudioRibbonModule::AudioRibbonModule() : Module("AudioRibbon", ModuleCategory::Geometry) {
    m_description = "3D flowing audio-reactive ribbon mesh";
    addFloat("Length", 4.0f, 0.5f, 12.0f);
    addFloat("Width", 2.2f, 0.3f, 6.0f);
    addFloat("Audio Scale", 0.65f, 0.0f, 3.0f);
    addFloat("Twist", 0.4f, -3.0f, 3.0f);
    addBool("Wireframe", false);
    addColor("Crest Color", 0.25f, 0.85f, 1.0f, 1.0f);
}

bool AudioRibbonModule::initialize(int width, int height) {
    if (!Module::initialize(width, height)) return false;
    m_shader = std::make_unique<ShaderProgram>();
    if (!m_shader->compileFromSource(s_3dLitVert, s_3dLitFrag)) return false;
    m_history.assign(kSlices, std::vector<float>(kCols, 0.0f));
    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 32, (void*)0);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 32, (void*)12);
    glEnableVertexAttribArray(2); glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 32, (void*)24);
    glBindVertexArray(0);
    return true;
}

void AudioRibbonModule::shutdown() {
    if (m_vao) { glDeleteVertexArrays(1, &m_vao); m_vao = 0; }
    if (m_vbo) { glDeleteBuffers(1, &m_vbo); m_vbo = 0; }
    Module::shutdown();
}

void AudioRibbonModule::drawGeometry(Renderer* renderer, GeoState& state, float time) {
    if (!m_shader) return;
    applyIterationLinks();
    if (!renderer || renderer->getFrameIndex() != m_lastFrame) {
        if (renderer) m_lastFrame = renderer->getFrameIndex();
        for (int s = kSlices - 1; s > 0; s--) m_history[s] = m_history[s - 1];
        for (int c = 0; c < kCols; c++) {
            float u = float(c) / float(kCols - 1);
            float wv = 0.0f;
            if (m_audio.wave && !m_audio.wave->empty()) {
                size_t idx = (size_t(c) * m_audio.wave->size()) / size_t(kCols);
                wv = (*m_audio.wave)[std::min(idx, m_audio.wave->size() - 1)];
            }
            float sp = 0.0f;
            if (m_audio.fft && !m_audio.fft->empty()) {
                size_t idx = (size_t(c) * m_audio.fft->size()) / size_t(kCols * 2);
                sp = (*m_audio.fft)[std::min(idx, m_audio.fft->size() - 1)];
            }
            // Add subtle idle wave so ribbon is visibly sculpted even with no mic input
            float idle = 0.14f * std::sin(u * 6.28318f * 2.0f + time * 2.2f);
            m_history[0][c] = (wv * 0.6f + sp * 0.8f) * getFloat("Audio Scale") + idle;
        }
    }

    const float len = getFloat("Length");
    const float wid = getFloat("Width");
    const float twist = getFloat("Twist");
    m_verts.clear();
    m_verts.reserve(size_t(kSlices - 1) * (kCols - 1) * 6 * 8);

    auto pt = [&](int s, int c, float out[3]) {
        float u = float(c) / float(kCols - 1) - 0.5f;
        float v = float(s) / float(kSlices - 1);
        float x = u * wid;
        float y = m_history[s][c] - 0.15f + 0.15f * std::cos(v * 3.14159f);
        float z = 0.4f - v * len;
        float ang = v * twist;
        float ca = std::cos(ang), sa = std::sin(ang);
        out[0] = x * ca - y * sa;
        out[1] = x * sa + y * ca;
        out[2] = z;
    };

    auto pushTri = [&](const float a[3], const float b[3], const float c[3], float ua, float va, float ub, float vb, float uc, float vc) {
        float e1[3] = {b[0]-a[0], b[1]-a[1], b[2]-a[2]}, e2[3] = {c[0]-a[0], c[1]-a[1], c[2]-a[2]};
        float n[3] = {e1[1]*e2[2]-e1[2]*e2[1], e1[2]*e2[0]-e1[0]*e2[2], e1[0]*e2[1]-e1[1]*e2[0]};
        float l = std::sqrt(n[0]*n[0]+n[1]*n[1]+n[2]*n[2]);
        if (l > 1e-6f) { n[0]/=l; n[1]/=l; n[2]/=l; } else { n[1] = 1.0f; }
        m_verts.insert(m_verts.end(), {a[0],a[1],a[2], n[0],n[1],n[2], ua,va});
        m_verts.insert(m_verts.end(), {b[0],b[1],b[2], n[0],n[1],n[2], ub,vb});
        m_verts.insert(m_verts.end(), {c[0],c[1],c[2], n[0],n[1],n[2], uc,vc});
    };

    for (int s = 0; s < kSlices - 1; s++) {
        for (int c = 0; c < kCols - 1; c++) {
            float p00[3], p10[3], p01[3], p11[3];
            pt(s, c, p00); pt(s, c + 1, p10); pt(s + 1, c, p01); pt(s + 1, c + 1, p11);
            float u0 = float(c)/(kCols-1), u1 = float(c+1)/(kCols-1);
            float v0 = float(s)/(kSlices-1), v1 = float(s+1)/(kSlices-1);
            pushTri(p00, p10, p11, u0, v0, u1, v0, u1, v1);
            pushTri(p00, p11, p01, u0, v0, u1, v1, u0, v1);
        }
    }

    Mat4 mvp = frameViewProjection(state.width, state.height) * state.model;
    if (getBool("Wireframe")) glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    glEnable(GL_BLEND);
    if (state.additive) glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    else glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

    m_shader->bind();
    m_shader->setMat4("mvp", mvp.m);
    m_shader->setMat4("model", state.model.m);
    m_shader->setVec4("uColor", state.color[0] * 0.45f, state.color[1] * 0.45f, state.color[2] * 0.7f, state.color[3]);
    if (auto* cc = getParameter("Crest Color")) {
        m_shader->setVec4("uColor2", cc->colorValue[0], cc->colorValue[1], cc->colorValue[2], cc->colorValue[3]);
    }
    m_shader->setInt("uLit", 1);
    m_shader->setInt("uTextured", 0);
    m_shader->setInt("uHeightTint", 1);

    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER, m_verts.size() * sizeof(float), m_verts.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, GLsizei(m_verts.size() / 8));
    glBindVertexArray(0);
    m_shader->unbind();
    glDisable(GL_BLEND);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
}

void AudioRibbonModule::render(Renderer* renderer, float time) {
    if (!m_outputTarget) return;
    m_outputTarget->bind();
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    renderer->attachSharedDepth(m_outputTarget->getWidth(), m_outputTarget->getHeight());
    glEnable(GL_DEPTH_TEST);
    GeoState state;
    state.width = m_outputTarget->getWidth();
    state.height = m_outputTarget->getHeight();
    drawGeometry(renderer, state, time);
    glDisable(GL_DEPTH_TEST);
    renderer->detachDepth();
    RenderTarget::unbind();
}

// ===========================================================================
// ParticleSystemModule
// ===========================================================================

static const char* s_ptVert = R"(#version 330 core
layout(location = 0) in vec3 pos;
layout(location = 1) in float alpha;
uniform mat4 mvp;
uniform float uSize;
uniform float uHeight;
out float vAlpha;
void main() {
    vec4 p = mvp * vec4(pos, 1.0);
    gl_Position = p;
    gl_PointSize = clamp(uSize * uHeight / 360.0 / max(0.08, p.w) * 2.5, 1.5, 64.0);
    vAlpha = alpha;
}
)";

static const char* s_ptFrag = R"(#version 330 core
uniform vec4 uColor;
uniform int uCircles;
in float vAlpha;
out vec4 fragColor;
void main() {
    float a = 1.0;
    if (uCircles == 1) {
        float d = length(gl_PointCoord - 0.5);
        a = smoothstep(0.5, 0.15, d);
    }
    fragColor = vec4(uColor.rgb, uColor.a * a * vAlpha);
}
)";

ParticleSystemModule::ParticleSystemModule() : Module("ParticleSystem", ModuleCategory::Geometry) {
    m_description = "3D GPU particle emitter with sphere/ring/point/box modes and beat bursts";
    addEnum("Emitter", 0, {"Sphere", "Ring", "Point", "Box"});
    addFloat("Rate", 180.0f, 0.0f, 1500.0f);
    addFloat("Speed", 0.7f, 0.0f, 4.0f);
    addFloat("Spread", 0.65f, 0.05f, 3.0f);
    addFloat("Gravity", 0.0f, -2.0f, 2.0f);
    addFloat("Turbulence", 0.35f, 0.0f, 3.0f);
    addFloat("Size", 5.0f, 1.0f, 30.0f);
    addFloat("Life", 2.2f, 0.2f, 8.0f);
    addFloat("Beat Burst", 80.0f, 0.0f, 500.0f);
    addBool("Soft Circles", true);
}

bool ParticleSystemModule::initialize(int width, int height) {
    if (!Module::initialize(width, height)) return false;
    m_shader = std::make_unique<ShaderProgram>();
    if (!m_shader->compileFromSource(s_ptVert, s_ptFrag)) return false;
    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 16, (void*)0);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 1, GL_FLOAT, GL_FALSE, 16, (void*)12);
    glBindVertexArray(0);
    // Pre-warm particles so frame 1 is immediately populated
    for (int i = 0; i < 150; i++) {
        spawnOne(getInt("Emitter"), getFloat("Speed"), getFloat("Spread"), getFloat("Life"));
        m_particles.back().life = frand3D(m_seed) * getFloat("Life");
    }
    return true;
}

void ParticleSystemModule::shutdown() {
    if (m_vao) { glDeleteVertexArrays(1, &m_vao); m_vao = 0; }
    if (m_vbo) { glDeleteBuffers(1, &m_vbo); m_vbo = 0; }
    Module::shutdown();
}

void ParticleSystemModule::spawnOne(int emitter, float speed, float spread, float life) {
    Particle p{};
    float th = frand3D(m_seed) * 6.2831853f;
    float ph = std::acos(2.0f * frand3D(m_seed) - 1.0f);
    float dx = std::sin(ph) * std::cos(th);
    float dy = std::sin(ph) * std::sin(th);
    float dz = std::cos(ph);
    if (emitter == 0) {
        p.x = dx * spread * 0.4f; p.y = dy * spread * 0.4f; p.z = dz * spread * 0.4f;
    } else if (emitter == 1) {
        p.x = std::cos(th) * spread * 0.7f; p.y = std::sin(th) * spread * 0.7f; p.z = (frand3D(m_seed) - 0.5f) * 0.1f;
    } else if (emitter == 2) {
        p.x = p.y = p.z = 0.0f;
    } else {
        p.x = (frand3D(m_seed) - 0.5f) * spread;
        p.y = (frand3D(m_seed) - 0.5f) * spread;
        p.z = (frand3D(m_seed) - 0.5f) * spread;
    }
    float sp = speed * (0.4f + 0.8f * frand3D(m_seed));
    p.vx = dx * sp; p.vy = dy * sp; p.vz = dz * sp;
    p.life = std::max(0.15f, life * (0.6f + 0.6f * frand3D(m_seed)));
    p.maxLife = p.life;
    m_particles.push_back(p);
}

void ParticleSystemModule::simulate(float dt, float time) {
    const float grav = getFloat("Gravity");
    const float turb = getFloat("Turbulence");
    for (auto& p : m_particles) {
        p.vy -= grav * dt;
        if (turb > 0.001f) {
            p.vx += std::sin(p.y * 3.1f + time * 2.0f) * turb * dt;
            p.vy += std::cos(p.z * 3.1f + time * 1.7f) * turb * dt;
            p.vz += std::sin(p.x * 3.1f - time * 2.3f) * turb * dt;
        }
        p.x += p.vx * dt; p.y += p.vy * dt; p.z += p.vz * dt;
        p.life -= dt;
    }
    m_particles.erase(std::remove_if(m_particles.begin(), m_particles.end(),
                                     [](const Particle& p) { return p.life <= 0.0f; }),
                      m_particles.end());

    m_carry += getFloat("Rate") * dt;
    if (m_audio.beat) m_carry += getFloat("Beat Burst");
    int spawn = int(m_carry);
    m_carry -= float(spawn);
    if (m_particles.size() + size_t(spawn) > 8000) spawn = std::max(0, 8000 - int(m_particles.size()));
    int em = getInt("Emitter");
    float sp = getFloat("Speed"), spr = getFloat("Spread"), lf = getFloat("Life");
    for (int i = 0; i < spawn; i++) spawnOne(em, sp, spr, lf);
}

void ParticleSystemModule::drawGeometry(Renderer* renderer, GeoState& state, float time) {
    if (!m_shader) return;
    applyIterationLinks();
    if (!renderer || renderer->getFrameIndex() != m_lastFrame) {
        if (renderer) m_lastFrame = renderer->getFrameIndex();
        simulate(renderer ? renderer->getDeltaTime() : (1.0f / 60.0f), time);
    }
    if (m_particles.empty()) return;
    m_verts.resize(m_particles.size() * 4);
    for (size_t i = 0; i < m_particles.size(); i++) {
        const auto& p = m_particles[i];
        m_verts[i * 4 + 0] = p.x;
        m_verts[i * 4 + 1] = p.y;
        m_verts[i * 4 + 2] = p.z;
        m_verts[i * 4 + 3] = std::clamp(p.life / p.maxLife, 0.0f, 1.0f);
    }

    Mat4 mvp = frameViewProjection(state.width, state.height) * state.model;
    glEnable(GL_PROGRAM_POINT_SIZE);
    glEnable(GL_BLEND);
    if (state.additive) glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    else glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    m_shader->bind();
    m_shader->setMat4("mvp", mvp.m);
    m_shader->setFloat("uSize", getFloat("Size"));
    m_shader->setFloat("uHeight", float(state.height));
    m_shader->setInt("uCircles", getBool("Soft Circles") ? 1 : 0);
    m_shader->setVec4("uColor", state.color[0], state.color[1], state.color[2], state.color[3]);
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER, m_verts.size() * sizeof(float), m_verts.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_POINTS, 0, GLsizei(m_particles.size()));
    glBindVertexArray(0);
    m_shader->unbind();
    glDisable(GL_BLEND);
    glDisable(GL_PROGRAM_POINT_SIZE);
}

void ParticleSystemModule::render(Renderer* renderer, float time) {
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

// ===========================================================================
// ProximityLinesModule (3D Plexus)
// ===========================================================================

static const char* s_plexVert = R"(#version 330 core
layout(location = 0) in vec3 pos;
layout(location = 1) in float alpha;
uniform mat4 mvp;
out float vAlpha;
void main() {
    gl_Position = mvp * vec4(pos, 1.0);
    gl_PointSize = 5.0;
    vAlpha = alpha;
}
)";

static const char* s_plexFrag = R"(#version 330 core
uniform vec4 uColor;
in float vAlpha;
out vec4 fragColor;
void main() {
    fragColor = vec4(uColor.rgb, uColor.a * vAlpha);
}
)";

ProximityLinesModule::ProximityLinesModule() : Module("ProximityLines", ModuleCategory::Geometry) {
    m_description = "3D animated plexus / constellation lines connecting nearby points";
    addInt("Points", 55, 8, 150);
    addFloat("Connect Dist", 0.72f, 0.1f, 2.5f);
    addFloat("Speed", 0.55f, 0.0f, 3.0f);
    addFloat("Spread", 1.35f, 0.2f, 3.0f);
    addFloat("Line Width", 1.5f, 1.0f, 5.0f);
    addBool("Show Dots", true);
}

bool ProximityLinesModule::initialize(int width, int height) {
    if (!Module::initialize(width, height)) return false;
    m_shader = std::make_unique<ShaderProgram>();
    if (!m_shader->compileFromSource(s_plexVert, s_plexFrag)) return false;
    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 16, (void*)0);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 1, GL_FLOAT, GL_FALSE, 16, (void*)12);
    glBindVertexArray(0);
    ensureNodes(getInt("Points"), getFloat("Spread"));
    return true;
}

void ProximityLinesModule::shutdown() {
    if (m_vao) { glDeleteVertexArrays(1, &m_vao); m_vao = 0; }
    if (m_vbo) { glDeleteBuffers(1, &m_vbo); m_vbo = 0; }
    Module::shutdown();
}

void ProximityLinesModule::ensureNodes(int count, float spread) {
    if (static_cast<int>(m_nodes.size()) == count && std::fabs(spread - m_lastSpread) < 0.01f) return;
    m_lastSpread = spread;
    unsigned seed = 9001u;
    m_nodes.resize(size_t(count));
    for (auto& n : m_nodes) {
        n.x = (frand3D(seed) * 2.0f - 1.0f) * spread;
        n.y = (frand3D(seed) * 2.0f - 1.0f) * spread * 0.75f;
        n.z = (frand3D(seed) * 2.0f - 1.0f) * spread * 0.6f;
        n.vx = (frand3D(seed) * 2.0f - 1.0f) * 0.5f;
        n.vy = (frand3D(seed) * 2.0f - 1.0f) * 0.5f;
        n.vz = (frand3D(seed) * 2.0f - 1.0f) * 0.5f;
    }
}

void ProximityLinesModule::drawGeometry(Renderer* renderer, GeoState& state, float) {
    if (!m_shader) return;
    applyIterationLinks();
    const int count = std::clamp(getInt("Points"), 8, 150);
    const float spread = getFloat("Spread");
    ensureNodes(count, spread);

    if (!renderer || renderer->getFrameIndex() != m_lastFrame) {
        if (renderer) m_lastFrame = renderer->getFrameIndex();
        float dt = renderer ? renderer->getDeltaTime() : (1.0f / 60.0f);
        float sp = getFloat("Speed") * (1.0f + m_audio.volume * 1.5f);
        for (auto& n : m_nodes) {
            n.x += n.vx * sp * dt; n.y += n.vy * sp * dt; n.z += n.vz * sp * dt;
            if (n.x > spread || n.x < -spread) n.vx = -n.vx;
            if (n.y > spread * 0.75f || n.y < -spread * 0.75f) n.vy = -n.vy;
            if (n.z > spread * 0.6f || n.z < -spread * 0.6f) n.vz = -n.vz;
        }
    }

    const float dist = getFloat("Connect Dist");
    const float dist2 = dist * dist;
    m_lineVerts.clear();
    m_dotVerts.clear();
    for (size_t i = 0; i < m_nodes.size(); i++) {
        m_dotVerts.insert(m_dotVerts.end(), {m_nodes[i].x, m_nodes[i].y, m_nodes[i].z, 1.0f});
        for (size_t j = i + 1; j < m_nodes.size(); j++) {
            float dx = m_nodes[i].x - m_nodes[j].x;
            float dy = m_nodes[i].y - m_nodes[j].y;
            float dz = m_nodes[i].z - m_nodes[j].z;
            float d2 = dx * dx + dy * dy + dz * dz;
            if (d2 < dist2) {
                float a = 1.0f - std::sqrt(d2) / dist;
                m_lineVerts.insert(m_lineVerts.end(), {m_nodes[i].x, m_nodes[i].y, m_nodes[i].z, a});
                m_lineVerts.insert(m_lineVerts.end(), {m_nodes[j].x, m_nodes[j].y, m_nodes[j].z, a});
            }
        }
    }

    Mat4 mvp = frameViewProjection(state.width, state.height) * state.model;
    glEnable(GL_BLEND);
    glEnable(GL_PROGRAM_POINT_SIZE);
    if (state.additive) glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    else glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glLineWidth(std::clamp(getFloat("Line Width"), 1.0f, 5.0f));

    m_shader->bind();
    m_shader->setMat4("mvp", mvp.m);
    m_shader->setVec4("uColor", state.color[0], state.color[1], state.color[2], state.color[3]);
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    if (!m_lineVerts.empty()) {
        glBufferData(GL_ARRAY_BUFFER, m_lineVerts.size() * sizeof(float), m_lineVerts.data(), GL_STREAM_DRAW);
        glDrawArrays(GL_LINES, 0, GLsizei(m_lineVerts.size() / 4));
    }
    if (getBool("Show Dots") && !m_dotVerts.empty()) {
        glBufferData(GL_ARRAY_BUFFER, m_dotVerts.size() * sizeof(float), m_dotVerts.data(), GL_STREAM_DRAW);
        glDrawArrays(GL_POINTS, 0, GLsizei(m_dotVerts.size() / 4));
    }
    glBindVertexArray(0);
    m_shader->unbind();
    glLineWidth(1.0f);
    glDisable(GL_PROGRAM_POINT_SIZE);
    glDisable(GL_BLEND);
}

void ProximityLinesModule::render(Renderer* renderer, float time) {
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

// ===========================================================================
// Primitives3DModule
// ===========================================================================

Primitives3DModule::Primitives3DModule() : Module("Primitives3D", ModuleCategory::Geometry) {
    m_description = "Procedural 3D meshes (Sphere, Torus, Knot, Cylinder, Cone, Plane) with audio displace";
    setInputCount(1);
    m_inputNames = {"Texture"};
    addEnum("Shape", 1, {"Sphere", "Torus", "Torus Knot", "Cylinder", "Cone", "Plane"});
    addInt("Detail", 28, 8, 64);
    addFloat("Audio Displace", 0.12f, 0.0f, 1.0f);
    addFloat("Displace Freq", 4.0f, 1.0f, 16.0f);
    addFloat("Spin Speed", 0.35f, -3.0f, 3.0f);
    addBool("Wireframe", false);
    addBool("Lit", true);
    addColor("Rim Color", 0.25f, 0.75f, 1.0f, 1.0f);
}

bool Primitives3DModule::initialize(int width, int height) {
    if (!Module::initialize(width, height)) return false;
    m_shader = std::make_unique<ShaderProgram>();
    if (!m_shader->compileFromSource(s_3dLitVert, s_3dLitFrag)) return false;
    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 32, (void*)0);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 32, (void*)12);
    glEnableVertexAttribArray(2); glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 32, (void*)24);
    glBindVertexArray(0);
    rebuildMesh(getInt("Shape"), getInt("Detail"), 0.0f, 4.0f, 0.0f);
    return true;
}

void Primitives3DModule::shutdown() {
    if (m_vao) { glDeleteVertexArrays(1, &m_vao); m_vao = 0; }
    if (m_vbo) { glDeleteBuffers(1, &m_vbo); m_vbo = 0; }
    Module::shutdown();
}

void Primitives3DModule::rebuildMesh(int shape, int detail, float displace, float freq, float time) {
    const int U = std::clamp(detail, 8, 64);
    const int V = std::clamp(detail, 8, 64);
    m_verts.clear();
    m_verts.reserve(size_t(U) * V * 6 * 8);

    auto evalPt = [&](float u, float v, float p[3], float n[3]) {
        const float PI = 3.14159265f;
        if (shape == 0) { // Sphere
            float th = u * 2.0f * PI, ph = v * PI;
            n[0] = std::sin(ph) * std::cos(th);
            n[1] = std::cos(ph);
            n[2] = std::sin(ph) * std::sin(th);
            float r = 0.68f;
            p[0] = n[0] * r; p[1] = n[1] * r; p[2] = n[2] * r;
        } else if (shape == 1) { // Torus
            float th = u * 2.0f * PI, ph = v * 2.0f * PI;
            float R = 0.52f, r = 0.22f;
            float ct = std::cos(th), st = std::sin(th), cp = std::cos(ph), sp = std::sin(ph);
            p[0] = (R + r * cp) * ct;
            p[1] = r * sp;
            p[2] = (R + r * cp) * st;
            n[0] = cp * ct; n[1] = sp; n[2] = cp * st;
        } else if (shape == 2) { // Torus Knot (2,3)
            float t = u * 2.0f * PI;
            float ph = v * 2.0f * PI;
            auto knot = [](float a, float o[3]) {
                float r = 0.45f + 0.18f * std::cos(3.0f * a);
                o[0] = r * std::cos(2.0f * a);
                o[1] = 0.22f * std::sin(3.0f * a);
                o[2] = r * std::sin(2.0f * a);
            };
            float c0[3], c1[3];
            knot(t, c0); knot(t + 0.01f, c1);
            float T[3] = {c1[0]-c0[0], c1[1]-c0[1], c1[2]-c0[2]};
            float tl = std::sqrt(T[0]*T[0]+T[1]*T[1]+T[2]*T[2]);
            if (tl > 1e-6f) { T[0]/=tl; T[1]/=tl; T[2]/=tl; }
            float up[3] = {0, 1, 0};
            float B[3] = {T[1]*up[2]-T[2]*up[1], T[2]*up[0]-T[0]*up[2], T[0]*up[1]-T[1]*up[0]};
            float bl = std::sqrt(B[0]*B[0]+B[1]*B[1]+B[2]*B[2]);
            if (bl > 1e-6f) { B[0]/=bl; B[1]/=bl; B[2]/=bl; } else { B[0]=1; B[1]=0; B[2]=0; }
            float N[3] = {B[1]*T[2]-B[2]*T[1], B[2]*T[0]-B[0]*T[2], B[0]*T[1]-B[1]*T[0]};
            float cp = std::cos(ph), sp = std::sin(ph), r = 0.11f;
            for (int k = 0; k < 3; k++) {
                n[k] = N[k] * cp + B[k] * sp;
                p[k] = c0[k] + n[k] * r;
            }
        } else if (shape == 3) { // Cylinder
            float th = u * 2.0f * PI, y = (v - 0.5f) * 1.1f;
            n[0] = std::cos(th); n[1] = 0.0f; n[2] = std::sin(th);
            p[0] = n[0] * 0.45f; p[1] = y; p[2] = n[2] * 0.45f;
        } else if (shape == 4) { // Cone
            float th = u * 2.0f * PI, r = (1.0f - v) * 0.55f, y = (v - 0.5f) * 1.15f;
            n[0] = std::cos(th) * 0.85f; n[1] = 0.52f; n[2] = std::sin(th) * 0.85f;
            p[0] = std::cos(th) * r; p[1] = y; p[2] = std::sin(th) * r;
        } else { // Plane
            p[0] = (u - 0.5f) * 1.5f; p[1] = (v - 0.5f) * 1.5f; p[2] = 0.0f;
            n[0] = 0.0f; n[1] = 0.0f; n[2] = 1.0f;
        }
        if (displace > 0.0001f) {
            float d = std::sin(p[0] * freq + time * 2.0f) * std::cos(p[1] * freq - time * 1.7f) * displace;
            p[0] += n[0] * d; p[1] += n[1] * d; p[2] += n[2] * d;
        }
    };

    auto push = [&](const float p[3], const float n[3], float u, float v) {
        m_verts.insert(m_verts.end(), {p[0], p[1], p[2], n[0], n[1], n[2], u, v});
    };

    for (int j = 0; j < V; j++) {
        float v0 = float(j) / V, v1 = float(j + 1) / V;
        for (int i = 0; i < U; i++) {
            float u0 = float(i) / U, u1 = float(i + 1) / U;
            float p00[3], n00[3], p10[3], n10[3], p01[3], n01[3], p11[3], n11[3];
            evalPt(u0, v0, p00, n00); evalPt(u1, v0, p10, n10);
            evalPt(u0, v1, p01, n01); evalPt(u1, v1, p11, n11);
            push(p00, n00, u0, v0); push(p10, n10, u1, v0); push(p11, n11, u1, v1);
            push(p00, n00, u0, v0); push(p11, n11, u1, v1); push(p01, n01, u0, v1);
        }
    }
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER, m_verts.size() * sizeof(float), m_verts.data(), GL_DYNAMIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    m_vertCount = int(m_verts.size() / 8);
    m_lastShape = shape;
    m_lastDetail = detail;
}

void Primitives3DModule::drawGeometry(Renderer*, GeoState& state, float time) {
    if (!m_shader) return;
    applyIterationLinks();
    const int shape = getInt("Shape");
    const int detail = getInt("Detail");
    const float disp = getFloat("Audio Displace") * (0.25f + m_audio.volume * 1.5f + m_audio.bass * 1.2f);
    const float freq = getFloat("Displace Freq");
    if (shape != m_lastShape || detail != m_lastDetail || disp > 0.001f) {
        rebuildMesh(shape, detail, disp, freq, time);
    }

    float spin = time * getFloat("Spin Speed") * 45.0f;
    Mat4 model = state.model * Mat4::rotate(spin, 0.35f, 1.0f, 0.2f);
    Mat4 mvp = frameViewProjection(state.width, state.height) * model;

    if (getBool("Wireframe")) glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    glEnable(GL_BLEND);
    if (state.additive) glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    else glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

    m_shader->bind();
    m_shader->setMat4("mvp", mvp.m);
    m_shader->setMat4("model", model.m);
    m_shader->setVec4("uColor", state.color[0], state.color[1], state.color[2], state.color[3]);
    if (auto* rc = getParameter("Rim Color")) {
        m_shader->setVec4("uColor2", rc->colorValue[0], rc->colorValue[1], rc->colorValue[2], rc->colorValue[3]);
    }
    m_shader->setInt("uLit", getBool("Lit") ? 1 : 0);
    m_shader->setInt("uHeightTint", 0);
    uint32_t tex = getInputTexture(0);
    m_shader->setInt("uTextured", tex ? 1 : 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);
    m_shader->setInt("uTex", 0);

    glBindVertexArray(m_vao);
    glDrawArrays(GL_TRIANGLES, 0, m_vertCount);
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    m_shader->unbind();
    glDisable(GL_BLEND);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
}

void Primitives3DModule::render(Renderer* renderer, float time) {
    if (!m_outputTarget) return;
    m_outputTarget->bind();
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    renderer->attachSharedDepth(m_outputTarget->getWidth(), m_outputTarget->getHeight());
    glEnable(GL_DEPTH_TEST);
    GeoState state;
    state.width = m_outputTarget->getWidth();
    state.height = m_outputTarget->getHeight();
    drawGeometry(renderer, state, time);
    glDisable(GL_DEPTH_TEST);
    renderer->detachDepth();
    RenderTarget::unbind();
}

// ===========================================================================
// OceanModule (Gerstner Wave Grid)
// ===========================================================================

OceanModule::OceanModule() : Module("Ocean", ModuleCategory::Geometry) {
    m_description = "Procedural Gerstner-wave 3D ocean surface";
    addInt("Grid Size", 36, 12, 64);
    addFloat("Wave Height", 0.18f, 0.01f, 0.8f);
    addFloat("Choppiness", 0.5f, 0.0f, 1.5f);
    addFloat("Speed", 1.2f, 0.0f, 5.0f);
    addFloat("Audio Boost", 1.0f, 0.0f, 4.0f);
    addBool("Wireframe", true);
    addColor("Deep Color", 0.04f, 0.16f, 0.35f, 1.0f);
    addColor("Crest Color", 0.25f, 0.90f, 1.0f, 1.0f);
}

bool OceanModule::initialize(int width, int height) {
    if (!Module::initialize(width, height)) return false;
    m_shader = std::make_unique<ShaderProgram>();
    if (!m_shader->compileFromSource(s_3dLitVert, s_3dLitFrag)) return false;
    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 32, (void*)0);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 32, (void*)12);
    glEnableVertexAttribArray(2); glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 32, (void*)24);
    glBindVertexArray(0);
    return true;
}

void OceanModule::shutdown() {
    if (m_vao) { glDeleteVertexArrays(1, &m_vao); m_vao = 0; }
    if (m_vbo) { glDeleteBuffers(1, &m_vbo); m_vbo = 0; }
    Module::shutdown();
}

void OceanModule::rebuildGrid(int gridSize, float waveH, float chop, float time) {
    const int N = std::clamp(gridSize, 12, 64);
    m_verts.clear();
    m_verts.reserve(size_t(N) * N * 6 * 8);

    auto eval = [&](float u, float v, float p[3]) {
        float x0 = (u - 0.5f) * 3.2f;
        float z0 = (v - 0.5f) * 3.2f;
        float ph1 = x0 * 3.2f + z0 * 1.4f + time * 1.8f;
        float ph2 = x0 * -2.1f + z0 * 3.7f - time * 1.3f;
        float ph3 = x0 * 4.5f + z0 * -2.4f + time * 2.4f;
        p[0] = x0 + chop * 0.08f * (std::cos(ph1) + std::cos(ph2));
        p[1] = waveH * (0.5f * std::sin(ph1) + 0.3f * std::sin(ph2) + 0.2f * std::sin(ph3));
        p[2] = z0 + chop * 0.08f * (std::sin(ph1) + std::sin(ph3));
    };

    auto pushTri = [&](const float a[3], const float b[3], const float c[3], float ua, float va, float ub, float vb, float uc, float vc) {
        float e1[3] = {b[0]-a[0], b[1]-a[1], b[2]-a[2]}, e2[3] = {c[0]-a[0], c[1]-a[1], c[2]-a[2]};
        float n[3] = {e1[1]*e2[2]-e1[2]*e2[1], e1[2]*e2[0]-e1[0]*e2[2], e1[0]*e2[1]-e1[1]*e2[0]};
        float l = std::sqrt(n[0]*n[0]+n[1]*n[1]+n[2]*n[2]);
        if (l > 1e-6f) { n[0]/=l; n[1]/=l; n[2]/=l; } else { n[1]=1.0f; }
        m_verts.insert(m_verts.end(), {a[0],a[1],a[2], n[0],n[1],n[2], ua,va});
        m_verts.insert(m_verts.end(), {b[0],b[1],b[2], n[0],n[1],n[2], ub,vb});
        m_verts.insert(m_verts.end(), {c[0],c[1],c[2], n[0],n[1],n[2], uc,vc});
    };

    for (int j = 0; j < N; j++) {
        float v0 = float(j) / N, v1 = float(j + 1) / N;
        for (int i = 0; i < N; i++) {
            float u0 = float(i) / N, u1 = float(i + 1) / N;
            float p00[3], p10[3], p01[3], p11[3];
            eval(u0, v0, p00); eval(u1, v0, p10); eval(u0, v1, p01); eval(u1, v1, p11);
            pushTri(p00, p10, p11, u0, v0, u1, v0, u1, v1);
            pushTri(p00, p11, p01, u0, v0, u1, v1, u0, v1);
        }
    }
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER, m_verts.size() * sizeof(float), m_verts.data(), GL_STREAM_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    m_vertCount = int(m_verts.size() / 8);
}

void OceanModule::drawGeometry(Renderer*, GeoState& state, float time) {
    if (!m_shader) return;
    applyIterationLinks();
    float h = getFloat("Wave Height") * (1.0f + m_audio.bass * getFloat("Audio Boost") * 1.5f);
    rebuildGrid(getInt("Grid Size"), h, getFloat("Choppiness"), time * getFloat("Speed"));

    Mat4 model = state.model * Mat4::translate(0.0f, -0.25f, -0.4f) * Mat4::rotate(22.0f, 1.0f, 0.0f, 0.0f);
    Mat4 mvp = frameViewProjection(state.width, state.height) * model;

    if (getBool("Wireframe")) glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    glEnable(GL_BLEND);
    if (state.additive) glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    else glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

    m_shader->bind();
    m_shader->setMat4("mvp", mvp.m);
    m_shader->setMat4("model", model.m);
    if (auto* dc = getParameter("Deep Color"))
        m_shader->setVec4("uColor", dc->colorValue[0], dc->colorValue[1], dc->colorValue[2], dc->colorValue[3]);
    if (auto* cc = getParameter("Crest Color"))
        m_shader->setVec4("uColor2", cc->colorValue[0], cc->colorValue[1], cc->colorValue[2], cc->colorValue[3]);
    m_shader->setInt("uLit", 1);
    m_shader->setInt("uTextured", 0);
    m_shader->setInt("uHeightTint", 1);

    glBindVertexArray(m_vao);
    glDrawArrays(GL_TRIANGLES, 0, m_vertCount);
    glBindVertexArray(0);
    m_shader->unbind();
    glDisable(GL_BLEND);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
}

void OceanModule::render(Renderer* renderer, float time) {
    if (!m_outputTarget) return;
    m_outputTarget->bind();
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    renderer->attachSharedDepth(m_outputTarget->getWidth(), m_outputTarget->getHeight());
    glEnable(GL_DEPTH_TEST);
    GeoState state;
    state.width = m_outputTarget->getWidth();
    state.height = m_outputTarget->getHeight();
    drawGeometry(renderer, state, time);
    glDisable(GL_DEPTH_TEST);
    renderer->detachDepth();
    RenderTarget::unbind();
}

} // namespace Fractal
