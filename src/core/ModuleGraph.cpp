// ModuleGraph.cpp - Module connection graph with topological sort

#include "core/ModuleGraph.h"
#include "modules/Module.h"

#include <algorithm>
#include <queue>
#include <unordered_map>
#include <unordered_set>
#include <iostream>

namespace Fractal {

ModuleGraph::ModuleGraph() = default;

ModuleGraph::~ModuleGraph() {
    clear();
}

Module* ModuleGraph::addModule(std::unique_ptr<Module> module) {
    if (!module) return nullptr;
    Module* raw = module.get();
    m_modules.push_back(std::move(module));
    m_sortDirty = true;
    return raw;
}

void ModuleGraph::removeModule(Module* module) {
    if (!module || module->getTypeName() == "Output") return;   // the scene output stays
    disconnectAll(module);
    if (m_outputModule == module) m_outputModule = nullptr;

    auto it = std::find_if(m_modules.begin(), m_modules.end(),
        [module](const std::unique_ptr<Module>& m) { return m.get() == module; });
    if (it != m_modules.end()) {
        (*it)->shutdown();
        m_modules.erase(it);
    }
    m_sortDirty = true;
}

int ModuleGraph::indexOf(const Module* module) const {
    for (size_t i = 0; i < m_modules.size(); i++)
        if (m_modules[i].get() == module) return static_cast<int>(i);
    return -1;
}

Module* ModuleGraph::getModule(int index) const {
    if (index < 0 || index >= static_cast<int>(m_modules.size())) return nullptr;
    return m_modules[index].get();
}

bool ModuleGraph::connect(Module* source, Module* target, int inputIndex) {
    if (!source || !target || source == target) return false;
    if (inputIndex < 0 || inputIndex >= target->getInputCount()) return false;
    if (wouldCreateCycle(source, target)) {
        std::cerr << "[ModuleGraph] Connection would create a cycle" << std::endl;
        return false;
    }

    disconnect(target, inputIndex);
    m_connections.push_back(ModuleConnection{source, target, inputIndex});
    m_sortDirty = true;
    return true;
}

void ModuleGraph::disconnect(Module* target, int inputIndex) {
    m_connections.erase(
        std::remove_if(m_connections.begin(), m_connections.end(),
            [target, inputIndex](const ModuleConnection& c) {
                return c.target == target && c.targetInputIndex == inputIndex;
            }),
        m_connections.end());
    m_sortDirty = true;
}

void ModuleGraph::disconnectAll(Module* module) {
    m_connections.erase(
        std::remove_if(m_connections.begin(), m_connections.end(),
            [module](const ModuleConnection& c) { return c.source == module || c.target == module; }),
        m_connections.end());
    m_sortDirty = true;
}

Module* ModuleGraph::getInputSource(const Module* target, int inputIndex) const {
    for (const auto& c : m_connections)
        if (c.target == target && c.targetInputIndex == inputIndex) return c.source;
    return nullptr;
}

std::vector<Module*> ModuleGraph::getInputModules(const Module* module) const {
    std::vector<Module*> inputs;
    for (const auto& c : m_connections)
        if (c.target == module) inputs.push_back(c.source);
    return inputs;
}

std::vector<Module*> ModuleGraph::getOutputModules(const Module* module) const {
    std::vector<Module*> outputs;
    for (const auto& c : m_connections)
        if (c.source == module) outputs.push_back(c.target);
    return outputs;
}

bool ModuleGraph::wouldCreateCycle(const Module* source, const Module* target) const {
    // source -> target creates a cycle if source is reachable from target
    std::unordered_set<const Module*> visited;
    std::queue<const Module*> toVisit;
    toVisit.push(target);
    while (!toVisit.empty()) {
        const Module* current = toVisit.front();
        toVisit.pop();
        if (current == source) return true;
        if (!visited.insert(current).second) continue;
        for (const auto& c : m_connections)
            if (c.source == current) toVisit.push(c.target);
    }
    return false;
}

const std::vector<Module*>& ModuleGraph::getRenderOrder() {
    if (m_sortDirty) {
        topologicalSort();
        m_sortDirty = false;
    }
    return m_renderOrder;
}

void ModuleGraph::topologicalSort() {
    // Kahn's algorithm; ties broken by insertion order so output is stable
    m_renderOrder.clear();
    std::unordered_map<const Module*, int> inDegree;
    for (const auto& m : m_modules) inDegree[m.get()] = 0;
    for (const auto& c : m_connections) inDegree[c.target]++;

    std::queue<Module*> ready;
    for (const auto& m : m_modules)
        if (inDegree[m.get()] == 0) ready.push(m.get());

    while (!ready.empty()) {
        Module* mod = ready.front();
        ready.pop();
        m_renderOrder.push_back(mod);
        for (const auto& c : m_connections) {
            if (c.source == mod && --inDegree[c.target] == 0) ready.push(c.target);
        }
    }

    if (m_renderOrder.size() != m_modules.size()) {
        std::cerr << "[ModuleGraph] Warning: cycle detected in module graph" << std::endl;
    }
}

Module* ModuleGraph::getOutputModule() {
    for (const auto& m : m_modules)
        if (m->getTypeName() == "Output") return m.get();
    if (m_outputModule) return m_outputModule;
    const auto& order = getRenderOrder();
    for (auto it = order.rbegin(); it != order.rend(); ++it) {
        if (getOutputModules(*it).empty()) return *it;
    }
    return order.empty() ? nullptr : order.back();
}

void ModuleGraph::clear() {
    m_connections.clear();
    for (auto& m : m_modules) m->shutdown();
    m_modules.clear();
    m_renderOrder.clear();
    m_outputModule = nullptr;
    m_sortDirty = true;
}

} // namespace Fractal
