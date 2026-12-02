// ModMatrixPanel.cpp - Unified Modulation Matrix table

#include "ui/ModMatrixPanel.h"
#include "core/Application.h"
#include "core/ModuleGraph.h"
#include "core/Scene.h"
#include "modules/Module.h"

#include <imgui.h>
#include <algorithm>
#include <string>

namespace Fractal {

void ModMatrixPanel::render(Application& app, Module*& selected, bool& open) {
    if (!open) return;
    if (!ImGui::Begin("Mod Matrix", &open)) {
        ImGui::End();
        return;
    }

    Scene* scene = app.getCurrentScene();
    if (!scene) {
        ImGui::TextDisabled("No active scene");
        ImGui::End();
        return;
    }

    ModuleGraph* graph = scene->getModuleGraph();
    int totalLinks = 0;
    for (const auto& modPtr : graph->getModules()) {
        for (const auto& p : modPtr->getParameters()) {
            if (p.link.active()) totalLinks++;
        }
    }

    ImGui::Text("Active Modulations: %d", totalLinks);
    ImGui::SameLine();
    ImGui::TextDisabled("  (Click any row to select its module)");
    ImGui::Separator();

    if (totalLinks == 0) {
        ImGui::TextDisabled("No active parameter links. Click [L] on any parameter to link audio, LFO, MIDI, OSC, or expressions.");
        ImGui::End();
        return;
    }

    const ImGuiTableFlags flags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
                                  ImGuiTableFlags_Resizable | ImGuiTableFlags_ScrollY;
    if (ImGui::BeginTable("##ModMatrixTable", 10, flags)) {
        ImGui::TableSetupColumn("Module", ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn("Parameter", ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn("Source", ImGuiTableColumnFlags_WidthStretch, 1.1f);
        ImGui::TableSetupColumn("Signal", ImGuiTableColumnFlags_WidthFixed, 68.0f);
        ImGui::TableSetupColumn("Min", ImGuiTableColumnFlags_WidthFixed, 62.0f);
        ImGui::TableSetupColumn("Max", ImGuiTableColumnFlags_WidthFixed, 62.0f);
        ImGui::TableSetupColumn("Curve", ImGuiTableColumnFlags_WidthFixed, 54.0f);
        ImGui::TableSetupColumn("Inv", ImGuiTableColumnFlags_WidthFixed, 30.0f);
        ImGui::TableSetupColumn("Smooth", ImGuiTableColumnFlags_WidthFixed, 56.0f);
        ImGui::TableSetupColumn("##Act", ImGuiTableColumnFlags_WidthFixed, 52.0f);
        ImGui::TableHeadersRow();

        for (const auto& modPtr : graph->getModules()) {
            Module* mod = modPtr.get();
            for (auto& p : mod->getParameters()) {
                if (!p.link.active()) continue;
                ImGui::PushID(&p);
                ImGui::TableNextRow();

                ImGui::TableNextColumn();
                bool isSel = (selected == mod);
                if (ImGui::Selectable(mod->getName().c_str(), isSel, ImGuiSelectableFlags_AllowOverlap)) {
                    selected = mod;
                }

                ImGui::TableNextColumn();
                ImGui::TextUnformatted(p.displayName().c_str());

                ImGui::TableNextColumn();
                ImGui::SetNextItemWidth(-1);
                int src = int(p.link.source);
                if (ImGui::BeginCombo("##src", linkSourceName(p.link.source))) {
                    for (int i = 0; i < int(LinkSource::Count); i++) {
                        if (ImGui::Selectable(linkSourceName(LinkSource(i)), i == src)) {
                            p.link.source = LinkSource(i);
                        }
                    }
                    ImGui::EndCombo();
                }

                ImGui::TableNextColumn();
                ImGui::ProgressBar(std::clamp(p.link.lastSignal, 0.0f, 1.0f), ImVec2(-1, 0), "");

                float step = std::max(0.001f, (p.maxValue - p.minValue) / 200.0f);
                ImGui::TableNextColumn();
                ImGui::SetNextItemWidth(-1);
                ImGui::DragFloat("##min", &p.link.min, step);

                ImGui::TableNextColumn();
                ImGui::SetNextItemWidth(-1);
                ImGui::DragFloat("##max", &p.link.max, step);

                ImGui::TableNextColumn();
                ImGui::SetNextItemWidth(-1);
                ImGui::DragFloat("##curve", &p.link.curve, 0.02f, 0.1f, 5.0f, "%.2f");

                ImGui::TableNextColumn();
                ImGui::Checkbox("##inv", &p.link.invert);

                ImGui::TableNextColumn();
                ImGui::SetNextItemWidth(-1);
                ImGui::DragFloat("##sm", &p.link.smoothing, 0.01f, 0.0f, 0.99f, "%.2f");

                ImGui::TableNextColumn();
                if (ImGui::Button("Unlink")) {
                    app.pushUndo("Unlink " + p.displayName());
                    p.link.source = LinkSource::None;
                }
                ImGui::PopID();
            }
        }
        ImGui::EndTable();
    }

    ImGui::End();
}

} // namespace Fractal
