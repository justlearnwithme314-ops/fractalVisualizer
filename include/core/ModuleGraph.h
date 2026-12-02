// ModuleGraph.h - Directed graph of connected modules forming a scene

#pragma once

#include <string>
#include <vector>
#include <memory>

namespace Fractal {

class Module;

// A connection from a module's output to one input slot of another module
struct ModuleConnection {
    Module* source = nullptr;
    Module* target = nullptr;
    int targetInputIndex = 0;
};

// The module graph owns all modules of a scene and their connections.
// Modules are rendered in topological order (sources first) so each module's
// inputs are ready when it runs.
class ModuleGraph {
public:
    ModuleGraph();
    ~ModuleGraph();

    // Module management (graph takes ownership)
    Module* addModule(std::unique_ptr<Module> module);
    void removeModule(Module* module);
    const std::vector<std::unique_ptr<Module>>& getModules() const { return m_modules; }
    int getModuleCount() const { return static_cast<int>(m_modules.size()); }
    int indexOf(const Module* module) const;
    Module* getModule(int index) const;

    // Connections. connect() replaces whatever was on that input; fails on cycles.
    bool connect(Module* source, Module* target, int inputIndex = 0);
    void disconnect(Module* target, int inputIndex);
    void disconnectAll(Module* module);
    const std::vector<ModuleConnection>& getConnections() const { return m_connections; }

    // Source feeding a given input slot (nullptr if unconnected)
    Module* getInputSource(const Module* target, int inputIndex) const;
    std::vector<Module*> getInputModules(const Module* module) const;
    std::vector<Module*> getOutputModules(const Module* module) const;

    bool wouldCreateCycle(const Module* source, const Module* target) const;

    // Topological render order (cached)
    const std::vector<Module*>& getRenderOrder();

    // The module whose output is shown as the scene output.
    // If unset, the last sink (module without outputs) in render order is used.
    void setOutputModule(Module* module) { m_outputModule = module; }
    Module* getExplicitOutputModule() const { return m_outputModule; }
    Module* getOutputModule();

    void clear();

private:
    void topologicalSort();

    std::vector<std::unique_ptr<Module>> m_modules;
    std::vector<ModuleConnection> m_connections;
    std::vector<Module*> m_renderOrder;
    bool m_sortDirty = true;
    Module* m_outputModule = nullptr;
};

} // namespace Fractal
