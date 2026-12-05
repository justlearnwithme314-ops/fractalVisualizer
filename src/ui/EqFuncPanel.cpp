// EqFuncPanel.cpp - 8-Band Graphic Equalizer, Quick Router & Math Function Generators

#include "ui/EqFuncPanel.h"
#include "audio/AudioAnalyzer.h"
#include "core/Application.h"
#include "core/ModuleGraph.h"
#include "core/Scene.h"
#include "modules/Module.h"
#include "ui/UIManager.h"

#include <imgui.h>
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace Fractal {

void EqFuncPanel::render(Application& app, bool& open) {
    if (!open) return;
    if (!ImGui::Begin("Equalizer & Math Function Generators", &open)) {
        ImGui::End();
        return;
    }

    if (ImGui::BeginTabBar("##eqFuncTabs")) {
        if (ImGui::BeginTabItem("8-Band Equalizer & Router")) {
            renderEqTab(app);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Math Function Generators (f1..f4)")) {
            renderFuncTab(app);
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    ImGui::End();
}

void EqFuncPanel::renderEqTab(Application& app) {
    AudioAnalyzer* an = app.getAudioAnalyzer();
    if (!an) {
        ImGui::TextDisabled("Audio analyzer unavailable.");
        return;
    }

    ImGui::TextUnformatted("Presets:");
    ImGui::SameLine();
    if (ImGui::SmallButton("Flat")) an->applyEqPreset(0);
    ImGui::SameLine();
    if (ImGui::SmallButton("Bass Punch")) an->applyEqPreset(1);
    ImGui::SameLine();
    if (ImGui::SmallButton("Mid Focus")) an->applyEqPreset(2);
    ImGui::SameLine();
    if (ImGui::SmallButton("Treble Spark")) an->applyEqPreset(3);
    ImGui::SameLine();
    if (ImGui::SmallButton("Strobe Gate")) an->applyEqPreset(4);
    ImGui::SameLine();
    if (ImGui::SmallButton("Reset EQ")) an->resetEq();

    ImGui::Spacing();
    static const char* kBandTitles[8] = {"Sub", "Bass", "LMid", "Mid", "HMid", "Pres", "Bril", "Air"};
    static const char* kBandFreqs[8] = {"20-60", "60-250", "250-500", "500-2k", "2k-4k", "4k-6k", "6k-12k", "12k-20k"};

    if (ImGui::BeginTable("##eqStrips", 8, ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingStretchSame)) {
        for (int b = 0; b < 8; b++) {
            ImGui::TableNextColumn();
            ImGui::PushID(b);
            auto& cfg = an->getEqConfig(b);
            const float raw = std::clamp(an->getRawBand(b), 0.0f, 1.0f);
            const float shaped = std::clamp(an->getBand(b), 0.0f, 1.0f);

            ImGui::Text("%s", kBandTitles[b]);
            ImGui::TextDisabled("%s", kBandFreqs[b]);

            // Vertical dual level bar (raw faint + shaped bright) + gain slider side-by-side
            ImVec2 barPos = ImGui::GetCursorScreenPos();
            const float barW = 14.0f, barH = 110.0f;
            ImDrawList* dl = ImGui::GetWindowDrawList();
            dl->AddRectFilled(barPos, ImVec2(barPos.x + barW, barPos.y + barH), IM_COL32(20, 22, 28, 255), 2.0f);
            dl->AddRectFilled(ImVec2(barPos.x + 1, barPos.y + barH * (1.0f - raw)),
                              ImVec2(barPos.x + barW - 1, barPos.y + barH), IM_COL32(80, 95, 115, 140), 1.0f);
            dl->AddRectFilled(ImVec2(barPos.x + 2, barPos.y + barH * (1.0f - shaped)),
                              ImVec2(barPos.x + barW - 2, barPos.y + barH),
                              IM_COL32(55 + b * 24, 225 - b * 14, 240 - b * 18, 240), 1.0f);
            if (cfg.threshold > 0.01f) {
                float ty = barPos.y + barH * (1.0f - cfg.threshold);
                dl->AddLine(ImVec2(barPos.x, ty), ImVec2(barPos.x + barW, ty), IM_COL32(255, 180, 50, 220), 1.0f);
            }
            ImGui::Dummy(ImVec2(barW, barH));
            ImGui::SameLine();
            ImGui::VSliderFloat("##gain", ImVec2(24, barH), &cfg.gain, 0.0f, 4.0f, "%.1f");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Band Gain (0..4x)");

            ImGui::SetNextItemWidth(-1);
            ImGui::DragFloat("##thr", &cfg.threshold, 0.01f, 0.0f, 0.9f, "Gt %.2f");
            ImGui::SetNextItemWidth(-1);
            ImGui::DragFloat("##rel", &cfg.release, 0.01f, 0.0f, 1.0f, "Rl %.2f");

            if (cfg.mute) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.78f, 0.18f, 0.18f, 1.0f));
            if (ImGui::SmallButton("M")) cfg.mute = !cfg.mute;
            if (cfg.mute) ImGui::PopStyleColor();
            ImGui::SameLine();
            if (cfg.solo) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.82f, 0.58f, 0.12f, 1.0f));
            if (ImGui::SmallButton("S")) cfg.solo = !cfg.solo;
            if (cfg.solo) ImGui::PopStyleColor();

            ImGui::PopID();
        }
        ImGui::EndTable();
    }

    ImGui::Separator();
    ImGui::TextDisabled("Shaped Composite Outputs:  Bass %.2f   Mid %.2f   Treble %.2f   Onset %.2f   Vol %.2f",
                        an->getBass(), an->getMid(), an->getHigh(), an->getOnset(), an->getVolume());

    ImGui::Separator();
    ImGui::TextColored(ImVec4(0.45f, 0.88f, 1.0f, 1.0f), "Quick Parameter Router (Send EQ Band / Math Func -> Any Parameter)");
    Scene* sc = app.getCurrentScene();
    if (!sc || sc->getModuleGraph()->getModules().empty()) {
        ImGui::TextDisabled("No modules in active scene.");
        return;
    }

    static const LinkSource kRouteSources[] = {
        LinkSource::SubBass, LinkSource::Bass, LinkSource::LowMid, LinkSource::Mid,
        LinkSource::HighMid, LinkSource::Presence, LinkSource::Brilliance, LinkSource::Air,
        LinkSource::Treble, LinkSource::Beat, LinkSource::Onset, LinkSource::Volume,
        LinkSource::Func1, LinkSource::Func2, LinkSource::Func3, LinkSource::Func4
    };
    constexpr int kNumRouteSources = static_cast<int>(sizeof(kRouteSources) / sizeof(kRouteSources[0]));
    m_routeSourceIdx = std::clamp(m_routeSourceIdx, 0, kNumRouteSources - 1);

    const auto& mods = sc->getModuleGraph()->getModules();
    m_routeModIdx = std::clamp(m_routeModIdx, 0, int(mods.size()) - 1);

    ImGui::SetNextItemWidth(175);
    if (ImGui::BeginCombo("Source", linkSourceName(kRouteSources[m_routeSourceIdx]))) {
        for (int i = 0; i < kNumRouteSources; i++) {
            if (ImGui::Selectable(linkSourceName(kRouteSources[i]), i == m_routeSourceIdx)) m_routeSourceIdx = i;
        }
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Use Selected Mod")) {
        if (UIManager* ui = app.getUIManager(); ui && ui->getSelectedModule()) {
            for (int i = 0; i < int(mods.size()); i++) {
                if (mods[i].get() == ui->getSelectedModule()) { m_routeModIdx = i; break; }
            }
        }
    }

    Module* targetMod = mods[m_routeModIdx].get();
    ImGui::SetNextItemWidth(210);
    if (ImGui::BeginCombo("Target Module", targetMod->getName().c_str())) {
        for (int i = 0; i < int(mods.size()); i++) {
            ImGui::PushID(i);
            std::string lb = mods[i]->getName() + " (" + mods[i]->getTypeName() + ")";
            if (ImGui::Selectable(lb.c_str(), i == m_routeModIdx)) {
                m_routeModIdx = i;
                m_routeParamIdx = 0;
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }

    targetMod = mods[m_routeModIdx].get();
    std::vector<int> linkable;
    for (int i = 0; i < int(targetMod->getParameters().size()); i++) {
        if (targetMod->getParameters()[i].isLinkable()) linkable.push_back(i);
    }

    if (linkable.empty()) {
        ImGui::TextDisabled("Selected module has no linkable parameters.");
    } else {
        m_routeParamIdx = std::clamp(m_routeParamIdx, 0, int(linkable.size()) - 1);
        ModuleParameter& tp = targetMod->getParameters()[linkable[m_routeParamIdx]];
        ImGui::SameLine();
        ImGui::SetNextItemWidth(190);
        if (ImGui::BeginCombo("Parameter", tp.displayName().c_str())) {
            for (int i = 0; i < int(linkable.size()); i++) {
                auto& cand = targetMod->getParameters()[linkable[i]];
                if (ImGui::Selectable(cand.displayName().c_str(), i == m_routeParamIdx)) {
                    m_routeParamIdx = i;
                    m_routeMin = cand.minValue;
                    m_routeMax = cand.maxValue;
                }
            }
            ImGui::EndCombo();
        }

        ImGui::SetNextItemWidth(95);
        ImGui::DragFloat("Min", &m_routeMin, 0.02f);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(95);
        ImGui::DragFloat("Max", &m_routeMax, 0.02f);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(95);
        ImGui::DragFloat("Smooth", &m_routeSmooth, 0.01f, 0.0f, 0.99f, "%.2f");
        ImGui::SameLine();
        if (ImGui::SmallButton("Fit Range")) {
            m_routeMin = tp.minValue;
            m_routeMax = tp.maxValue;
        }
        ImGui::SameLine();
        if (ImGui::Button("Link Parameter!")) {
            app.pushUndo("Route EQ/Func -> " + tp.displayName());
            tp.link.source = kRouteSources[m_routeSourceIdx];
            tp.link.min = m_routeMin;
            tp.link.max = m_routeMax;
            tp.link.smoothing = m_routeSmooth;
            if (UIManager* ui = app.getUIManager()) {
                ui->setSelectedModule(targetMod);
                ui->setStatusText("Linked " + std::string(linkSourceName(tp.link.source)) + " -> " +
                                  targetMod->getName() + "." + tp.displayName());
            }
        }
    }
}

void EqFuncPanel::renderFuncTab(Application& app) {
    PerformanceState& perf = app.getPerformanceState();
    UIManager* ui = app.getUIManager();
    Module* selected = ui ? ui->getSelectedModule() : nullptr;

    struct FuncPreset { const char* label; const char* expr; float lo; float hi; };
    static const FuncPreset kPresets[] = {
        {"Sine LFO",           "0.5 + 0.5 * sin(t * 2.0)",                          0.0f, 1.0f},
        {"BPM Beat Pulse",     "pow(1.0 - phase, 3.0)",                              0.0f, 1.0f},
        {"Bass Kick Env",      "clamp(bass * 1.5 - 0.18, 0, 1) ^ 2",                0.0f, 1.0f},
        {"Treble Spin Ramp",   "fract(t * (0.2 + treble * 2.2))",                   0.0f, 1.0f},
        {"Strobe Gate",        "step(0.65, fract(beats * 2.0)) * clamp(vol * 2, 0, 1)", 0.0f, 1.0f},
        {"Harmonic Lissajous", "0.5 + 0.35 * sin(t * 3.0) * cos(t * 1.5 + bass * 3.0)", 0.0f, 1.0f},
        {"Smooth Drift",       "noise(t * 0.45 + bass * 0.6)",                      0.0f, 1.0f},
        {"8-Step Quantized",   "floor(fract(beats * 0.25) * 8.0) / 7.0",            0.0f, 1.0f}
    };

    for (int i = 0; i < 4; i++) {
        auto& fg = perf.funcGens[i];
        ImGui::PushID(i);

        ImGui::TextColored(ImVec4(0.35f, 0.9f, 1.0f, 1.0f), "Func %d (f%d)", i + 1, i + 1);
        ImGui::SameLine();
        char nbuf[48];
        std::snprintf(nbuf, sizeof(nbuf), "%s", fg.name.c_str());
        ImGui::SetNextItemWidth(130);
        if (ImGui::InputText("##name", nbuf, sizeof(nbuf))) fg.name = nbuf;

        ImGui::SameLine();
        ImGui::SetNextItemWidth(150);
        if (ImGui::BeginCombo("##preset", "Load Formula...")) {
            for (const auto& pr : kPresets) {
                if (ImGui::Selectable(pr.label)) {
                    fg.name = pr.label;
                    fg.expression = pr.expr;
                    fg.minOut = pr.lo;
                    fg.maxOut = pr.hi;
                    fg.clamp01 = true;
                }
            }
            ImGui::EndCombo();
        }

        ImGui::SameLine();
        if (fg.error.empty()) {
            ImGui::TextColored(ImVec4(0.35f, 0.92f, 0.45f, 1.0f), "Out: %.3f (raw %.3f)", fg.output, fg.rawOutput);
        } else {
            ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f), "Error: %s", fg.error.c_str());
        }

        char ebuf[512];
        std::snprintf(ebuf, sizeof(ebuf), "%s", fg.expression.c_str());
        ImGui::SetNextItemWidth(-1);
        if (ImGui::InputText("##expr", ebuf, sizeof(ebuf))) fg.expression = ebuf;

        // Unroll circular history buffer so plot scrolls smoothly left -> right
        float plot[MathFunctionGen::kHistorySize];
        for (int k = 0; k < MathFunctionGen::kHistorySize; k++) {
            plot[k] = fg.history[(fg.historyHead + k) % MathFunctionGen::kHistorySize];
        }
        ImGui::PlotLines("##wave", plot, MathFunctionGen::kHistorySize, 0, nullptr, 0.0f, 1.0f, ImVec2(240, 38));
        ImGui::SameLine();
        ImGui::BeginGroup();
        ImGui::SetNextItemWidth(72);
        ImGui::DragFloat("Min In", &fg.minOut, 0.02f);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(72);
        ImGui::DragFloat("Max In", &fg.maxOut, 0.02f);
        ImGui::SameLine();
        ImGui::Checkbox("Clamp 0..1", &fg.clamp01);

        if (selected) {
            std::vector<int> linkIdx;
            for (int p = 0; p < int(selected->getParameters().size()); p++) {
                if (selected->getParameters()[p].isLinkable()) linkIdx.push_back(p);
            }
            if (!linkIdx.empty()) {
                m_funcLinkParamIdx[i] = std::clamp(m_funcLinkParamIdx[i], 0, int(linkIdx.size()) - 1);
                auto& tp = selected->getParameters()[linkIdx[m_funcLinkParamIdx[i]]];
                ImGui::SetNextItemWidth(145);
                if (ImGui::BeginCombo("##linkTarget", tp.displayName().c_str())) {
                    for (int p = 0; p < int(linkIdx.size()); p++) {
                        auto& cand = selected->getParameters()[linkIdx[p]];
                        if (ImGui::Selectable(cand.displayName().c_str(), p == m_funcLinkParamIdx[i])) {
                            m_funcLinkParamIdx[i] = p;
                        }
                    }
                    ImGui::EndCombo();
                }
                ImGui::SameLine();
                if (ImGui::SmallButton("Link to Selected")) {
                    app.pushUndo("Link Func -> " + tp.displayName());
                    tp.link.source = static_cast<LinkSource>(int(LinkSource::Func1) + i);
                    if (tp.maxValue > tp.minValue) {
                        tp.link.min = tp.minValue;
                        tp.link.max = tp.maxValue;
                    }
                }
            }
        }
        ImGui::EndGroup();

        ImGui::Separator();
        ImGui::PopID();
    }

    ImGui::TextDisabled("Variables: t, bpm, beats, beat, phase, bar, vol, sub, bass, mid, treble, eq0..eq7, onset, centroid, m1..m8, f1..f4");
    ImGui::TextDisabled("Functions: sin, cos, tan, asin, acos, atan, atan2, sinh, cosh, tanh, abs, sqrt, exp, log, pow, mod, fract, step, smoothstep, clamp, lerp, noise, rand, if");
}

} // namespace Fractal
