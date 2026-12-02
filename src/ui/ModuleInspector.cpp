// ModuleInspector.cpp - Module details inspector

#include "ui/ModuleInspector.h"
#include "core/Application.h"
#include "core/ModuleGraph.h"
#include "core/RenderTarget.h"
#include "core/Scene.h"
#include "modules/Module.h"
#include "modules/ISFModule.h"
#include "modules/MediaModules.h"
#include "modules/ShaderModules.h"
#include "modules/NetworkModules.h"

#include <imgui.h>
#include <string>

namespace Fractal {

ModuleInspector::ModuleInspector() = default;
ModuleInspector::~ModuleInspector() = default;

void ModuleInspector::render(Application& app, Module* selected) {
    if (!ImGui::Begin("Inspector")) {
        ImGui::End();
        return;
    }

    Scene* scene = app.getCurrentScene();
    if (!selected || !scene) {
        ImGui::TextDisabled("No module selected");
        ImGui::End();
        return;
    }
    ModuleGraph* graph = scene->getModuleGraph();

    ImGui::Text("%s", selected->getName().c_str());
    ImGui::TextDisabled("%s  |  type: %s", Module::categoryToString(selected->getCategory()),
                        selected->getTypeName().c_str());

    if (auto* isf = dynamic_cast<ISFModule*>(selected)) {
        const auto& d = isf->getISFData();
        ImGui::TextWrapped("File: %s", d.path.c_str());
        if (!d.credit.empty()) ImGui::TextWrapped("Credit: %s", d.credit.c_str());
        if (!d.passes.empty()) ImGui::Text("Passes: %d", static_cast<int>(d.passes.size()));
    }
    if (auto* isf = dynamic_cast<ISFModule*>(selected)) {
        if (!isf->getISFData().path.empty() && ImGui::Button("Reload shader")) isf->reload();
    }
    if (auto* video = dynamic_cast<VideoModuleBase*>(selected)) {
        ImGui::TextWrapped("Status: %s", video->getStatus().c_str());
    }
    if (auto* glsl = dynamic_cast<GLSLShaderModule*>(selected)) {
        if (!glsl->getError().empty()) ImGui::TextColored(ImVec4(1, 0.4f, 0.3f, 1), "%s", glsl->getError().c_str());
    }
    if (auto* spout = dynamic_cast<SpoutReceiverModule*>(selected)) {
        ImGui::TextWrapped("Status: %s", spout->getStatus().c_str());
    }
    if (auto* spoutOut = dynamic_cast<SpoutSenderModule*>(selected)) {
        ImGui::TextWrapped("Status: %s", spoutOut->getStatus().c_str());
    }
    if (auto* osc = dynamic_cast<OSCSenderModule*>(selected)) {
        ImGui::TextWrapped("Status: %s", osc->getStatus().c_str());
    }
    if (auto* ms = dynamic_cast<MidiSenderModule*>(selected)) {
        ImGui::TextWrapped("Status: %s", ms->getStatus().c_str());
    }
    if (auto* ss = dynamic_cast<SerialSenderModule*>(selected)) {
        ImGui::TextWrapped("Status: %s", ss->getStatus().c_str());
    }
    if (auto* an = dynamic_cast<ArtNetSenderModule*>(selected)) {
        ImGui::TextWrapped("Status: %s", an->getStatus().c_str());
    }

    if (auto* rt = selected->getOutputTarget()) {
        ImGui::Text("Output: %dx%d %s", rt->getWidth(), rt->getHeight(), rt->isFloat() ? "RGBA32F" : "RGBA8");
    }

    // Input routing
    if (selected->getInputCount() > 0) {
        ImGui::SeparatorText("Inputs");
        for (int i = 0; i < selected->getInputCount(); i++) {
            Module* current = graph->getInputSource(selected, i);
            std::string label = selected->getInputName(i);
            ImGui::PushID(i);
            if (ImGui::BeginCombo(label.c_str(), current ? current->getName().c_str() : "(none)")) {
                if (ImGui::Selectable("(none)", current == nullptr)) graph->disconnect(selected, i);
                for (const auto& m : graph->getModules()) {
                    if (m.get() == selected) continue;
                    bool cycle = graph->wouldCreateCycle(m.get(), selected);
                    ImGui::BeginDisabled(cycle);
                    std::string name = m->getName() + "##" + std::to_string(reinterpret_cast<uintptr_t>(m.get()));
                    if (ImGui::Selectable(name.c_str(), current == m.get())) graph->connect(m.get(), selected, i);
                    ImGui::EndDisabled();
                }
                ImGui::EndCombo();
            }
            ImGui::PopID();
        }
    }

    ImGui::SeparatorText("Output");
    auto outs = graph->getOutputModules(selected);
    if (outs.empty()) {
        ImGui::TextDisabled("Feeds: (nothing)");
    } else {
        for (Module* o : outs) ImGui::BulletText("%s", o->getName().c_str());
    }

    ImGui::End();
}

} // namespace Fractal
