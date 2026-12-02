// Geometry3DModules.cpp - Starfield and Model

#include "modules/Geometry3DModules.h"
#include "core/GL.h"
#include "core/MathUtil.h"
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

static float frand(unsigned& s) {
    s = s * 1664525u + 1013904223u;
    return float(s >> 8) / float(1u << 24);
}

// ===========================================================================
// Starfield
// ===========================================================================

static const char* s_starVert = R"(#version 330 core
layout(location = 0) in vec3 pos;
layout(location = 1) in float bright;
uniform mat4 mvp;
uniform float size;
uniform float height;
out float vBright;
void main() {
    vec4 p = mvp * vec4(pos, 1.0);
    gl_Position = p;
    gl_PointSize = clamp(size * height / 360.0 / max(0.05, p.w) * 2.4, 1.0, 64.0);
    vBright = bright;
}
)";

static const char* s_starFrag = R"(#version 330 core
uniform vec4 color;
uniform int circles;
in float vBright;
out vec4 fragColor;
void main() {
    float a = 1.0;
    if (circles == 1) {
        vec2 d = gl_PointCoord - 0.5;
        a = smoothstep(0.5, 0.35, length(d));
    }
    fragColor = vec4(color.rgb, color.a * a * vBright);
}
)";

StarfieldModule::StarfieldModule() : Module("Starfield", ModuleCategory::Geometry) {
    m_description = "Stars flying towards the camera";
    addFloat("Speed", 1.0f, -20.0f, 20.0f);
    addFloat("Size", 3.0f, 0.5f, 30.0f);
    addBool("Circles", true);
    addFloat("Stars/sec", 10.0f, 0.0f, 200.0f);
    addFloat("Distance", 10.0f, 1.0f, 100.0f);
    addFloat("Spread", 10.0f, 0.1f, 100.0f);
}

bool StarfieldModule::initialize(int width, int height) {
    if (!Module::initialize(width, height)) return false;
    m_shader = std::make_unique<ShaderProgram>();
    if (!m_shader->compileFromSource(s_starVert, s_starFrag)) return false;
    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 16, (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 1, GL_FLOAT, GL_FALSE, 16, (void*)12);
    glBindVertexArray(0);
    return true;
}

void StarfieldModule::shutdown() {
    if (m_vao) { glDeleteVertexArrays(1, &m_vao); m_vao = 0; }
    if (m_vbo) { glDeleteBuffers(1, &m_vbo); m_vbo = 0; }
    Module::shutdown();
}

void StarfieldModule::simulate(float dt) {
    // Stars spawn at the far plane (-Distance) and fly to the camera
    const float distance = std::max(1.0f, getFloat("Distance"));
    const float spread = getFloat("Spread");
    const float speed = getFloat("Speed");
    const float cam = frameCameraDistance();
    for (auto& s : m_stars) s.z += speed * dt * 4.0f;
    m_stars.erase(std::remove_if(m_stars.begin(), m_stars.end(), [&](const Star& s) {
        return s.z > cam - 0.05f || s.z < -distance - 1.0f;
    }), m_stars.end());

    m_spawnCarry += getFloat("Stars/sec") * 20.0f * dt;
    int spawn = int(m_spawnCarry);
    m_spawnCarry -= float(spawn);
    if (m_stars.size() + size_t(spawn) > 30000) spawn = std::max(0, 30000 - int(m_stars.size()));
    for (int i = 0; i < spawn; i++) {
        Star s;
        s.x = (frand(m_seed) * 2.0f - 1.0f) * spread * 0.5f;
        s.y = (frand(m_seed) * 2.0f - 1.0f) * spread * 0.5f;
        s.z = speed >= 0.0f ? -distance : cam - 0.1f;
        m_stars.push_back(s);
    }
}

void StarfieldModule::drawGeometry(Renderer* renderer, GeoState& state, float) {
    if (!m_shader) return;
    applyIterationLinks();
    // Simulate once per frame even if drawn several times (Iterator, Transforms)
    if (renderer && renderer->getFrameIndex() != m_lastFrame) {
        m_lastFrame = renderer->getFrameIndex();
        simulate(renderer->getDeltaTime());
    }
    const float distance = std::max(1.0f, getFloat("Distance"));
    m_verts.resize(m_stars.size() * 4);
    for (size_t i = 0; i < m_stars.size(); i++) {
        const Star& s = m_stars[i];
        float fade = std::clamp((distance + s.z) / (distance * 0.25f), 0.0f, 1.0f);
        m_verts[i * 4 + 0] = s.x;
        m_verts[i * 4 + 1] = s.y;
        m_verts[i * 4 + 2] = s.z;
        m_verts[i * 4 + 3] = fade;
    }
    if (m_stars.empty()) return;

    Mat4 mvp = frameViewProjection(state.width, state.height) * state.model;
    glEnable(GL_PROGRAM_POINT_SIZE);
    glEnable(GL_BLEND);
    if (state.additive) glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    else glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    m_shader->bind();
    m_shader->setMat4("mvp", mvp.m);
    m_shader->setFloat("size", getFloat("Size"));
    m_shader->setFloat("height", float(state.height));
    m_shader->setInt("circles", getBool("Circles") ? 1 : 0);
    m_shader->setVec4("color", state.color[0], state.color[1], state.color[2], state.color[3]);
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER, m_verts.size() * sizeof(float), m_verts.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_POINTS, 0, GLsizei(m_stars.size()));
    glBindVertexArray(0);
    m_shader->unbind();
    glDisable(GL_BLEND);
    glDisable(GL_PROGRAM_POINT_SIZE);
}

void StarfieldModule::render(Renderer* renderer, float time) {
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
// Model
// ===========================================================================

static const char* s_modelVert = R"(#version 330 core
layout(location = 0) in vec3 pos;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec2 uv;
uniform mat4 mvp;
uniform mat4 model;
out vec3 vNormal;
out vec2 vUV;
void main() {
    gl_Position = mvp * vec4(pos, 1.0);
    vNormal = mat3(model) * normal;
    vUV = uv;
}
)";

static const char* s_modelFrag = R"(#version 330 core
uniform vec4 color;
uniform int lightMode;      // 0 = unlit, 1 = global light, 2 = three lights, 3 = both
uniform vec3 lightDir;
uniform float intensity;
uniform int textured;
uniform sampler2D tex;
in vec3 vNormal;
in vec2 vUV;
out vec4 fragColor;
void main() {
    vec4 base = color;
    if (textured == 1) base *= texture(tex, vUV);
    if (lightMode != 0) {
        vec3 n = normalize(vNormal);
        if (!gl_FrontFacing) n = -n;
        float l = 0.15;
        if (lightMode == 1 || lightMode == 3) l += max(dot(n, lightDir), 0.0);
        if (lightMode >= 2) {
            l += 0.6 * max(dot(n, normalize(vec3(-0.6, 0.5, 0.8))), 0.0);   // key
            l += 0.3 * max(dot(n, normalize(vec3(0.8, 0.2, 0.6))), 0.0);    // fill
            l += 0.4 * max(dot(n, normalize(vec3(0.0, 0.3, -1.0))), 0.0);   // back
        }
        base.rgb *= l * intensity;
    }
    fragColor = base;
}
)";

ModelModule::ModelModule() : Module("Model", ModuleCategory::Geometry) {
    m_description = "3D model (.obj). Input 1 textures the model.";
    setInputCount(1);
    m_inputNames = {"Texture"};
    addFile("File", "Wavefront OBJ|*.obj|All files|*.*");
    addEvent("Reload");
    addBool("Center", true);
    addBool("Scale", true);
    addBool("Colorize", false);
    addBool("Wireframe", false);
    addBool("3-Light", false);
    addBool("Global Light", true);
    addFloat("L. Azimuth", 0.0f, -180.0f, 180.0f);
    addFloat("L. Elevation", 0.0f, -90.0f, 90.0f);
    addFloat("Intensity", 1.0f, 0.0f, 4.0f);
}

bool ModelModule::initialize(int width, int height) {
    if (!Module::initialize(width, height)) return false;
    m_shader = std::make_unique<ShaderProgram>();
    if (!m_shader->compileFromSource(s_modelVert, s_modelFrag)) return false;
    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 32, (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 32, (void*)12);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 32, (void*)24);
    glBindVertexArray(0);
    buildDefaultCube();
    return true;
}

void ModelModule::shutdown() {
    if (m_vao) { glDeleteVertexArrays(1, &m_vao); m_vao = 0; }
    if (m_vbo) { glDeleteBuffers(1, &m_vbo); m_vbo = 0; }
    Module::shutdown();
}

void ModelModule::upload(const std::vector<float>& raw) {
    // Apply Center / Scale (unit size) options
    std::vector<float> v = raw;
    float mn[3] = {1e30f, 1e30f, 1e30f}, mx[3] = {-1e30f, -1e30f, -1e30f};
    for (size_t i = 0; i + 7 < v.size(); i += 8)
        for (int k = 0; k < 3; k++) { mn[k] = std::min(mn[k], v[i + k]); mx[k] = std::max(mx[k], v[i + k]); }
    if (getBool("Center"))
        for (size_t i = 0; i + 7 < v.size(); i += 8)
            for (int k = 0; k < 3; k++) v[i + k] -= 0.5f * (mn[k] + mx[k]);
    if (getBool("Scale")) {
        float r = 0.0f;
        for (size_t i = 0; i + 7 < v.size(); i += 8)
            r = std::max(r, std::sqrt(v[i] * v[i] + v[i + 1] * v[i + 1] + v[i + 2] * v[i + 2]));
        if (r > 0.0f) for (size_t i = 0; i + 7 < v.size(); i += 8) for (int k = 0; k < 3; k++) v[i + k] /= r;
    }
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    m_vertexCount = int(v.size() / 8);
    m_loadedCenter = getBool("Center");
    m_loadedScale = getBool("Scale");
}

void ModelModule::buildDefaultCube() {
    // Shown until a file is chosen. Per face: normal, u axis, v axis (u x v = n)
    static const float faces[6][9] = {
        {0, 0, 1,   1, 0, 0,   0, 1, 0},
        {0, 0, -1, -1, 0, 0,   0, 1, 0},
        {1, 0, 0,   0, 0, -1,  0, 1, 0},
        {-1, 0, 0,  0, 0, 1,   0, 1, 0},
        {0, 1, 0,   1, 0, 0,   0, 0, -1},
        {0, -1, 0,  1, 0, 0,   0, 0, 1},
    };
    static const float corners[6][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, -1}, {1, 1}, {-1, 1}};
    m_raw.clear();
    for (const auto& f : faces) {
        for (const auto& c : corners) {
            float p[3];
            for (int k = 0; k < 3; k++) p[k] = 0.5f * (f[k] + c[0] * f[3 + k] + c[1] * f[6 + k]);
            m_raw.insert(m_raw.end(), {p[0], p[1], p[2], f[0], f[1], f[2], c[0] * 0.5f + 0.5f, c[1] * 0.5f + 0.5f});
        }
    }
    upload(m_raw);
}

bool ModelModule::loadOBJ(const std::string& path) {
    std::ifstream f(fs::u8path(Platform::resolvePath(path)));
    if (!f) return false;
    std::vector<float> P, N, T, out;
    std::string line;
    auto idx = [](int i, size_t n) { return i > 0 ? i - 1 : int(n) + i; };
    while (std::getline(f, line)) {
        std::istringstream ss(line);
        std::string tag;
        ss >> tag;
        if (tag == "v") { float x, y, z; ss >> x >> y >> z; P.insert(P.end(), {x, y, z}); }
        else if (tag == "vn") { float x, y, z; ss >> x >> y >> z; N.insert(N.end(), {x, y, z}); }
        else if (tag == "vt") { float u = 0, v = 0; ss >> u >> v; T.insert(T.end(), {u, v}); }
        else if (tag == "f") {
            struct Ref { int p, t, n; };
            std::vector<Ref> face;
            std::string tok;
            while (ss >> tok) {
                int parts[3] = {0, 0, 0};
                int k = 0;
                std::string num;
                for (size_t i = 0; i <= tok.size(); i++) {
                    if (i == tok.size() || tok[i] == '/') {
                        if (!num.empty() && k < 3) parts[k] = std::stoi(num);
                        num.clear();
                        k++;
                    } else num += tok[i];
                }
                face.push_back({parts[0] ? idx(parts[0], P.size() / 3) : -1,
                                parts[1] ? idx(parts[1], T.size() / 2) : -1,
                                parts[2] ? idx(parts[2], N.size() / 3) : -1});
            }
            for (size_t i = 1; i + 1 < face.size(); i++) {
                Ref tri[3] = {face[0], face[i], face[i + 1]};
                bool ok = true;
                for (const Ref& r : tri) if (r.p < 0 || size_t(r.p) * 3 + 2 >= P.size()) ok = false;
                if (!ok) continue;
                const float* a = &P[tri[0].p * 3]; const float* b = &P[tri[1].p * 3]; const float* c = &P[tri[2].p * 3];
                float e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, e2[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
                float fn[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
                float l = std::sqrt(fn[0] * fn[0] + fn[1] * fn[1] + fn[2] * fn[2]);
                if (l > 0) { fn[0] /= l; fn[1] /= l; fn[2] /= l; }
                for (const Ref& r : tri) {
                    out.insert(out.end(), {P[r.p * 3], P[r.p * 3 + 1], P[r.p * 3 + 2]});
                    if (r.n >= 0 && size_t(r.n) * 3 + 2 < N.size()) out.insert(out.end(), {N[r.n * 3], N[r.n * 3 + 1], N[r.n * 3 + 2]});
                    else out.insert(out.end(), {fn[0], fn[1], fn[2]});
                    if (r.t >= 0 && size_t(r.t) * 2 + 1 < T.size()) out.insert(out.end(), {T[r.t * 2], T[r.t * 2 + 1]});
                    else out.insert(out.end(), {0.0f, 0.0f});
                }
            }
        }
    }
    if (out.empty()) return false;
    m_raw = std::move(out);
    upload(m_raw);
    std::cout << "[Model] Loaded " << path << ": " << m_vertexCount / 3 << " triangles" << std::endl;
    return true;
}

void ModelModule::reloadIfNeeded() {
    const std::string& path = getString("File");
    if (path != m_loadedPath || getBool("Reload")) {
        m_loadedPath = path;
        if (path.empty() || !loadOBJ(path)) buildDefaultCube();
    } else if (getBool("Center") != m_loadedCenter || getBool("Scale") != m_loadedScale) {
        upload(m_raw);
    }
    if (auto* p = getParameter("Reload")) p->eventTriggered = false;
}

void ModelModule::drawGeometry(Renderer*, GeoState& state, float) {
    if (!m_shader) return;
    applyIterationLinks();
    reloadIfNeeded();

    Mat4 mvp = frameViewProjection(state.width, state.height) * state.model;
    if (getBool("Wireframe")) glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    glEnable(GL_BLEND);
    if (state.additive) glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    else glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

    m_shader->bind();
    m_shader->setMat4("mvp", mvp.m);
    m_shader->setMat4("model", state.model.m);
    const bool colorize = getBool("Colorize") || state.colorOverride;
    m_shader->setVec4("color", colorize ? state.color[0] : 1.0f, colorize ? state.color[1] : 1.0f,
                      colorize ? state.color[2] : 1.0f, state.color[3]);
    const int lightMode = (getBool("Global Light") ? 1 : 0) | (getBool("3-Light") ? 2 : 0);
    m_shader->setInt("lightMode", lightMode);
    const float az = getFloat("L. Azimuth") * 3.14159265f / 180.0f;
    const float el = getFloat("L. Elevation") * 3.14159265f / 180.0f;
    m_shader->setVec3("lightDir", std::sin(az) * std::cos(el), std::sin(el), std::cos(az) * std::cos(el));
    m_shader->setFloat("intensity", getFloat("Intensity"));
    uint32_t tex = getInputTexture(0);
    m_shader->setInt("textured", tex ? 1 : 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);
    m_shader->setInt("tex", 0);
    glBindVertexArray(m_vao);
    glDrawArrays(GL_TRIANGLES, 0, m_vertexCount);
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    m_shader->unbind();
    glDisable(GL_BLEND);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
}

void ModelModule::render(Renderer* renderer, float time) {
    if (!m_outputTarget) return;
    m_outputTarget->bind();
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    // A lone model always gets correct occlusion (DepthTest does this in chains)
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
