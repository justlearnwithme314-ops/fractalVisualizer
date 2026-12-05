// Scene.cpp - Scene rendering and (de)serialization

#include "core/Scene.h"
#include "core/ModuleGraph.h"
#include "core/ModuleFactory.h"
#include "core/Renderer.h"
#include "core/RenderTarget.h"
#include "modules/Module.h"
#include "modules/BasicModules.h"

#include <nlohmann/json.hpp>
#include <iostream>
#include <filesystem>
#include <chrono>

namespace fs = std::filesystem;
#include <algorithm>

using json = nlohmann::json;

namespace Fractal {

Scene::Scene(const std::string& name)
    : m_name(name)
    , m_moduleGraph(std::make_unique<ModuleGraph>())
    , m_startTime(std::chrono::steady_clock::now())
{
}

Scene::~Scene() = default;

float Scene::getSceneTime() const {
    return float(std::max(0.0, m_transportSeconds - m_timeOffset));
}

void Scene::restart() {
    m_startTime = std::chrono::steady_clock::now();
    m_timeOffset = m_transportSeconds;
}

uint32_t Scene::getEffectiveOutput(const Module* module) const {
    auto it = m_effective.find(module);
    return it != m_effective.end() ? it->second.tex : 0;
}

void Scene::render(Renderer* renderer, const AudioFrame& audio, const RenderContext& parentCtx) {
    m_outputTexture = 0;
    if (!m_enabled || !renderer) return;

    m_transportSeconds = parentCtx.transportSeconds;
    RenderContext ctx = parentCtx;
    ctx.scene = this;
    const float dt = ctx.transportPlaying ? renderer->getDeltaTime() : 0.0f;
    m_effective.clear();

    for (Module* mod : m_moduleGraph->getRenderOrder()) {
        if (!mod || !mod->isInitialized()) continue;

        // Feed inputs from upstream modules' effective outputs
        mod->clearInputTextures();
        for (int i = 0; i < mod->getInputCount(); i++) {
            Module* src = m_moduleGraph->getInputSource(mod, i);
            if (!src) continue;
            mod->setInputModule(i, src);
            auto it = m_effective.find(src);
            if (it != m_effective.end() && it->second.tex) {
                mod->setInputTexture(i, it->second.tex, it->second.w, it->second.h);
            }
        }

        TexRef out;
        if (!mod->isPowered()) {
            // Powered off: outputs nothing
            mod->setLastRenderMs(0.0f);
        } else if (mod->isBypassed()) {
            // Bypass: pass input 0 straight through
            mod->setLastRenderMs(0.0f);
            Module* src = mod->getInputCount() > 0 ? m_moduleGraph->getInputSource(mod, 0) : nullptr;
            if (src) {
                auto it = m_effective.find(src);
                if (it != m_effective.end()) out = it->second;
            }
        } else {
            mod->setAudioFrame(audio);
            mod->setRenderContext(ctx);
            mod->updateLinks(audio, dt);
            const auto t0 = std::chrono::steady_clock::now();
            mod->render(renderer, getSceneTime());
            const auto t1 = std::chrono::steady_clock::now();
            const float ms = std::chrono::duration<float, std::milli>(t1 - t0).count();
            mod->setLastRenderMs(mod->getLastRenderMs() * 0.85f + ms * 0.15f);
            int through = mod->getPassthroughInput();
            auto* res = dynamic_cast<ResolutionModule*>(mod);
            if (res && res->shownTexture()) {
                out = {res->shownTexture(), mod->getOutputWidth(), mod->getOutputHeight()};
            } else if (through >= 0) {
                out = {mod->getInputTexture(through), mod->getInputWidth(through), mod->getInputHeight(through)};
            } else {
                out = {mod->getOutputTexture(), mod->getOutputWidth(), mod->getOutputHeight()};
            }
        }
        m_effective[mod] = out;
    }

    if (Module* outMod = m_moduleGraph->getOutputModule()) {
        auto it = m_effective.find(outMod);
        if (it != m_effective.end()) {
            m_outputTexture = it->second.tex;
            m_outputWidth = it->second.w;
            m_outputHeight = it->second.h;
        }
    }
    RenderTarget::unbind();
}

// ---------------------------------------------------------------------------
// Serialization
// ---------------------------------------------------------------------------

static std::string s_pathBase;

void Scene::setPathBase(const std::string& dir) { s_pathBase = dir; }

static std::string toStoredPath(const std::string& path) {
    if (s_pathBase.empty() || path.empty()) return path;
    std::error_code ec;
    fs::path abs = fs::absolute(fs::u8path(path), ec);
    fs::path rel = fs::relative(abs, fs::u8path(s_pathBase), ec);
    if (ec || rel.empty() || rel.u8string().rfind("..", 0) == 0) return path;
    return "./" + rel.generic_u8string();
}

static std::string fromStoredPath(const std::string& path) {
    if (s_pathBase.empty() || path.rfind("./", 0) != 0) return path;
    return (fs::u8path(s_pathBase) / fs::u8path(path.substr(2))).u8string();
}

static json paramToJSON(const ModuleParameter& p) {
    switch (p.type) {
        case ParameterType::Float: return p.floatValue;
        case ParameterType::Int:
        case ParameterType::Enum:  return p.intValue;
        case ParameterType::Bool:  return p.boolValue;
        case ParameterType::Color: return json::array({p.colorValue[0], p.colorValue[1], p.colorValue[2], p.colorValue[3]});
        case ParameterType::Point2D: return json::array({p.pointValue[0], p.pointValue[1]});
        case ParameterType::Event: return nullptr;
        case ParameterType::String:
        case ParameterType::File:
        case ParameterType::Folder: return toStoredPath(p.stringValue);
    }
    return nullptr;
}

static void paramFromJSON(ModuleParameter& p, const json& v) {
    try {
        switch (p.type) {
            case ParameterType::Float: if (v.is_number()) p.floatValue = v.get<float>(); break;
            case ParameterType::Int:
            case ParameterType::Enum:  if (v.is_number()) p.intValue = v.get<int>(); break;
            case ParameterType::Bool:  if (v.is_boolean()) p.boolValue = v.get<bool>(); else if (v.is_number()) p.boolValue = v.get<float>() > 0.5f; break;
            case ParameterType::Color:
                if (v.is_array()) for (size_t i = 0; i < 4 && i < v.size(); i++) p.colorValue[i] = v[i].get<float>();
                break;
            case ParameterType::Point2D:
                if (v.is_array() && v.size() >= 2) { p.pointValue[0] = v[0].get<float>(); p.pointValue[1] = v[1].get<float>(); }
                break;
            case ParameterType::Event: break;
            case ParameterType::String:
                if (v.is_string()) p.stringValue = v.get<std::string>();
                break;
            case ParameterType::File:
            case ParameterType::Folder:
                if (v.is_string()) p.stringValue = fromStoredPath(v.get<std::string>());
                break;
        }
    } catch (const json::exception&) {
        // ignore malformed values, keep default
    }
}

static json linkToJSON(const ParameterLink& l) {
    json j = {{"source", int(l.source)}, {"min", l.min}, {"max", l.max}, {"speed", l.speed}, {"smoothing", l.smoothing}};
    if (std::fabs(l.curve - 1.0f) > 1e-4f) j["curve"] = l.curve;
    if (l.invert) j["invert"] = true;
    if (l.bpmSync) j["bpmSync"] = true;
    if (!l.expression.empty()) j["expression"] = l.expression;
    if (l.midiCC != 1) j["midiCC"] = l.midiCC;
    if (!l.oscAddress.empty() && l.oscAddress != "/value") j["oscAddress"] = l.oscAddress;
    return j;
}

void Scene::moduleToJSON(const Module& m, json& jm) {
    if (auto* missing = dynamic_cast<const MissingModule*>(&m)) {
        jm = json::parse(missing->savedJson(), nullptr, false);
        if (jm.is_discarded()) jm = json::object();
        jm["pos"] = json::array({m.editorX, m.editorY});
        return;
    }
    jm = json::object();
    jm["type"] = m.getTypeName();
    jm["name"] = m.getName();
    if (!m.getSource().empty()) jm["source"] = m.getSource();
    jm["bypassed"] = m.isBypassed();
    jm["powered"] = m.isPowered();
    jm["pos"] = json::array({m.editorX, m.editorY});
    if (m.editorCollapsed) jm["collapsed"] = true;
    json params = json::object();
    json links = json::object();
    for (const auto& p : m.getParameters()) {
        json v = paramToJSON(p);
        if (!v.is_null()) params[p.name] = v;
        if (p.link.active()) links[p.name] = linkToJSON(p.link);
    }
    jm["params"] = params;
    if (!links.empty()) jm["links"] = links;
}

std::unique_ptr<Module> Scene::moduleFromJSON(const json& jm, int renderWidth, int renderHeight) {
    const std::string type = jm.value("type", "");
    const std::string source = jm.value("source", "");
    auto mod = ModuleFactory::create(type, source);
    if (!mod) {
        std::cerr << "[Scene] Could not create module '" << type << "' " << source << " - keeping a placeholder" << std::endl;
        auto missing = std::make_unique<MissingModule>(type, jm.dump());
        missing->initialize(renderWidth, renderHeight);
        if (jm.contains("pos") && jm["pos"].is_array() && jm["pos"].size() >= 2) {
            missing->editorX = jm["pos"][0].get<float>();
            missing->editorY = jm["pos"][1].get<float>();
        }
        return missing;
    }
    // Parameters before initialize(): some modules size themselves from them
    if (jm.contains("params") && jm["params"].is_object()) {
        for (auto it = jm["params"].begin(); it != jm["params"].end(); ++it)
            if (auto* p = mod->getParameter(it.key())) paramFromJSON(*p, it.value());
    }
    if (!mod->initialize(renderWidth, renderHeight)) {
        std::cerr << "[Scene] Could not initialize module '" << type << "'" << std::endl;
        mod->shutdown();
        return nullptr;
    }
    // ISF modules create parameters on load; apply again in case of late creation
    if (jm.contains("params") && jm["params"].is_object()) {
        for (auto it = jm["params"].begin(); it != jm["params"].end(); ++it)
            if (auto* p = mod->getParameter(it.key())) paramFromJSON(*p, it.value());
    }
    if (jm.contains("links") && jm["links"].is_object()) {
        for (auto it = jm["links"].begin(); it != jm["links"].end(); ++it) {
            auto* p = mod->getParameter(it.key());
            if (!p || !it.value().is_object()) continue;
            const json& l = it.value();
            p->link.source = LinkSource(std::clamp(l.value("source", 0), 0, int(LinkSource::Count) - 1));
            p->link.min = l.value("min", 0.0f);
            p->link.max = l.value("max", 1.0f);
            p->link.speed = l.value("speed", 1.0f);
            p->link.smoothing = l.value("smoothing", 0.0f);
            p->link.curve = l.value("curve", 1.0f);
            p->link.invert = l.value("invert", false);
            p->link.bpmSync = l.value("bpmSync", false);
            p->link.expression = l.value("expression", std::string());
            p->link.midiCC = std::clamp(l.value("midiCC", 1), 0, 127);
            p->link.oscAddress = l.value("oscAddress", std::string("/value"));
        }
    }
    if (jm.contains("name") && jm["name"].is_string()) mod->setName(jm["name"].get<std::string>());
    mod->setBypassed(jm.value("bypassed", false));
    mod->setPowered(jm.value("powered", true));
    mod->editorCollapsed = jm.value("collapsed", false);
    if (jm.contains("pos") && jm["pos"].is_array() && jm["pos"].size() >= 2) {
        mod->editorX = jm["pos"][0].get<float>();
        mod->editorY = jm["pos"][1].get<float>();
    }
    return mod;
}

void Scene::toJSON(json& out) const {
    out = json::object();
    out["name"] = m_name;
    out["enabled"] = m_enabled;

    json modules = json::array();
    for (const auto& m : m_moduleGraph->getModules()) {
        json jm;
        moduleToJSON(*m, jm);
        modules.push_back(jm);
    }
    out["modules"] = modules;

    json conns = json::array();
    for (const auto& c : m_moduleGraph->getConnections()) {
        conns.push_back({{"source", m_moduleGraph->indexOf(c.source)},
                         {"target", m_moduleGraph->indexOf(c.target)},
                         {"input", c.targetInputIndex}});
    }
    out["connections"] = conns;


}

bool Scene::fromJSON(const json& in, int renderWidth, int renderHeight) {
    m_moduleGraph->clear();
    m_name = in.value("name", m_name);
    m_enabled = in.value("enabled", true);

    // Keep indices aligned with the file even if a module fails to load
    std::vector<Module*> byIndex;
    if (in.contains("modules") && in["modules"].is_array()) {
        for (const auto& jm : in["modules"]) {
            auto mod = moduleFromJSON(jm, renderWidth, renderHeight);
            if (!mod) {
                byIndex.push_back(nullptr);
                continue;
            }
            if (!jm.contains("pos")) {
                // No saved position: lay out in a grid so nodes don't overlap
                const int i = static_cast<int>(byIndex.size());
                mod->editorX = (i % 4) * 280.0f;
                mod->editorY = (i / 4) * 280.0f;
            }
            byIndex.push_back(m_moduleGraph->addModule(std::move(mod)));
        }
    }

    auto at = [&](int i) -> Module* {
        return (i >= 0 && i < static_cast<int>(byIndex.size())) ? byIndex[i] : nullptr;
    };

    if (in.contains("connections") && in["connections"].is_array()) {
        for (const auto& jc : in["connections"]) {
            Module* s = at(jc.value("source", -1));
            Module* t = at(jc.value("target", -1));
            if (s && t) m_moduleGraph->connect(s, t, jc.value("input", 0));
        }
    }

    if (in.contains("output")) m_moduleGraph->setOutputModule(at(in.value("output", -1)));
    ensureOutputNode(renderWidth, renderHeight);

    restart();
    return true;
}

Module* Scene::ensureOutputNode(int renderWidth, int renderHeight) {
    for (const auto& m : m_moduleGraph->getModules())
        if (m->getTypeName() == "Output") return m.get();

    // Older projects had an implicit output: wire it into the new node
    Module* previous = m_moduleGraph->getOutputModule();
    auto out = std::make_unique<OutputModule>();
    out->initialize(renderWidth, renderHeight);
    float maxX = 0.0f, minY = 0.0f;
    for (const auto& m : m_moduleGraph->getModules()) { maxX = std::max(maxX, m->editorX); minY = std::min(minY, m->editorY); }
    out->editorX = m_moduleGraph->getModules().empty() ? 700.0f : maxX + 300.0f;
    out->editorY = minY;
    Module* node = m_moduleGraph->addModule(std::move(out));
    if (previous) m_moduleGraph->connect(previous, node, 0);
    m_moduleGraph->setOutputModule(nullptr);
    return node;
}

} // namespace Fractal
