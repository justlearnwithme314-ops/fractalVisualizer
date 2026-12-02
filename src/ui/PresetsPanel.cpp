// PresetsPanel.cpp - Hot-load presets, quick F1..F10 slots & scene switcher with transitions

#include "ui/PresetsPanel.h"
#include "core/Application.h"
#include "core/MidiInput.h"
#include "core/PresetManager.h"
#include "core/Scene.h"
#include "ui/UIManager.h"

#include <imgui.h>
#include <algorithm>
#include <cstdio>
#include <string>

namespace Fractal {

void PresetsPanel::render(Application& app, bool& open) {
    if (!open) return;
    if (!ImGui::Begin("Scenes & Presets", &open)) {
        ImGui::End();
        return;
    }

    // 1. Scenes + Transition Settings
    ImGui::SeparatorText("Scenes & Transitions (Keys 1-9, [ / ])");
    static const char* kTransNames[] = {"Cut", "Crossfade", "Additive", "Wipe Left", "Zoom Dissolve"};
    int tType = std::clamp(app.getTransitionType(), 0, 4);
    ImGui::SetNextItemWidth(135);
    if (ImGui::Combo("Transition", &tType, kTransNames, 5)) app.setTransitionType(tType);
    ImGui::SameLine();
    float tDur = app.getTransitionDuration();
    ImGui::SetNextItemWidth(110);
    if (ImGui::SliderFloat("Duration", &tDur, 0.0f, 3.0f, "%.2fs")) app.setTransitionDuration(tDur);

    int cur = app.getCurrentSceneIndex();
    int count = app.getSceneCount();
    if (ImGui::Button("<< Prev ([)") && count > 1) app.switchScene((cur + count - 1) % count);
    ImGui::SameLine();
    if (ImGui::Button("Next (]) >>") && count > 1) app.switchScene((cur + 1) % count);

    for (int i = 0; i < count; i++) {
        Scene* sc = app.getScene(i);
        bool active = (i == cur);
        if (i > 0 && (i % 3) != 0) ImGui::SameLine();
        if (active) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.22f, 0.52f, 0.85f, 1.0f));
        char btn[96];
        if (i < 9) std::snprintf(btn, sizeof(btn), "[%d] %s##sc%d", i + 1, sc->getName().c_str(), i);
        else std::snprintf(btn, sizeof(btn), "%s##sc%d", sc->getName().c_str(), i);
        if (ImGui::Button(btn, ImVec2(125, 28))) app.switchScene(i);
        if (active) ImGui::PopStyleColor();
    }

    // 2. Quick Preset Slots (F1..F10)
    PresetManager* pm = app.getPresetManager();
    MidiInput* midi = app.getMidiInput();
    if (pm) {
        ImGui::SeparatorText("Quick Preset Slots (F1-F10 Load, Shift+F1-F10 Save)");
        for (int i = 0; i < PresetManager::kSlotCount; i++) {
            auto& s = pm->slot(i);
            ImGui::PushID(i);
            char lbl[96];
            std::snprintf(lbl, sizeof(lbl), "F%d: %s%s", i + 1, s.name.c_str(), s.occupied() ? "" : " (empty)");
            ImGui::BeginDisabled(!s.occupied());
            if (ImGui::Button(lbl, ImVec2(175, 0))) {
                app.loadQuickPresetSlot(i);
                if (auto* ui = app.getUIManager()) ui->clearSelection();
            }
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (ImGui::Button("Save")) app.saveQuickPresetSlot(i);
            ImGui::SameLine();
            if (midi) {
                std::string mTag = "preset_" + std::to_string(i);
                MidiLearnResult lr;
                if (midi->pollLearnedAny(mTag, lr)) {
                    s.midiType = lr.isNote ? 1 : 2;
                    s.midiChannel = lr.channel;
                    s.midiNumber = lr.number;
                }
                bool learning = midi->isLearning(mTag);
                char mbuf[28];
                if (learning) std::snprintf(mbuf, sizeof(mbuf), "Hit...");
                else if (s.midiType == 1) std::snprintf(mbuf, sizeof(mbuf), "N%d", s.midiNumber);
                else if (s.midiType == 2) std::snprintf(mbuf, sizeof(mbuf), "CC%d", s.midiNumber);
                else std::snprintf(mbuf, sizeof(mbuf), "MIDI");
                if (learning) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.85f, 0.35f, 0.1f, 1.0f));
                if (ImGui::Button(mbuf, ImVec2(52, 0))) {
                    if (learning) midi->cancelLearn();
                    else midi->startLearnAny(mTag);
                }
                if (learning) ImGui::PopStyleColor();
                if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) { s.midiType = 0; s.midiNumber = -1; }
            }
            ImGui::PopID();
        }

        // 3. Disk Presets (Presets/ folder hot-load & auto-reload)
        ImGui::SeparatorText("Disk Presets (Hot-Load)");
        static char s_presetName[128] = "MyPreset";
        ImGui::SetNextItemWidth(160);
        ImGui::InputText("##pname", s_presetName, sizeof(s_presetName));
        ImGui::SameLine();
        if (ImGui::Button("Save Preset")) app.savePresetToDisk(s_presetName);
        ImGui::SameLine();
        if (ImGui::Button("Refresh")) pm->rescanDiskPresets();

        bool autoRel = pm->isAutoReload();
        if (ImGui::Checkbox("Auto-Reload Active File When Changed on Disk", &autoRel)) pm->setAutoReload(autoRel);

        ImGui::BeginChild("##diskPresets", ImVec2(0, 140), ImGuiChildFlags_Borders);
        const auto& disk = pm->getDiskPresets();
        if (disk.empty()) {
            ImGui::TextDisabled("No presets in Presets/ yet. Click 'Save Preset' above.");
        }
        for (const auto& d : disk) {
            if (ImGui::Selectable((d.name + "##" + d.path).c_str())) {
                app.hotLoadPresetFile(d.path);
                if (auto* ui = app.getUIManager()) ui->clearSelection();
            }
        }
        ImGui::EndChild();
    }

    ImGui::End();
}

} // namespace Fractal
