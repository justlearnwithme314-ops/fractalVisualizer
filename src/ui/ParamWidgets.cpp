// ParamWidgets.cpp - ImGui widgets for module parameters

#include "ui/ParamWidgets.h"
#include "modules/Module.h"
#include "core/Application.h"
#include "core/MidiInput.h"
#include "core/Platform.h"

#include <imgui.h>
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <string>

namespace Fractal {
namespace ParamWidgets {

static bool inputString(const char* id, std::string& value, float width) {
    char buf[1024];
    std::snprintf(buf, sizeof(buf), "%s", value.c_str());
    ImGui::SetNextItemWidth(width);
    if (ImGui::InputText(id, buf, sizeof(buf), ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll)) {
        value = buf;
        return true;
    }
    // Also commit when focus leaves the field
    if (ImGui::IsItemDeactivatedAfterEdit()) { value = buf; return true; }
    return false;
}

bool drawValue(ModuleParameter& p, bool compact, float width) {
    const char* id = compact ? "##v" : p.displayName().c_str();
    const float range = p.maxValue - p.minValue;
    bool changed = false;
    const bool linked = p.link.active();
    if (linked) ImGui::BeginDisabled();   // driven by the link

    switch (p.type) {
        case ParameterType::Float: {
            ImGui::SetNextItemWidth(width);
            if (compact) {
                float speed = range > 0.0f ? range / 200.0f : 0.01f;
                changed = ImGui::DragFloat(id, &p.floatValue, speed, p.minValue, p.maxValue, "%.3f");
            } else {
                changed = ImGui::SliderFloat(id, &p.floatValue, p.minValue, p.maxValue, "%.3f");
            }
            break;
        }
        case ParameterType::Int:
            ImGui::SetNextItemWidth(width);
            if (compact) changed = ImGui::DragInt(id, &p.intValue, 0.2f, int(p.minValue), int(p.maxValue));
            else changed = ImGui::SliderInt(id, &p.intValue, int(p.minValue), int(p.maxValue));
            break;
        case ParameterType::Bool:
            changed = ImGui::Checkbox(id, &p.boolValue);
            break;
        case ParameterType::Event:
            if (linked) ImGui::EndDisabled();
            if (ImGui::Button(compact ? "go##ev" : p.displayName().c_str(), ImVec2(compact ? 0 : width, 0))) {
                p.eventTriggered = true;
                changed = true;
            }
            if (linked) ImGui::BeginDisabled();
            break;
        case ParameterType::Color: {
            ImGuiColorEditFlags f = ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_AlphaPreviewHalf;
            if (compact) f |= ImGuiColorEditFlags_NoInputs;
            ImGui::SetNextItemWidth(width);
            changed = ImGui::ColorEdit4(id, p.colorValue, f);
            break;
        }
        case ParameterType::Point2D: {
            ImGui::PushID(&p);
            float half = (width - ImGui::GetStyle().ItemInnerSpacing.x) * 0.5f;
            ImGui::SetNextItemWidth(half);
            float sx = std::max(0.001f, (p.pointMax[0] - p.pointMin[0]) / 200.0f);
            float sy = std::max(0.001f, (p.pointMax[1] - p.pointMin[1]) / 200.0f);
            changed |= ImGui::DragFloat("##x", &p.pointValue[0], sx, p.pointMin[0], p.pointMax[0], "x %.2f");
            ImGui::SameLine(0, ImGui::GetStyle().ItemInnerSpacing.x);
            ImGui::SetNextItemWidth(half);
            changed |= ImGui::DragFloat("##y", &p.pointValue[1], sy, p.pointMin[1], p.pointMax[1], "y %.2f");
            ImGui::PopID();
            if (!compact) { ImGui::SameLine(); ImGui::TextUnformatted(p.displayName().c_str()); }
            break;
        }
        case ParameterType::Enum: {
            int current = 0;
            for (size_t i = 0; i < p.enumValues.size(); i++)
                if (p.enumValues[i] == p.intValue) current = int(i);
            auto labelAt = [&](size_t i) -> std::string {
                if (i < p.enumLabels.size()) return p.enumLabels[i];
                return std::to_string(i < p.enumValues.size() ? p.enumValues[i] : int(i));
            };
            ImGui::SetNextItemWidth(width);
            if (p.enumValues.empty()) {
                changed = ImGui::DragInt(id, &p.intValue, 0.2f, int(p.minValue), int(p.maxValue));
            } else if (ImGui::BeginCombo(id, labelAt(current).c_str())) {
                for (size_t i = 0; i < p.enumValues.size(); i++) {
                    bool sel = int(i) == current;
                    if (ImGui::Selectable(labelAt(i).c_str(), sel)) { p.intValue = p.enumValues[i]; changed = true; }
                    if (sel) ImGui::SetItemDefaultFocus();
                }
                ImGui::EndCombo();
            }
            break;
        }
        case ParameterType::String:
            changed = inputString(id, p.stringValue, width);
            break;
        case ParameterType::File:
        case ParameterType::Folder: {
            ImGui::PushID(&p);
            const float btn = ImGui::GetFrameHeight() * 1.6f;
            std::string shown = p.stringValue.empty() ? std::string() :
                                std::filesystem::u8path(p.stringValue).filename().u8string();
            if (compact) {
                // Node body: show just the file name, full path in the tooltip
                ImGui::SetNextItemWidth(width - btn - ImGui::GetStyle().ItemInnerSpacing.x);
                char buf[512];
                std::snprintf(buf, sizeof(buf), "%s", shown.empty() ? "(none)" : shown.c_str());
                ImGui::InputText("##f", buf, sizeof(buf), ImGuiInputTextFlags_ReadOnly);
                if (ImGui::IsItemHovered() && !p.stringValue.empty()) ImGui::SetTooltip("%s", p.stringValue.c_str());
            } else {
                changed |= inputString("##f", p.stringValue, width - btn - ImGui::GetStyle().ItemInnerSpacing.x);
            }
            ImGui::SameLine(0, ImGui::GetStyle().ItemInnerSpacing.x);
            if (ImGui::Button("...", ImVec2(btn, 0))) {
                std::string picked = p.type == ParameterType::File
                    ? Platform::openFileDialog("Choose " + p.displayName(), p.fileFilter)
                    : Platform::pickFolderDialog("Choose " + p.displayName());
                if (!picked.empty()) { p.stringValue = picked; changed = true; }
            }
            ImGui::PopID();
            if (!compact) { ImGui::SameLine(); ImGui::TextUnformatted(p.displayName().c_str()); }
            break;
        }
    }

    if (linked) ImGui::EndDisabled();
    return changed;
}

bool drawLinkEditor(ModuleParameter& p) {
    bool changed = false;
    ParameterLink& l = p.link;
    int src = int(l.source);
    ImGui::SetNextItemWidth(150);
    if (ImGui::BeginCombo("source", linkSourceName(l.source))) {
        for (int i = 0; i < int(LinkSource::Count); i++) {
            if (ImGui::Selectable(linkSourceName(LinkSource(i)), i == src)) {
                l.source = LinkSource(i);
                changed = true;
                // Sensible default range: the parameter's own range
                if (l.source != LinkSource::None && l.min == 0.0f && l.max == 1.0f && p.maxValue > p.minValue) {
                    l.min = p.minValue;
                    l.max = p.maxValue;
                }
            }
        }
        ImGui::EndCombo();
    }
    if (l.source != LinkSource::None) {
        ImGui::ProgressBar(std::clamp(l.lastSignal, 0.0f, 1.0f), ImVec2(150, 10), "");
        if (l.source == LinkSource::Expression) {
            ImGui::SetNextItemWidth(220);
            if (inputString("formula", l.expression, 220.0f)) changed = true;
            if (!l.exprError.empty()) {
                ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.3f, 1.0f), "%s", l.exprError.c_str());
            } else {
                ImGui::TextDisabled("Vars: t bpm beats phase bar vol bass mid high onset centroid b0..b7 m1..m8 lo hi");
            }
        } else if (l.source == LinkSource::MidiCC) {
            ImGui::SetNextItemWidth(90);
            changed |= ImGui::SliderInt("CC #", &l.midiCC, 0, 127);
            if (MidiInput* midi = Application::getInstance().getMidiInput()) {
                std::string tag = "link_" + std::to_string(reinterpret_cast<uintptr_t>(&p));
                int learned = -1;
                if (midi->pollLearnedCC(tag, learned)) { l.midiCC = learned; changed = true; }
                ImGui::SameLine();
                bool learning = midi->isLearning(tag);
                if (learning) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.85f, 0.35f, 0.1f, 1.0f));
                if (ImGui::Button(learning ? "Listening..." : "MIDI Learn")) {
                    if (learning) midi->cancelLearn(); else midi->startLearn(tag);
                }
                if (learning) ImGui::PopStyleColor();
            }
        } else if (l.source == LinkSource::OSC) {
            changed |= inputString("osc addr", l.oscAddress, 150.0f);
        }

        float lo = p.type == ParameterType::Bool || p.type == ParameterType::Event ? 0.0f : p.minValue;
        float hi = p.type == ParameterType::Bool || p.type == ParameterType::Event ? 1.0f : p.maxValue;
        if (hi <= lo) hi = lo + 1.0f;
        float speed = (hi - lo) / 200.0f;
        if (l.source != LinkSource::Expression) {
            ImGui::SetNextItemWidth(150);
            changed |= ImGui::DragFloat("min (at 0)", &l.min, speed, lo - (hi - lo), hi + (hi - lo));
            ImGui::SetNextItemWidth(150);
            changed |= ImGui::DragFloat("max (at 1)", &l.max, speed, lo - (hi - lo), hi + (hi - lo));
            ImGui::SetNextItemWidth(150);
            changed |= ImGui::SliderFloat("curve", &l.curve, 0.1f, 5.0f, "%.2f");
        }
        changed |= ImGui::Checkbox("invert", &l.invert);
        if (l.source == LinkSource::Time || l.source == LinkSource::SineLFO ||
            l.source == LinkSource::TriangleLFO || l.source == LinkSource::SquareLFO ||
            l.source == LinkSource::NoiseLFO || l.source == LinkSource::Random) {
            ImGui::SameLine();
            changed |= ImGui::Checkbox("BPM sync", &l.bpmSync);
            ImGui::SetNextItemWidth(150);
            changed |= ImGui::DragFloat(l.bpmSync ? "rate (beats)" : "speed (Hz)", &l.speed, 0.01f, 0.0f, 50.0f);
        }
        if (p.type == ParameterType::Float) {
            ImGui::SetNextItemWidth(150);
            changed |= ImGui::SliderFloat("smoothing", &l.smoothing, 0.0f, 0.99f);
        }
    }
    return changed;
}

bool drawLinkButton(ModuleParameter& p) {
    if (!p.isLinkable()) {
        ImGui::Dummy(ImVec2(ImGui::GetFrameHeight(), ImGui::GetFrameHeight()));
        return false;
    }
    const bool active = p.link.active();
    if (active) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.85f, 0.45f, 0.1f, 1.0f));
    bool clicked = ImGui::Button("L##link", ImVec2(ImGui::GetFrameHeight(), ImGui::GetFrameHeight()));
    if (active) ImGui::PopStyleColor();
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip(active ? "Linked to %s (click to edit)" : "Link to audio / LFO", linkSourceName(p.link.source));
    if (clicked) ImGui::OpenPopup("##linkpopup");
    bool changed = false;
    if (ImGui::BeginPopup("##linkpopup")) {
        ImGui::Text("Link \"%s\"", p.displayName().c_str());
        ImGui::Separator();
        changed = drawLinkEditor(p);
        ImGui::EndPopup();
    }
    return changed;
}

} // namespace ParamWidgets
} // namespace Fractal
