// LightingDmxPanel.cpp - Art-Net DMX512 fixture patcher and live universe monitor UI

#include "ui/LightingDmxPanel.h"
#include "core/Application.h"
#include "core/DmxPatcher.h"

#include <imgui.h>
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace Fractal {

namespace {

int computeNextStartChannel(const std::vector<DmxFixture>& fixtures) {
    int nextCh = 1;
    for (const auto& f : fixtures) {
        if (!f.enabled) continue;
        const int after = f.startChannel + DmxPatcher::channelCount(f.type);
        nextCh = std::max(nextCh, after);
    }
    return std::clamp(nextCh, 1, 512);
}

void addQuickFixture(DmxPatcher& dmx, DmxFixtureType type, const char* baseName) {
    DmxFixture fx;
    fx.type = type;
    fx.startChannel = computeNextStartChannel(dmx.fixtures());
    fx.name = std::string(baseName) + " " + std::to_string(dmx.fixtures().size() + 1);
    dmx.fixtures().push_back(fx);
}

void renderModSourceCombo(const char* id, int& source, bool fullWidth = true) {
    source = std::clamp(source, 0, 11);
    if (fullWidth) ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::BeginCombo(id, DmxPatcher::modSourceName(source))) {
        for (int idx = 0; idx < 12; ++idx) {
            const bool selected = (source == idx);
            if (ImGui::Selectable(DmxPatcher::modSourceName(idx), selected)) {
                source = idx;
            }
            if (selected) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }
}

} // namespace

void LightingDmxPanel::render(Application& app, bool& open) {
    if (!open) return;

    ImGui::SetNextWindowSize(ImVec2(1020.0f, 560.0f), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("DMX Lighting Patcher", &open)) {
        ImGui::End();
        return;
    }

    DmxPatcher* dmx = app.getDmxPatcher();
    if (!dmx) {
        ImGui::TextDisabled("DMX Patcher subsystem is unavailable.");
        ImGui::End();
        return;
    }

    // Top controls: Art-Net enable, live status, target IP, universe, FPS, blackout
    ImGui::Checkbox("Enable Art-Net DMX512 Output", &dmx->enabled);
    ImGui::SameLine();
    if (dmx->enabled) {
        ImGui::TextColored(ImVec4(0.35f, 0.90f, 0.45f, 1.0f), "%s", dmx->getStatus().c_str());
    } else {
        ImGui::TextDisabled("%s", dmx->getStatus().c_str());
    }

    char hostBuf[64] = {};
    std::snprintf(hostBuf, sizeof(hostBuf), "%s", dmx->host.c_str());
    ImGui::SetNextItemWidth(160.0f);
    if (ImGui::InputText("Target IP", hostBuf, sizeof(hostBuf))) {
        dmx->host = hostBuf;
    }

    ImGui::SameLine();
    ImGui::SetNextItemWidth(85.0f);
    if (ImGui::DragInt("Universe", &dmx->universe, 0.1f, 0, 15)) {
        dmx->universe = std::clamp(dmx->universe, 0, 15);
    }

    ImGui::SameLine();
    ImGui::SetNextItemWidth(85.0f);
    if (ImGui::DragInt("Send FPS", &dmx->fps, 0.2f, 1, 44)) {
        dmx->fps = std::clamp(dmx->fps, 1, 44);
    }

    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.72f, 0.16f, 0.16f, 1.0f));
    if (ImGui::Button("Blackout All DMX")) {
        dmx->sendBlackoutPacket();
    }
    ImGui::PopStyleColor();

    // Quick Add Bar
    ImGui::Separator();
    ImGui::TextUnformatted("Quick Add:");
    ImGui::SameLine();
    if (ImGui::Button("+ RGB PAR"))     addQuickFixture(*dmx, DmxFixtureType::RGB3, "RGB PAR");
    ImGui::SameLine();
    if (ImGui::Button("+ RGBW PAR"))    addQuickFixture(*dmx, DmxFixtureType::RGBW4, "RGBW PAR");
    ImGui::SameLine();
    if (ImGui::Button("+ 6ch PAR"))     addQuickFixture(*dmx, DmxFixtureType::Par6, "6ch PAR");
    ImGui::SameLine();
    if (ImGui::Button("+ Moving Head")) addQuickFixture(*dmx, DmxFixtureType::MovingHead8, "Moving Head");
    ImGui::SameLine();
    if (ImGui::Button("+ Strobe Bar"))  addQuickFixture(*dmx, DmxFixtureType::StrobeBar2, "Strobe Bar");
    ImGui::SameLine();
    if (ImGui::Button("+ Dimmer"))      addQuickFixture(*dmx, DmxFixtureType::Dimmer1, "Dimmer");

    ImGui::Spacing();

    // Patched Fixtures Table
    const float monitorReserveH = 118.0f;
    const float tableH = std::max(140.0f, ImGui::GetContentRegionAvail().y - monitorReserveH);
    const ImGuiTableFlags tableFlags = ImGuiTableFlags_Borders |
                                       ImGuiTableFlags_RowBg |
                                       ImGuiTableFlags_Resizable |
                                       ImGuiTableFlags_ScrollY |
                                       ImGuiTableFlags_SizingFixedFit;

    if (ImGui::BeginTable("##DmxFixtures", 11, tableFlags, ImVec2(0.0f, tableH))) {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn("En",           ImGuiTableColumnFlags_WidthFixed,   28.0f);
        ImGui::TableSetupColumn("Name",         ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn("Type",         ImGuiTableColumnFlags_WidthFixed,   130.0f);
        ImGui::TableSetupColumn("Ch (span)",    ImGuiTableColumnFlags_WidthFixed,   92.0f);
        ImGui::TableSetupColumn("Dimmer Src",   ImGuiTableColumnFlags_WidthFixed,   84.0f);
        ImGui::TableSetupColumn("Hue Src",      ImGuiTableColumnFlags_WidthFixed,   84.0f);
        ImGui::TableSetupColumn("Color",        ImGuiTableColumnFlags_WidthFixed,   42.0f);
        ImGui::TableSetupColumn("Pan/Tilt Src", ImGuiTableColumnFlags_WidthFixed,   146.0f);
        ImGui::TableSetupColumn("Strobe Src",   ImGuiTableColumnFlags_WidthFixed,   84.0f);
        ImGui::TableSetupColumn("Sens",         ImGuiTableColumnFlags_WidthFixed,   60.0f);
        ImGui::TableSetupColumn("Del",          ImGuiTableColumnFlags_WidthFixed,   34.0f);
        ImGui::TableHeadersRow();

        static constexpr DmxFixtureType kFixtureTypes[] = {
            DmxFixtureType::Dimmer1,
            DmxFixtureType::RGB3,
            DmxFixtureType::RGBW4,
            DmxFixtureType::Par6,
            DmxFixtureType::MovingHead8,
            DmxFixtureType::StrobeBar2
        };

        auto& fixtures = dmx->fixtures();
        int eraseIdx = -1;

        for (int i = 0; i < static_cast<int>(fixtures.size()); ++i) {
            DmxFixture& f = fixtures[i];
            ImGui::TableNextRow();
            ImGui::PushID(i);

            // En
            ImGui::TableSetColumnIndex(0);
            ImGui::Checkbox("##en", &f.enabled);

            // Name
            ImGui::TableSetColumnIndex(1);
            char nameBuf[64] = {};
            std::snprintf(nameBuf, sizeof(nameBuf), "%s", f.name.c_str());
            ImGui::SetNextItemWidth(-1.0f);
            if (ImGui::InputText("##name", nameBuf, sizeof(nameBuf))) {
                f.name = nameBuf;
            }

            // Type
            ImGui::TableSetColumnIndex(2);
            ImGui::SetNextItemWidth(-1.0f);
            if (ImGui::BeginCombo("##type", DmxPatcher::typeName(f.type))) {
                for (DmxFixtureType t : kFixtureTypes) {
                    const bool selected = (f.type == t);
                    if (ImGui::Selectable(DmxPatcher::typeName(t), selected)) {
                        f.type = t;
                    }
                    if (selected) ImGui::SetItemDefaultFocus();
                }
                ImGui::EndCombo();
            }

            // Ch (span)
            ImGui::TableSetColumnIndex(3);
            ImGui::SetNextItemWidth(48.0f);
            if (ImGui::DragInt("##ch", &f.startChannel, 0.2f, 1, 512)) {
                f.startChannel = std::clamp(f.startChannel, 1, 512);
            }
            const int endCh = std::min(512, f.startChannel + DmxPatcher::channelCount(f.type) - 1);
            ImGui::SameLine();
            ImGui::TextDisabled("-%d", endCh);

            // Dimmer Src
            ImGui::TableSetColumnIndex(4);
            renderModSourceCombo("##dimSrc", f.dimmerSource);

            // Hue Src
            ImGui::TableSetColumnIndex(5);
            renderModSourceCombo("##hueSrc", f.hueSource);

            // Color
            ImGui::TableSetColumnIndex(6);
            ImGui::ColorEdit3("##col", f.color, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel);

            // Pan/Tilt Src
            ImGui::TableSetColumnIndex(7);
            const float halfW = std::max(40.0f, (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f);
            ImGui::SetNextItemWidth(halfW);
            renderModSourceCombo("##panSrc", f.panSource, false);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Pan Source");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(halfW);
            renderModSourceCombo("##tiltSrc", f.tiltSource, false);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Tilt Source");

            // Strobe Src
            ImGui::TableSetColumnIndex(8);
            renderModSourceCombo("##strSrc", f.strobeSource);

            // Sens
            ImGui::TableSetColumnIndex(9);
            ImGui::SetNextItemWidth(-1.0f);
            if (ImGui::DragFloat("##sens", &f.sensitivity, 0.02f, 0.0f, 5.0f, "%.2f")) {
                f.sensitivity = std::clamp(f.sensitivity, 0.0f, 5.0f);
            }

            // Del
            ImGui::TableSetColumnIndex(10);
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.68f, 0.16f, 0.16f, 1.0f));
            if (ImGui::SmallButton("X")) {
                eraseIdx = i;
            }
            ImGui::PopStyleColor();

            ImGui::PopID();
        }

        if (eraseIdx >= 0 && eraseIdx < static_cast<int>(fixtures.size())) {
            fixtures.erase(fixtures.begin() + eraseIdx);
        }

        ImGui::EndTable();
    }

    // Live DMX512 Universe Monitor
    ImGui::Separator();
    ImGui::TextUnformatted("Live DMX512 Universe Monitor");
    ImGui::SameLine();

    static const char* kPageLabels[8] = {
        "Ch 1-64", "65-128", "129-192", "193-256",
        "257-320", "321-384", "385-448", "449-512"
    };
    m_monitorPage = std::clamp(m_monitorPage, 0, 7);
    ImGui::SetNextItemWidth(120.0f);
    if (ImGui::BeginCombo("##dmxPage", kPageLabels[m_monitorPage])) {
        for (int p = 0; p < 8; ++p) {
            const bool selected = (m_monitorPage == p);
            if (ImGui::Selectable(kPageLabels[p], selected)) {
                m_monitorPage = p;
            }
            if (selected) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }

    const uint8_t* univ = dmx->getDmxUniverse();
    constexpr int kPageCount = 64;
    float vals[kPageCount] = {};
    const int baseCh = m_monitorPage * kPageCount;
    for (int k = 0; k < kPageCount; ++k) {
        vals[k] = static_cast<float>(univ[baseCh + k]);
    }
    ImGui::PlotHistogram("##dmxBars", vals, kPageCount, 0, nullptr, 0.0f, 255.0f, ImVec2(-1.0f, 65.0f));

    ImGui::End();
}

} // namespace Fractal
