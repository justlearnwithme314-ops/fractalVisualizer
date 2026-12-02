// PerformancePanel.cpp - Live Performance surface (8 Macros, 2 XY Pads, 8-Band Spectrum)

#include "ui/PerformancePanel.h"
#include "core/Application.h"
#include "core/MidiInput.h"
#include "audio/AudioAnalyzer.h"

#include <imgui.h>
#include <algorithm>
#include <cstdio>
#include <string>

namespace Fractal {

static void drawXYPad(const char* label, float xy[2], float size) {
    ImGui::BeginGroup();
    ImGui::TextUnformatted(label);
    ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImVec2 p1(p0.x + size, p0.y + size);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p0, p1, IM_COL32(24, 26, 34, 255), 4.0f);
    dl->AddRect(p0, p1, IM_COL32(85, 95, 120, 255), 4.0f);
    for (int i = 1; i < 4; i++) {
        float t = float(i) * 0.25f;
        dl->AddLine(ImVec2(p0.x + size * t, p0.y), ImVec2(p0.x + size * t, p1.y), IM_COL32(42, 46, 58, 255));
        dl->AddLine(ImVec2(p0.x, p0.y + size * t), ImVec2(p1.x, p0.y + size * t), IM_COL32(42, 46, 58, 255));
    }

    ImGui::InvisibleButton(label, ImVec2(size, size));
    if (ImGui::IsItemActive() && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        ImVec2 mp = ImGui::GetIO().MousePos;
        xy[0] = std::clamp((mp.x - p0.x) / size, 0.0f, 1.0f);
        xy[1] = std::clamp(1.0f - (mp.y - p0.y) / size, 0.0f, 1.0f);
    }

    ImVec2 dot(p0.x + xy[0] * size, p0.y + (1.0f - xy[1]) * size);
    dl->AddLine(ImVec2(dot.x, p0.y), ImVec2(dot.x, p1.y), IM_COL32(80, 175, 255, 110));
    dl->AddLine(ImVec2(p0.x, dot.y), ImVec2(p1.x, dot.y), IM_COL32(80, 175, 255, 110));
    dl->AddCircleFilled(dot, 7.0f, IM_COL32(80, 200, 255, 230));
    dl->AddCircle(dot, 7.0f, IM_COL32(255, 255, 255, 255));
    ImGui::TextDisabled("X %.2f  Y %.2f", xy[0], xy[1]);
    ImGui::EndGroup();
}

void PerformancePanel::render(Application& app, bool& open) {
    if (!open) return;
    if (!ImGui::Begin("Performance", &open)) {
        ImGui::End();
        return;
    }

    PerformanceState& perf = app.getPerformanceState();
    MidiInput* midi = app.getMidiInput();
    AudioAnalyzer* an = app.getAudioAnalyzer();

    // Live 8-band spectrum strip
    if (an) {
        static const char* kBandNames[8] = {"Sub", "Bass", "LMid", "Mid", "HMid", "Pres", "Bril", "Air"};
        ImVec2 p0 = ImGui::GetCursorScreenPos();
        float w = std::max(120.0f, ImGui::GetContentRegionAvail().x);
        float h = 44.0f;
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(p0, ImVec2(p0.x + w, p0.y + h), IM_COL32(20, 22, 28, 255), 3.0f);
        float bw = w / 8.0f;
        for (int i = 0; i < 8; i++) {
            float v = std::clamp(an->getBand(i), 0.0f, 1.0f);
            float bh = v * (h - 14.0f);
            ImU32 col = IM_COL32(60 + i * 22, 210 - i * 14, 240 - i * 18, 235);
            dl->AddRectFilled(ImVec2(p0.x + i * bw + 3, p0.y + h - 12.0f - bh),
                              ImVec2(p0.x + (i + 1) * bw - 3, p0.y + h - 12.0f), col, 2.0f);
            dl->AddText(ImVec2(p0.x + i * bw + 4, p0.y + h - 13.0f), IM_COL32(160, 165, 180, 220), kBandNames[i]);
        }
        ImGui::Dummy(ImVec2(w, h));
        ImGui::Text("Onset: %.2f   Centroid: %.2f   Peak: %.2f", an->getOnset(), an->getCentroid(), an->getPeak());
    }

    ImGui::SeparatorText("Macros (LinkSource::Macro1..8)");
    for (int i = 0; i < 8; i++) {
        ImGui::PushID(i);
        std::string tag = "macro_" + std::to_string(i);
        if (midi) {
            int learned = -1;
            if (midi->pollLearnedCC(tag, learned)) perf.macroMidiCC[i] = learned;
            if (perf.macroMidiCC[i] >= 0) perf.macros[i] = midi->getCC(perf.macroMidiCC[i]);
        }

        char nbuf[32];
        std::snprintf(nbuf, sizeof(nbuf), "%s", perf.macroNames[i].c_str());
        ImGui::SetNextItemWidth(85.0f);
        if (ImGui::InputText("##name", nbuf, sizeof(nbuf))) perf.macroNames[i] = nbuf;
        ImGui::SameLine();
        ImGui::SetNextItemWidth(std::max(80.0f, ImGui::GetContentRegionAvail().x - 105.0f));
        ImGui::SliderFloat("##val", &perf.macros[i], 0.0f, 1.0f, "%.3f");
        ImGui::SameLine();
        if (midi) {
            bool learning = midi->isLearning(tag);
            char mLabel[24];
            if (learning) std::snprintf(mLabel, sizeof(mLabel), "Learn...");
            else if (perf.macroMidiCC[i] >= 0) std::snprintf(mLabel, sizeof(mLabel), "CC %d", perf.macroMidiCC[i]);
            else std::snprintf(mLabel, sizeof(mLabel), "MIDI");
            if (learning) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.85f, 0.35f, 0.1f, 1.0f));
            if (ImGui::Button(mLabel, ImVec2(62.0f, 0))) {
                if (learning) midi->cancelLearn();
                else midi->startLearn(tag);
            }
            if (learning) ImGui::PopStyleColor();
            if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) perf.macroMidiCC[i] = -1;
        }
        ImGui::PopID();
    }

    ImGui::SeparatorText("XY Pads (LinkSource::XY1X..XY2Y)");
    float padSize = std::clamp((ImGui::GetContentRegionAvail().x - 24.0f) * 0.5f, 90.0f, 170.0f);
    drawXYPad("XY Pad 1", perf.xyPad[0], padSize);
    ImGui::SameLine(0, 16.0f);
    drawXYPad("XY Pad 2", perf.xyPad[1], padSize);

    ImGui::End();
}

} // namespace Fractal
