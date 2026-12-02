// OutputManagerPanel.cpp - Multi-screen & multi-projector output UI

#include "ui/OutputManagerPanel.h"
#include "core/Application.h"
#include "core/OutputWindowManager.h"
#include "core/Scene.h"
#include "core/Window.h"

#include <imgui.h>
#include <algorithm>
#include <cstdio>
#include <string>

namespace Fractal {

void OutputManagerPanel::render(Application& app, bool& open) {
    if (!open) return;
    if (!ImGui::Begin("Screens & Projectors", &open)) {
        ImGui::End();
        return;
    }

    OutputWindowManager* om = app.getOutputManager();
    GLFWwindow* mainWin = app.getWindow() ? app.getWindow()->getHandle() : nullptr;
    if (!om) { ImGui::End(); return; }

    auto monitors = om->enumerateMonitors();
    ImGui::Text("Detected Displays / Projectors: %d", static_cast<int>(monitors.size()));
    for (const auto& m : monitors) {
        ImGui::BulletText("[%d] %s  (%dx%d @ %dHz)%s",
                          m.index, m.name.c_str(), m.width, m.height, m.refreshRate,
                          m.isPrimary ? " [Primary]" : "");
    }

    ImGui::Separator();
    if (ImGui::Button("+ Add Output")) {
        OutputScreenConfig cfg;
        cfg.name = "Projector " + std::to_string(om->getOutputCount() + 1);
        cfg.monitorIndex = monitors.size() > 1 ? 1 : -1;
        om->addOutput(cfg);
    }
    ImGui::SameLine();
    if (ImGui::Button("2-Projector Span Setup")) {
        om->setupDualProjectorSpan(mainWin);
    }
    ImGui::SameLine();
    if (ImGui::Button("Identify Outputs")) {
        om->triggerIdentify(3.0f);
    }
    ImGui::SameLine();
    if (ImGui::Button("Close All")) {
        om->closeAll(mainWin);
    }

    ImGui::Separator();
    int removeIdx = -1;
    for (int i = 0; i < om->getOutputCount(); i++) {
        OutputScreenConfig& c = om->getConfig(i);
        const bool isOpen = om->isOpen(i);
        ImGui::PushID(i);
        std::string hdr = c.name + (isOpen ? " [LIVE]" : " [Closed]") + "###out" + std::to_string(i);
        if (ImGui::CollapsingHeader(hdr.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
            if (isOpen) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.58f, 0.25f, 1.0f));
            if (ImGui::Button(isOpen ? "Close Output" : "Open Output", ImVec2(115, 0))) {
                if (isOpen) om->closeOutput(i, mainWin);
                else om->openOutput(i, mainWin);
            }
            if (isOpen) ImGui::PopStyleColor();
            ImGui::SameLine();
            if (ImGui::Button("Remove")) removeIdx = i;

            char nbuf[64];
            std::snprintf(nbuf, sizeof(nbuf), "%s", c.name.c_str());
            if (ImGui::InputText("Name", nbuf, sizeof(nbuf))) c.name = nbuf;

            // Target display selector
            std::string monLabel = (c.monitorIndex < 0 || c.monitorIndex >= int(monitors.size()))
                ? "Windowed"
                : ("Monitor " + std::to_string(c.monitorIndex) + ": " + monitors[c.monitorIndex].name);
            if (ImGui::BeginCombo("Display", monLabel.c_str())) {
                if (ImGui::Selectable("Windowed", c.monitorIndex < 0)) {
                    c.monitorIndex = -1;
                    if (isOpen) om->openOutput(i, mainWin);
                }
                for (const auto& m : monitors) {
                    std::string ml = "Monitor " + std::to_string(m.index) + ": " + m.name +
                                     " (" + std::to_string(m.width) + "x" + std::to_string(m.height) + ")";
                    if (ImGui::Selectable(ml.c_str(), c.monitorIndex == m.index)) {
                        c.monitorIndex = m.index;
                        if (isOpen) om->openOutput(i, mainWin);
                    }
                }
                ImGui::EndCombo();
            }

            // Source routing
            std::string srcLabel = c.sourceScene.empty() ? "Main Master Output" : ("Scene: " + c.sourceScene);
            if (ImGui::BeginCombo("Source", srcLabel.c_str())) {
                if (ImGui::Selectable("Main Master Output", c.sourceScene.empty())) c.sourceScene.clear();
                for (int s = 0; s < app.getSceneCount(); s++) {
                    const std::string& sn = app.getScene(s)->getName();
                    if (ImGui::Selectable(("Scene: " + sn).c_str(), c.sourceScene == sn)) c.sourceScene = sn;
                }
                ImGui::EndCombo();
            }

            ImGui::SliderFloat("Brightness", &c.brightness, 0.0f, 1.5f, "%.2f");
            ImGui::Checkbox("Mute", &c.muted); ImGui::SameLine();
            ImGui::Checkbox("Follow Master (BLK/Dim/Strobe)", &c.followMaster);
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("When Source is a Scene, apply Master Blackout, Dimmer, and Strobe to this output");
            }
            ImGui::Checkbox("Flip X", &c.flipX); ImGui::SameLine();
            ImGui::Checkbox("Flip Y", &c.flipY); ImGui::SameLine();
            ImGui::Checkbox("Test Grid", &c.testGrid);

            if (ImGui::TreeNode("Spanning Crop (UV)")) {
                ImGui::SliderFloat("Left X0", &c.crop[0], 0.0f, 0.95f);
                ImGui::SliderFloat("Right X1", &c.crop[2], 0.05f, 1.0f);
                ImGui::SliderFloat("Bottom Y0", &c.crop[1], 0.0f, 0.95f);
                ImGui::SliderFloat("Top Y1", &c.crop[3], 0.05f, 1.0f);
                if (ImGui::Button("Reset Crop")) { c.crop[0]=0; c.crop[1]=0; c.crop[2]=1; c.crop[3]=1; }
                ImGui::TreePop();
            }

            if (ImGui::TreeNode("4-Corner Keystone Warp")) {
                ImGui::DragFloat2("Top Left", &c.corners[0], 0.002f, -0.5f, 1.5f);
                ImGui::DragFloat2("Top Right", &c.corners[2], 0.002f, -0.5f, 1.5f);
                ImGui::DragFloat2("Bottom Right", &c.corners[4], 0.002f, -0.5f, 1.5f);
                ImGui::DragFloat2("Bottom Left", &c.corners[6], 0.002f, -0.5f, 1.5f);
                if (ImGui::Button("Reset Keystone")) {
                    c.corners[0]=0; c.corners[1]=1; c.corners[2]=1; c.corners[3]=1;
                    c.corners[4]=1; c.corners[5]=0; c.corners[6]=0; c.corners[7]=0;
                }
                ImGui::TreePop();
            }

            if (ImGui::TreeNode("Edge Blending")) {
                ImGui::SliderFloat("Left", &c.edgeBlend[0], 0.0f, 0.45f);
                ImGui::SliderFloat("Right", &c.edgeBlend[1], 0.0f, 0.45f);
                ImGui::SliderFloat("Top", &c.edgeBlend[2], 0.0f, 0.45f);
                ImGui::SliderFloat("Bottom", &c.edgeBlend[3], 0.0f, 0.45f);
                ImGui::SliderFloat("Gamma", &c.edgeGamma, 0.8f, 3.5f);
                ImGui::TreePop();
            }
        }
        ImGui::PopID();
    }
    if (removeIdx >= 0) om->removeOutput(removeIdx, mainWin);

    ImGui::End();
}

} // namespace Fractal
