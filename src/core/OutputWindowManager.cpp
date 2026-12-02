// OutputWindowManager.cpp - Multi-screen & multi-projector output rendering

#include "core/OutputWindowManager.h"
#include "core/GL.h"
#include "core/ShaderProgram.h"

#include <GLFW/glfw3.h>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <iostream>
#include <set>

using json = nlohmann::json;

namespace Fractal {

static const char* s_projVert = R"(#version 330 core
layout(location = 0) in vec2 pos;
layout(location = 1) in vec2 uv;
out vec2 vUV;
void main() {
    vUV = uv;
    gl_Position = vec4(pos, 0.0, 1.0);
}
)";

static const char* s_projFrag = R"(#version 330 core
uniform sampler2D uTex;
uniform vec4 uCrop;      // x0, y0, x1, y1
uniform vec2 uTL;
uniform vec2 uTR;
uniform vec2 uBR;
uniform vec2 uBL;
uniform vec4 uBlend;     // left, right, top, bottom
uniform float uGamma;
uniform float uBrightness;
uniform int uFlipX;
uniform int uFlipY;
uniform int uTestGrid;
uniform int uIdentify;
uniform int uOutputIndex;
uniform int uStrobeFlash;
in vec2 vUV;
out vec4 fragColor;

mat3 quadToSquare(vec2 p0, vec2 p1, vec2 p2, vec2 p3) {
    vec2 d1 = p1 - p2;
    vec2 d2 = p3 - p2;
    vec2 s = p0 - p1 + p2 - p3;
    float denom = d1.x * d2.y - d2.x * d1.y;
    if (abs(denom) < 1e-6) return mat3(1.0);
    float g = (s.x * d2.y - d2.x * s.y) / denom;
    float h = (d1.x * s.y - s.x * d1.y) / denom;
    float a = p1.x - p0.x + g * p1.x;
    float b = p3.x - p0.x + h * p3.x;
    float c = p0.x;
    float d = p1.y - p0.y + g * p1.y;
    float e = p3.y - p0.y + h * p3.y;
    float f = p0.y;
    return inverse(mat3(a, d, g,  b, e, h,  c, f, 1.0));
}

void main() {
    vec2 uv = vUV;
    mat3 invH = quadToSquare(uBL, uBR, uTR, uTL);
    vec3 q = invH * vec3(uv, 1.0);
    if (abs(q.z) < 1e-6) { fragColor = vec4(0.0, 0.0, 0.0, 1.0); return; }
    vec2 src = q.xy / q.z;
    if (src.x < 0.0 || src.x > 1.0 || src.y < 0.0 || src.y > 1.0) {
        fragColor = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }

    vec2 samp = src;
    if (uFlipX == 1) samp.x = 1.0 - samp.x;
    if (uFlipY == 1) samp.y = 1.0 - samp.y;
    samp = mix(uCrop.xy, uCrop.zw, samp);

    vec3 col = texture(uTex, samp).rgb * uBrightness;
    if (uStrobeFlash == 1) col = vec3(1.0);

    // 4-edge soft projector blending with gamma curve
    float att = 1.0;
    if (uBlend.x > 0.001) att *= pow(smoothstep(0.0, uBlend.x, src.x), 1.0 / max(0.5, uGamma));
    if (uBlend.y > 0.001) att *= pow(smoothstep(0.0, uBlend.y, 1.0 - src.x), 1.0 / max(0.5, uGamma));
    if (uBlend.z > 0.001) att *= pow(smoothstep(0.0, uBlend.z, 1.0 - src.y), 1.0 / max(0.5, uGamma));
    if (uBlend.w > 0.001) att *= pow(smoothstep(0.0, uBlend.w, src.y), 1.0 / max(0.5, uGamma));
    col *= att;

    if (uTestGrid == 1) {
        vec2 g = abs(fract(src * 12.0 - 0.5) - 0.5) / (fwidth(src * 12.0) + 1e-4);
        float line = 1.0 - min(min(g.x, g.y), 1.0);
        float border = max(step(0.985, max(src.x, src.y)), step(min(src.x, src.y), 0.015));
        float diag = smoothstep(0.015, 0.0, abs(src.x - src.y)) + smoothstep(0.015, 0.0, abs(src.x + src.y - 1.0));
        col = mix(col, vec3(0.15, 0.95, 0.55), line * 0.75);
        col = mix(col, vec3(1.0, 0.85, 0.2), clamp(diag, 0.0, 1.0) * 0.6);
        col = mix(col, vec3(1.0, 0.25, 0.2), border);
    }

    if (uIdentify == 1) {
        vec3 idCol = 0.5 + 0.5 * cos(float(uOutputIndex) * 2.1 + vec3(0.0, 2.0, 4.0));
        float frame = max(step(0.94, max(uv.x, uv.y)), step(min(uv.x, uv.y), 0.06));
        float bars = step(0.5, fract(uv.x * float(uOutputIndex + 2))) * step(0.42, uv.y) * step(uv.y, 0.58);
        col = mix(col * 0.35, idCol, max(frame, bars * 0.85));
    }

    fragColor = vec4(clamp(col, 0.0, 1.0), 1.0);
}
)";

OutputWindowManager::OutputWindowManager() = default;
OutputWindowManager::~OutputWindowManager() {
    // Call closeAll(mainWindow) before destroying mainWindow; fallback cleanup here
    for (auto& e : m_outputs) {
        if (e.window) {
            glfwDestroyWindow(e.window);
            e.window = nullptr;
        }
    }
}

std::vector<MonitorInfo> OutputWindowManager::enumerateMonitors() const {
    std::vector<MonitorInfo> out;
    int count = 0;
    GLFWmonitor** monitors = glfwGetMonitors(&count);
    GLFWmonitor* primary = glfwGetPrimaryMonitor();
    for (int i = 0; i < count; i++) {
        GLFWmonitor* m = monitors[i];
        MonitorInfo info;
        info.index = i;
        const char* n = glfwGetMonitorName(m);
        info.name = n ? n : ("Display " + std::to_string(i + 1));
        glfwGetMonitorPos(m, &info.x, &info.y);
        if (const GLFWvidmode* vm = glfwGetVideoMode(m)) {
            info.width = vm->width;
            info.height = vm->height;
            info.refreshRate = vm->refreshRate;
        }
        info.isPrimary = (m == primary);
        out.push_back(std::move(info));
    }
    return out;
}

bool OutputWindowManager::isOpen(int idx) const {
    return idx >= 0 && idx < int(m_outputs.size()) && m_outputs[idx].window != nullptr;
}

int OutputWindowManager::addOutput(const OutputScreenConfig& cfg) {
    Entry e;
    e.config = cfg;
    m_outputs.push_back(std::move(e));
    return static_cast<int>(m_outputs.size()) - 1;
}

void OutputWindowManager::destroyEntryGL(Entry& e, GLFWwindow* mainWindow) {
    if (!e.window) return;
    glfwMakeContextCurrent(e.window);
    e.shader.reset();
    if (e.vao) { glDeleteVertexArrays(1, &e.vao); e.vao = 0; }
    if (e.vbo) { glDeleteBuffers(1, &e.vbo); e.vbo = 0; }
    glfwDestroyWindow(e.window);
    e.window = nullptr;
    e.config.enabled = false;
    if (mainWindow) glfwMakeContextCurrent(mainWindow);
}

void OutputWindowManager::removeOutput(int idx, GLFWwindow* mainWindow) {
    if (idx < 0 || idx >= int(m_outputs.size())) return;
    destroyEntryGL(m_outputs[idx], mainWindow);
    m_outputs.erase(m_outputs.begin() + idx);
}

void OutputWindowManager::setupDualProjectorSpan(GLFWwindow* mainWindow) {
    auto mons = enumerateMonitors();
    OutputScreenConfig left, right;
    left.name = "Projector Left (Span)";
    left.crop[0] = 0.0f; left.crop[2] = 0.55f;
    left.edgeBlend[1] = 0.12f; // soft blend right edge
    left.monitorIndex = mons.size() > 1 ? 1 : -1;

    right.name = "Projector Right (Span)";
    right.crop[0] = 0.45f; right.crop[2] = 1.0f;
    right.edgeBlend[0] = 0.12f; // soft blend left edge
    right.monitorIndex = mons.size() > 2 ? 2 : -1;

    int l = addOutput(left);
    int r = addOutput(right);
    if (mainWindow) {
        openOutput(l, mainWindow);
        openOutput(r, mainWindow);
    }
}

bool OutputWindowManager::openOutput(int idx, GLFWwindow* mainWindow) {
    if (idx < 0 || idx >= int(m_outputs.size()) || !mainWindow) return false;
    Entry& e = m_outputs[idx];
    if (e.window) closeOutput(idx, mainWindow);

    int count = 0;
    GLFWmonitor** monitors = glfwGetMonitors(&count);
    GLFWmonitor* targetMon = nullptr;
    int wx = 100 + idx * 40, wy = 100 + idx * 40;
    int ww = std::max(160, e.config.windowW), wh = std::max(120, e.config.windowH);

    if (e.config.monitorIndex >= 0 && e.config.monitorIndex < count) {
        targetMon = monitors[e.config.monitorIndex];
        if (const GLFWvidmode* vm = glfwGetVideoMode(targetMon)) {
            ww = vm->width;
            wh = vm->height;
        }
        glfwGetMonitorPos(targetMon, &wx, &wy);
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_DECORATED, targetMon ? GLFW_FALSE : GLFW_TRUE);
    glfwWindowHint(GLFW_RESIZABLE, targetMon ? GLFW_FALSE : GLFW_TRUE);

    GLFWwindow* win = glfwCreateWindow(ww, wh, e.config.name.c_str(), nullptr, mainWindow);
    glfwDefaultWindowHints();
    if (!win) {
        std::cerr << "[OutputManager] Failed to create output window: " << e.config.name << std::endl;
        return false;
    }
    if (targetMon) glfwSetWindowPos(win, wx, wy);

    glfwMakeContextCurrent(win);
    glfwSwapInterval(0);

    static const float quad[] = {
        -1.0f, -1.0f, 0.0f, 0.0f,
         1.0f, -1.0f, 1.0f, 0.0f,
        -1.0f,  1.0f, 0.0f, 1.0f,
         1.0f,  1.0f, 1.0f, 1.0f,
    };
    glGenVertexArrays(1, &e.vao);
    glGenBuffers(1, &e.vbo);
    glBindVertexArray(e.vao);
    glBindBuffer(GL_ARRAY_BUFFER, e.vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 16, (void*)0);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 16, (void*)8);
    glBindVertexArray(0);

    e.shader = std::make_unique<ShaderProgram>();
    if (!e.shader->compileFromSource(s_projVert, s_projFrag)) {
        std::cerr << "[OutputManager] Output shader compile failed: " << e.shader->getLastError() << std::endl;
    }

    e.window = win;
    e.config.enabled = true;
    glfwMakeContextCurrent(mainWindow);
    std::cout << "[OutputManager] Opened '" << e.config.name << "' (" << ww << "x" << wh << ")" << std::endl;
    return true;
}

void OutputWindowManager::closeOutput(int idx, GLFWwindow* mainWindow) {
    if (idx < 0 || idx >= int(m_outputs.size())) return;
    destroyEntryGL(m_outputs[idx], mainWindow);
}

void OutputWindowManager::closeAll(GLFWwindow* mainWindow) {
    for (auto& e : m_outputs) destroyEntryGL(e, mainWindow);
}

void OutputWindowManager::triggerIdentify(float seconds) {
    m_identifyTimer = seconds;
}

std::vector<std::string> OutputWindowManager::getRequiredExtraScenes(const std::string& currentSceneName) const {
    std::set<std::string> uniq;
    for (const auto& e : m_outputs) {
        if (e.window && !e.config.sourceScene.empty() && e.config.sourceScene != currentSceneName) {
            uniq.insert(e.config.sourceScene);
        }
    }
    return std::vector<std::string>(uniq.begin(), uniq.end());
}

void OutputWindowManager::renderAll(GLFWwindow* mainWindow, uint32_t mainOutputTex,
                                    const std::function<uint32_t(const std::string&)>& sceneTexLookup,
                                    float masterDimmer, bool masterBlackout,
                                    bool masterStrobeFlash) {
    if (!mainWindow) return;
    bool anyOpen = false;
    for (const auto& e : m_outputs) if (e.window) { anyOpen = true; break; }
    if (!anyOpen) return;

    // Ensure shared textures generated on mainWindow are visible on output contexts
    glFlush();

    for (size_t i = 0; i < m_outputs.size(); i++) {
        Entry& e = m_outputs[i];
        if (!e.window) continue;
        if (glfwWindowShouldClose(e.window)) {
            destroyEntryGL(e, mainWindow);
            continue;
        }

        uint32_t tex = mainOutputTex;
        if (!e.config.sourceScene.empty() && sceneTexLookup) {
            uint32_t st = sceneTexLookup(e.config.sourceScene);
            if (st) tex = st;
        }

        float effBrightness = e.config.muted ? 0.0f : e.config.brightness;
        int strobeFlag = 0;
        if (!e.config.sourceScene.empty() && e.config.followMaster && !e.config.muted) {
            if (masterBlackout) {
                effBrightness = 0.0f;
            } else {
                effBrightness *= masterDimmer;
                if (masterStrobeFlash) strobeFlag = 1;
            }
        }

        int fbw = 0, fbh = 0;
        glfwGetFramebufferSize(e.window, &fbw, &fbh);
        glfwMakeContextCurrent(e.window);
        glViewport(0, 0, fbw, fbh);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        if (tex && e.shader && e.shader->isValid()) {
            e.shader->bind();
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, tex);
            e.shader->setInt("uTex", 0);
            e.shader->setVec4("uCrop", e.config.crop[0], e.config.crop[1], e.config.crop[2], e.config.crop[3]);
            e.shader->setVec2("uTL", e.config.corners[0], e.config.corners[1]);
            e.shader->setVec2("uTR", e.config.corners[2], e.config.corners[3]);
            e.shader->setVec2("uBR", e.config.corners[4], e.config.corners[5]);
            e.shader->setVec2("uBL", e.config.corners[6], e.config.corners[7]);
            e.shader->setVec4("uBlend", e.config.edgeBlend[0], e.config.edgeBlend[1],
                              e.config.edgeBlend[2], e.config.edgeBlend[3]);
            e.shader->setFloat("uGamma", e.config.edgeGamma);
            e.shader->setFloat("uBrightness", effBrightness);
            e.shader->setInt("uFlipX", e.config.flipX ? 1 : 0);
            e.shader->setInt("uFlipY", e.config.flipY ? 1 : 0);
            e.shader->setInt("uTestGrid", e.config.testGrid ? 1 : 0);
            e.shader->setInt("uIdentify", m_identifyTimer > 0.0f ? 1 : 0);
            e.shader->setInt("uOutputIndex", static_cast<int>(i));
            e.shader->setInt("uStrobeFlash", strobeFlag);

            glBindVertexArray(e.vao);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
            glBindVertexArray(0);
            glBindTexture(GL_TEXTURE_2D, 0);
            e.shader->unbind();
        }
        glfwSwapBuffers(e.window);
    }

    glfwMakeContextCurrent(mainWindow);
}

json OutputWindowManager::toJSON() const {
    json arr = json::array();
    for (const auto& e : m_outputs) {
        const auto& c = e.config;
        arr.push_back({
            {"name", c.name},
            {"enabled", c.enabled},
            {"monitorIndex", c.monitorIndex},
            {"windowW", c.windowW},
            {"windowH", c.windowH},
            {"sourceScene", c.sourceScene},
            {"crop", {c.crop[0], c.crop[1], c.crop[2], c.crop[3]}},
            {"corners", {c.corners[0], c.corners[1], c.corners[2], c.corners[3],
                         c.corners[4], c.corners[5], c.corners[6], c.corners[7]}},
            {"edgeBlend", {c.edgeBlend[0], c.edgeBlend[1], c.edgeBlend[2], c.edgeBlend[3]}},
            {"edgeGamma", c.edgeGamma},
            {"brightness", c.brightness},
            {"flipX", c.flipX},
            {"flipY", c.flipY},
            {"testGrid", c.testGrid},
            {"muted", c.muted},
            {"followMaster", c.followMaster}
        });
    }
    return arr;
}

void OutputWindowManager::fromJSON(const json& j, GLFWwindow* mainWindow) {
    closeAll(mainWindow);
    m_outputs.clear();
    if (!j.is_array()) return;
    for (const auto& jc : j) {
        OutputScreenConfig c;
        c.name = jc.value("name", "Projector");
        c.enabled = jc.value("enabled", false);
        c.monitorIndex = jc.value("monitorIndex", -1);
        c.windowW = jc.value("windowW", 960);
        c.windowH = jc.value("windowH", 540);
        c.sourceScene = jc.value("sourceScene", "");
        if (jc.contains("crop") && jc["crop"].is_array() && jc["crop"].size() >= 4)
            for (int k = 0; k < 4; k++) c.crop[k] = jc["crop"][k].get<float>();
        if (jc.contains("corners") && jc["corners"].is_array() && jc["corners"].size() >= 8)
            for (int k = 0; k < 8; k++) c.corners[k] = jc["corners"][k].get<float>();
        if (jc.contains("edgeBlend") && jc["edgeBlend"].is_array() && jc["edgeBlend"].size() >= 4)
            for (int k = 0; k < 4; k++) c.edgeBlend[k] = jc["edgeBlend"][k].get<float>();
        c.edgeGamma = jc.value("edgeGamma", 2.2f);
        c.brightness = jc.value("brightness", 1.0f);
        c.flipX = jc.value("flipX", false);
        c.flipY = jc.value("flipY", false);
        c.testGrid = jc.value("testGrid", false);
        c.muted = jc.value("muted", false);
        c.followMaster = jc.value("followMaster", false);
        int idx = addOutput(c);
        if (c.enabled && mainWindow) openOutput(idx, mainWindow);
    }
}

} // namespace Fractal
