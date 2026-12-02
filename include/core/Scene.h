// Scene.h - A single visual scene containing a module graph

#pragma once

#include <string>
#include <memory>
#include <chrono>
#include <unordered_map>
#include <cstdint>
#include <nlohmann/json_fwd.hpp>

namespace Fractal {

class Renderer;
class ModuleGraph;
class Module;
struct AudioFrame;
struct RenderContext;

class Scene {
public:
    explicit Scene(const std::string& name = "Scene 1");
    ~Scene();

    const std::string& getName() const { return m_name; }
    void setName(const std::string& name) { m_name = name; }

    ModuleGraph* getModuleGraph() const { return m_moduleGraph.get(); }

    // Render every module (in dependency order) into its own target
    void render(Renderer* renderer, const AudioFrame& audio, const RenderContext& ctx);

    // Texture shown as the scene output (0 if nothing to show)
    uint32_t getOutputTexture() const { return m_outputTexture; }
    int getOutputWidth() const { return m_outputWidth; }
    int getOutputHeight() const { return m_outputHeight; }

    // What a module effectively outputs this frame (handles bypass/power)
    uint32_t getEffectiveOutput(const Module* module) const;

    bool isEnabled() const { return m_enabled; }
    void setEnabled(bool enabled) { m_enabled = enabled; }

    // Power cycle: ISF TIME restarts from 0
    void restart();
    float getSceneTime() const;
    void setTransportSeconds(double t) { m_transportSeconds = t; }

    // Serialization. fromJSON creates + initializes modules at the given size.
    void toJSON(nlohmann::json& out) const;
    // Makes sure the scene has its "Output" output node (creates + wires it if missing)
    Module* ensureOutputNode(int renderWidth, int renderHeight);
    static void moduleToJSON(const Module& m, nlohmann::json& out);
    // File/folder parameters under this folder are stored relative to it
    static void setPathBase(const std::string& dir);
    // Creates + initializes a module from JSON (nullptr on failure)
    static std::unique_ptr<Module> moduleFromJSON(const nlohmann::json& in, int renderWidth, int renderHeight);
    bool fromJSON(const nlohmann::json& in, int renderWidth, int renderHeight);

private:
    std::string m_name;
    std::unique_ptr<ModuleGraph> m_moduleGraph;
    bool m_enabled = true;
    std::chrono::steady_clock::time_point m_startTime;
    double m_transportSeconds = 0.0;
    double m_timeOffset = 0.0;

    struct TexRef { uint32_t tex = 0; int w = 0; int h = 0; };
    std::unordered_map<const Module*, TexRef> m_effective;
    uint32_t m_outputTexture = 0;
    int m_outputWidth = 0;
    int m_outputHeight = 0;
};

} // namespace Fractal
