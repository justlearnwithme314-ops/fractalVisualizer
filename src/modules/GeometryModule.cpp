// GeometryModule.cpp - Polygon, SineWave, Waveform, Lissajous, Spectrum

#include "modules/GeometryModule.h"
#include "core/GL.h"
#include "core/ShaderProgram.h"
#include "core/RenderTarget.h"
#include "core/Renderer.h"

#include <algorithm>
#include <cmath>
#include <iostream>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace Fractal {

static const char* s_geoVert = R"(#version 330 core
layout(location = 0) in vec2 position;
uniform mat4 mvp;
void main() {
    gl_Position = mvp * vec4(position, 0.0, 1.0);
}
)";

static const char* s_geoFrag = R"(#version 330 core
uniform vec4 color;
out vec4 fragColor;
void main() {
    fragColor = color;
}
)";

const char* GeometryModule::typeToString(GeometryType type) {
    switch (type) {
        case GeometryType::Polygon:   return "Polygon";
        case GeometryType::Spectrum:  return "Spectrum";
        case GeometryType::Waveform:  return "Waveform";
        case GeometryType::SineWave:  return "SineWave";
        case GeometryType::Lissajous: return "Lissajous";
    }
    return "Geometry";
}

static const std::vector<std::string> kSources = {"Source 0", "Source 1"};

GeometryModule::GeometryModule(GeometryType type, const std::string& name)
    : Module(name, ModuleCategory::Geometry)
    , m_geometryType(type)
{
    m_typeName = typeToString(type);
    switch (type) {
        case GeometryType::Polygon:
            m_description = "Filled regular polygon";
            addInt("Sides", 4, 3, 64);
            addBool("Fit", true);
            break;
        case GeometryType::SineWave:
            m_description = "Sine wave line or filled area";
            addFloat("Frequency", 2.0f, 0.0f, 50.0f);
            addFloat("Phase", 0.0f, 0.0f, 1.0f);
            addBool("Solid", false);
            addFloat("Line Width", 3.0f, 1.0f, 50.0f);
            addBool("Fit Width", true);
            break;
        case GeometryType::Waveform:
            m_description = "Audio waveform";
            addEnum("Source", 0, kSources);
            addBool("Solid", true);
            addFloat("Line Width", 1.0f, 1.0f, 50.0f);
            addBool("Circle", false);
            addBool("Overwrite", true);
            addBool("Fit Width", true);
            break;
        case GeometryType::Lissajous:
            m_description = "Plots one audio source against another";
            addEnum("Source 0", 0, kSources);
            addEnum("Source 1", 1, kSources);
            addFloat("Line Width", 1.0f, 1.0f, 50.0f);
            break;
        case GeometryType::Spectrum:
            m_description = "Audio spectrum";
            addEnum("Source", 0, kSources);
            addBool("Bars", true);
            addFloat("Threshold", -60.0f, -120.0f, 0.0f);
            addBool("Log X Scale", true);
            addBool("Log Y Scale", true);
            addBool("Rounded", false);
            addFloat("Smoothness", 0.0f, 0.0f, 0.99f);
            addBool("Start At 0", false);
            addBool("Fit Width", true);
            break;
    }
}

GeometryModule::~GeometryModule() = default;   // GL objects are released in shutdown()

bool GeometryModule::initialize(int width, int height) {
    if (!Module::initialize(width, height)) return false;
    m_shader = std::make_unique<ShaderProgram>();
    if (!m_shader->compileFromSource(s_geoVert, s_geoFrag)) {
        std::cerr << "[Geometry] Failed to compile shader" << std::endl;
        m_shader.reset();
        return false;
    }
    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glBindVertexArray(0);
    return true;
}

void GeometryModule::shutdown() {
    if (m_vao) { glDeleteVertexArrays(1, &m_vao); m_vao = 0; }
    if (m_vbo) { glDeleteBuffers(1, &m_vbo); m_vbo = 0; }
    Module::shutdown();
}

const std::vector<float>* GeometryModule::waveOf(int source) const {
    source = std::clamp(source, 0, AudioFrame::kSources - 1);
    return m_audio.sourceWave[source] ? m_audio.sourceWave[source] : m_audio.wave;
}

// --- helpers --------------------------------------------------------------------

void GeometryModule::tri(float x0, float y0, float x1, float y1, float x2, float y2) {
    m_tris.insert(m_tris.end(), {x0, y0, x1, y1, x2, y2});
}

void GeometryModule::polyline(const std::vector<float>& xy, float widthPx, bool closed) {
    const size_t n = xy.size() / 2;
    if (n < 2) return;
    const float half = std::max(0.5f, widthPx) / float(std::max(1, m_targetHeight));   // 1 px = 2/H world
    const size_t segs = closed ? n : n - 1;
    for (size_t i = 0; i < segs; i++) {
        size_t j = (i + 1) % n;
        float x0 = xy[i * 2], y0 = xy[i * 2 + 1], x1 = xy[j * 2], y1 = xy[j * 2 + 1];
        float dx = x1 - x0, dy = y1 - y0;
        float len = std::sqrt(dx * dx + dy * dy);
        if (len < 1e-7f) continue;
        float nx = -dy / len * half, ny = dx / len * half;
        // extend slightly along the segment so joints don't show gaps
        float ex = dx / len * half, ey = dy / len * half;
        x0 -= ex; y0 -= ey; x1 += ex; y1 += ey;
        tri(x0 + nx, y0 + ny, x0 - nx, y0 - ny, x1 + nx, y1 + ny);
        tri(x1 + nx, y1 + ny, x0 - nx, y0 - ny, x1 - nx, y1 - ny);
    }
}

void GeometryModule::fillUnder(const std::vector<float>& xy, float baseY) {
    const size_t n = xy.size() / 2;
    for (size_t i = 0; i + 1 < n; i++) {
        float x0 = xy[i * 2], y0 = xy[i * 2 + 1], x1 = xy[i * 2 + 2], y1 = xy[i * 2 + 3];
        tri(x0, baseY, x1, baseY, x1, y1);
        tri(x0, baseY, x1, y1, x0, y0);
    }
}

// --- shapes -----------------------------------------------------------------------

void GeometryModule::buildPolygon(float aspect) {
    const int sides = std::clamp(getInt("Sides"), 3, 64);
    const bool fit = getBool("Fit");
    // Point up; "Fit" scales the shape so its bounding box fills the frame height
    float minY = 1e9f, maxY = -1e9f;
    std::vector<float> pts;
    for (int i = 0; i < sides; i++) {
        float a = float(M_PI) * 0.5f + 2.0f * float(M_PI) * i / sides + (sides % 2 == 0 ? float(M_PI) / sides : 0.0f);
        pts.push_back(std::cos(a));
        pts.push_back(std::sin(a));
        minY = std::min(minY, pts.back());
        maxY = std::max(maxY, pts.back());
    }
    float scale = 1.0f, offset = 0.0f;
    if (fit) {
        scale = 2.0f / (maxY - minY);
        offset = -(maxY + minY) * 0.5f * scale;
    }
    (void)aspect;
    for (int i = 0; i < sides; i++) {
        int j = (i + 1) % sides;
        tri(0.0f, offset, pts[i * 2] * scale, pts[i * 2 + 1] * scale + offset, pts[j * 2] * scale, pts[j * 2 + 1] * scale + offset);
    }
}

void GeometryModule::buildSineWave(float aspect) {
    const float halfW = getBool("Fit Width") ? aspect : 1.0f;
    const float freq = getFloat("Frequency");
    const float phase = getFloat("Phase");
    const int n = 512;
    std::vector<float> xy;
    xy.reserve(n * 2);
    for (int i = 0; i < n; i++) {
        float t = float(i) / (n - 1);
        xy.push_back(-halfW + 2.0f * halfW * t);
        xy.push_back(std::sin(2.0f * float(M_PI) * (freq * t + phase)));
    }
    if (getBool("Solid")) fillUnder(xy, -1.0f);
    else polyline(xy, getFloat("Line Width"), false);
}

void GeometryModule::buildWaveform(float aspect) {
    const std::vector<float>* wave = waveOf(getInt("Source"));
    const int n = (wave && !wave->empty()) ? int(wave->size()) : 2;
    auto sample = [&](int i) { return (wave && !wave->empty()) ? (*wave)[size_t(i)] : 0.0f; };
    std::vector<float> xy;
    if (getBool("Circle")) {
        for (int i = 0; i < n; i++) {
            float a = 2.0f * float(M_PI) * i / n;
            float r = 0.5f + 0.4f * sample(i);
            xy.push_back(r * std::cos(a));
            xy.push_back(r * std::sin(a));
        }
        if (getBool("Solid")) {
            for (int i = 0; i < n; i++) {
                int j = (i + 1) % n;
                tri(0, 0, xy[i * 2], xy[i * 2 + 1], xy[j * 2], xy[j * 2 + 1]);
            }
        } else {
            polyline(xy, getFloat("Line Width"), true);
        }
        return;
    }
    const float halfW = getBool("Fit Width") ? aspect : 1.0f;
    for (int i = 0; i < n; i++) {
        xy.push_back(-halfW + 2.0f * halfW * i / float(n - 1));
        xy.push_back(sample(i));
    }
    if (getBool("Solid")) fillUnder(xy, 0.0f);
    else polyline(xy, getFloat("Line Width"), false);
}

void GeometryModule::buildLissajous() {
    const std::vector<float>* a = waveOf(getInt("Source 0"));
    const std::vector<float>* b = waveOf(getInt("Source 1"));
    if (!a || !b || a->empty() || b->empty()) return;
    const size_t n = std::min(a->size(), b->size());
    std::vector<float> xy;
    xy.reserve(n * 2);
    for (size_t i = 0; i < n; i++) {
        xy.push_back((*a)[i]);
        xy.push_back((*b)[i]);
    }
    polyline(xy, getFloat("Line Width"), false);
}

void GeometryModule::buildSpectrum(float aspect, float dt) {
    const int src = std::clamp(getInt("Source"), 0, AudioFrame::kSources - 1);
    const std::vector<float>* dB = m_audio.sourceFFTdB[src];
    if (!dB || dB->empty()) return;
    const size_t bins = dB->size();
    const float threshold = std::min(-1.0f, getFloat("Threshold"));
    const bool logX = getBool("Log X Scale"), logY = getBool("Log Y Scale");
    const bool bars = getBool("Bars");
    const bool startAt0 = getBool("Start At 0");
    const float halfW = getBool("Fit Width") ? aspect : 1.0f;
    const float smooth = std::clamp(getFloat("Smoothness"), 0.0f, 0.99f);
    if (auto* r = getParameter("Rounded")) r->disabled = !bars;
    (void)dt;

    // Map display columns onto FFT bins (log or linear frequency axis)
    const int columns = bars ? 64 : 256;
    const float binHz = m_audio.sampleRate / float(bins * 2);
    const float fLo = startAt0 ? 0.0f : 20.0f, fHi = std::min(20000.0f, m_audio.sampleRate * 0.5f);
    if (int(m_spectrumSmoothed.size()) != columns) m_spectrumSmoothed.assign(columns, 0.0f);

    std::vector<float> values(columns);
    for (int c = 0; c < columns; c++) {
        float t0 = float(c) / columns, t1 = float(c + 1) / columns;
        auto freqAt = [&](float t) {
            if (!logX) return fLo + (fHi - fLo) * t;
            float lo = std::max(fLo, 20.0f);
            return (startAt0 && t == 0.0f) ? 0.0f : lo * std::pow(fHi / lo, t);
        };
        size_t b0 = size_t(std::clamp(freqAt(t0) / binHz, 0.0f, float(bins - 1)));
        size_t b1 = std::max(b0 + 1, size_t(std::clamp(freqAt(t1) / binHz, 0.0f, float(bins))));
        float peak = -200.0f;
        for (size_t b = b0; b < b1 && b < bins; b++) peak = std::max(peak, (*dB)[b]);
        float v;
        if (logY) v = std::clamp((peak - threshold) / -threshold, 0.0f, 1.0f);
        else {
            float lin = std::pow(10.0f, peak / 20.0f), linT = std::pow(10.0f, threshold / 20.0f);
            v = std::clamp((lin - linT) / (1.0f - linT) * 8.0f, 0.0f, 1.0f);
        }
        m_spectrumSmoothed[c] = m_spectrumSmoothed[c] * smooth + v * (1.0f - smooth);
        values[c] = m_spectrumSmoothed[c];
    }

    if (bars) {
        const float colW = 2.0f * halfW / columns;
        const bool rounded = getBool("Rounded");
        for (int c = 0; c < columns; c++) {
            float x0 = -halfW + c * colW + colW * 0.1f, x1 = x0 + colW * 0.8f;
            float top = -1.0f + 2.0f * values[c];
            float r = (x1 - x0) * 0.5f;
            float body = rounded ? std::max(-1.0f, top - r) : top;
            tri(x0, -1.0f, x1, -1.0f, x1, body);
            tri(x0, -1.0f, x1, body, x0, body);
            if (rounded && top > -1.0f + 1e-4f) {
                float cx = (x0 + x1) * 0.5f;
                const int seg = 8;
                for (int k = 0; k < seg; k++) {
                    float a0 = float(M_PI) * k / seg, a1 = float(M_PI) * (k + 1) / seg;
                    tri(cx, body, cx + r * std::cos(a0), body + r * std::sin(a0), cx + r * std::cos(a1), body + r * std::sin(a1));
                }
            }
        }
    } else {
        std::vector<float> xy;
        for (int c = 0; c < columns; c++) {
            xy.push_back(-halfW + 2.0f * halfW * (c + 0.5f) / columns);
            xy.push_back(-1.0f + 2.0f * values[c]);
        }
        polyline(xy, 2.0f, false);
    }
}

// --- drawing ----------------------------------------------------------------------

void GeometryModule::drawGeometry(Renderer* renderer, GeoState& state, float) {
    if (!m_shader || !m_vao) return;
    applyIterationLinks();
    m_targetHeight = state.height;
    const float aspect = float(state.width) / float(std::max(1, state.height));

    m_tris.clear();
    switch (m_geometryType) {
        case GeometryType::Polygon:   buildPolygon(aspect); break;
        case GeometryType::Spectrum:  buildSpectrum(aspect, renderer ? renderer->getDeltaTime() : 0.0f); break;
        case GeometryType::Waveform:  buildWaveform(aspect); break;
        case GeometryType::SineWave:  buildSineWave(aspect); break;
        case GeometryType::Lissajous: buildLissajous(); break;
    }
    if (auto* lw = getParameter("Line Width")) lw->disabled = getBool("Solid");
    if (m_tris.empty()) return;

    Mat4 mvp = frameViewProjection(state.width, state.height) * state.model;
    glEnable(GL_BLEND);
    if (state.additive) glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    else glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

    m_shader->bind();
    m_shader->setMat4("mvp", mvp.m);
    m_shader->setVec4("color", state.color[0], state.color[1], state.color[2], state.color[3]);
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER, m_tris.size() * sizeof(float), m_tris.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, GLsizei(m_tris.size() / 2));
    glBindVertexArray(0);
    m_shader->unbind();
    glDisable(GL_BLEND);
}

void GeometryModule::render(Renderer* renderer, float time) {
    if (!m_outputTarget) return;
    m_outputTarget->bind();
    const bool overwrite = m_geometryType != GeometryType::Waveform || getBool("Overwrite");
    if (overwrite) {
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT);
    }
    GeoState state;
    state.width = m_outputTarget->getWidth();
    state.height = m_outputTarget->getHeight();
    drawGeometry(renderer, state, time);
    RenderTarget::unbind();
}

} // namespace Fractal
