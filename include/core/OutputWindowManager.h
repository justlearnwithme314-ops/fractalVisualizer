// OutputWindowManager.h - Multi-screen & multi-projector secondary GLFW outputs
// Supports per-output scene routing, spanning crop, 4-corner keystone warp, and 4-edge soft blending.

#pragma once

#include <nlohmann/json_fwd.hpp>
#include <algorithm>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

struct GLFWwindow;

namespace Fractal {

class ShaderProgram;

struct MonitorInfo {
    int index = 0;
    std::string name;
    int x = 0, y = 0;
    int width = 1920, height = 1080;
    int refreshRate = 60;
    bool isPrimary = false;
};

struct OutputSlice {
    std::string name = "Slice 1";
    bool enabled = true;
    std::string sourceScene;    // empty = Main Master Output; otherwise Scene name
    float crop[4] = {0.0f, 0.0f, 1.0f, 1.0f};
    float corners[8] = {        // TL, TR, BR, BL in normalized 0..1 output coordinates
        0.0f, 1.0f,
        1.0f, 1.0f,
        1.0f, 0.0f,
        0.0f, 0.0f
    };
    float edgeBlend[4] = {0.0f, 0.0f, 0.0f, 0.0f}; // Left, Right, Top, Bottom
    float edgeGamma = 2.2f;
    float brightness = 1.0f;
    float opacity = 1.0f;
    bool flipX = false;
    bool flipY = false;
    bool followMaster = false;
};

struct OutputMask {
    std::string name = "Mask 1";
    bool enabled = true;
    float corners[8] = {        // TL, TR, BR, BL in normalized 0..1 output coordinates
        0.35f, 0.65f,
        0.65f, 0.65f,
        0.65f, 0.35f,
        0.35f, 0.35f
    };
};

struct OutputScreenConfig {
    std::string name = "Projector 1";
    bool enabled = false;
    int monitorIndex = -1;      // -1 = Windowed, >=0 = Fullscreen on monitor
    int windowW = 960;
    int windowH = 540;
    float renderScale = 1.0f;   // 0.25 .. 1.0
    std::string sourceScene;    // empty = Main Master Output; otherwise Scene name
    float crop[4] = {0.0f, 0.0f, 1.0f, 1.0f}; // x0, y0, x1, y1
    float corners[8] = {        // TL, TR, BR, BL in normalized 0..1 output coordinates
        0.0f, 1.0f,
        1.0f, 1.0f,
        1.0f, 0.0f,
        0.0f, 0.0f
    };
    float edgeBlend[4] = {0.0f, 0.0f, 0.0f, 0.0f}; // Left, Right, Top, Bottom
    float edgeGamma = 2.2f;
    float brightness = 1.0f;
    bool flipX = false;
    bool flipY = false;
    bool testGrid = false;
    bool muted = false;
    bool followMaster = false;
    std::vector<OutputSlice> slices;
    std::vector<OutputMask> masks;
};

class OutputWindowManager {
public:
    OutputWindowManager();
    ~OutputWindowManager();

    OutputWindowManager(const OutputWindowManager&) = delete;
    OutputWindowManager& operator=(const OutputWindowManager&) = delete;

    std::vector<MonitorInfo> enumerateMonitors() const;

    int getOutputCount() const { return static_cast<int>(m_outputs.size()); }
    OutputScreenConfig& getConfig(int idx) { return m_outputs[idx].config; }
    const OutputScreenConfig& getConfig(int idx) const { return m_outputs[idx].config; }
    bool isOpen(int idx) const;

    int addOutput(const OutputScreenConfig& cfg);
    void removeOutput(int idx, GLFWwindow* mainWindow);
    void setupDualProjectorSpan(GLFWwindow* mainWindow);

    bool openOutput(int idx, GLFWwindow* mainWindow);
    void closeOutput(int idx, GLFWwindow* mainWindow);
    void closeAll(GLFWwindow* mainWindow);

    void triggerIdentify(float seconds = 3.0f);
    void updateIdentify(float dt) { if (m_identifyTimer > 0.0f) m_identifyTimer = std::max(0.0f, m_identifyTimer - dt); }
    bool isIdentifying() const { return m_identifyTimer > 0.0f; }

    // Non-current scenes needed by currently open outputs
    std::vector<std::string> getRequiredExtraScenes(const std::string& currentSceneName) const;

    void renderAll(GLFWwindow* mainWindow, uint32_t mainOutputTex,
                   const std::function<uint32_t(const std::string&)>& sceneTexLookup,
                   float masterDimmer = 1.0f, bool masterBlackout = false,
                   bool masterStrobeFlash = false, bool globalPanic = false);

    nlohmann::json toJSON() const;
    void fromJSON(const nlohmann::json& j, GLFWwindow* mainWindow);

private:
    struct Entry {
        OutputScreenConfig config;
        GLFWwindow* window = nullptr;
        uint32_t vao = 0;
        uint32_t vbo = 0;
        std::unique_ptr<ShaderProgram> shader;
        std::unique_ptr<ShaderProgram> maskShader;
    };
    void destroyEntryGL(Entry& e, GLFWwindow* mainWindow);

    std::vector<Entry> m_outputs;
    float m_identifyTimer = 0.0f;
};

} // namespace Fractal
