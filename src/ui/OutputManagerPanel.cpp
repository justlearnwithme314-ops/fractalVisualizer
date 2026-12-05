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
            if (!c.slices.empty()) {
                ImGui::TextColored(ImVec4(1.0f, 0.78f, 0.28f, 1.0f),
                                   "Multi-slice mode active (overrides single-quad Source/Warp)");
            }
            std::string srcLabel = c.sourceScene.empty() ? "Main Master Output" : ("Scene: " + c.sourceScene);
            if (ImGui::BeginCombo("Source", srcLabel.c_str())) {
                if (ImGui::Selectable("Main Master Output", c.sourceScene.empty())) c.sourceScene.clear();
                for (int s = 0; s < app.getSceneCount(); s++) {
                    if (const Scene* sc = app.getScene(s)) {
                        const std::string& sn = sc->getName();
                        if (ImGui::Selectable(("Scene: " + sn).c_str(), c.sourceScene == sn)) c.sourceScene = sn;
                    }
                }
                ImGui::EndCombo();
            }

            if (ImGui::SliderFloat("Render Scale", &c.renderScale, 0.25f, 1.0f, "%.2f")) {
                c.renderScale = std::clamp(c.renderScale, 0.25f, 1.0f);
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

            if (ImGui::TreeNode("Multi-Slice Projection Mapping")) {
                if (ImGui::Button("+ Add Slice")) {
                    OutputSlice sl;
                    sl.name = "Slice " + std::to_string(c.slices.size() + 1);
                    c.slices.push_back(std::move(sl));
                }
                if (!c.slices.empty()) {
                    ImGui::SameLine();
                    ImGui::TextColored(ImVec4(1.0f, 0.78f, 0.28f, 1.0f),
                                       "Multi-slice mode active (overrides single-quad Source/Warp)");
                }

                int removeSliceIdx = -1;
                for (size_t si = 0; si < c.slices.size(); si++) {
                    OutputSlice& sl = c.slices[si];
                    ImGui::PushID(static_cast<int>(si));
                    ImGui::Separator();
                    ImGui::Checkbox("##slice_en", &sl.enabled);
                    ImGui::SameLine();
                    char sbuf[64];
                    std::snprintf(sbuf, sizeof(sbuf), "%s", sl.name.c_str());
                    ImGui::SetNextItemWidth(150.0f);
                    if (ImGui::InputText("##slice_name", sbuf, sizeof(sbuf))) sl.name = sbuf;
                    ImGui::SameLine();
                    if (ImGui::Button("Remove")) removeSliceIdx = static_cast<int>(si);

                    if (ImGui::TreeNodeEx("Slice Controls###slice_ctrl", ImGuiTreeNodeFlags_DefaultOpen)) {
                        std::string slSrcLabel = sl.sourceScene.empty() ? "Main Master Output" : ("Scene: " + sl.sourceScene);
                        if (ImGui::BeginCombo("Source", slSrcLabel.c_str())) {
                            if (ImGui::Selectable("Main Master Output", sl.sourceScene.empty())) sl.sourceScene.clear();
                            for (int s = 0; s < app.getSceneCount(); s++) {
                                if (const Scene* sc = app.getScene(s)) {
                                    const std::string& sn = sc->getName();
                                    if (ImGui::Selectable(("Scene: " + sn).c_str(), sl.sourceScene == sn)) sl.sourceScene = sn;
                                }
                            }
                            ImGui::EndCombo();
                        }

                        ImGui::SliderFloat("Brightness", &sl.brightness, 0.0f, 1.5f, "%.2f");
                        ImGui::SliderFloat("Opacity", &sl.opacity, 0.0f, 1.0f, "%.2f");
                        ImGui::Checkbox("Follow Master", &sl.followMaster);
                        ImGui::SameLine();
                        ImGui::Checkbox("Flip X", &sl.flipX);
                        ImGui::SameLine();
                        ImGui::Checkbox("Flip Y", &sl.flipY);

                        if (ImGui::TreeNode("Crop")) {
                            ImGui::SliderFloat("Left X0", &sl.crop[0], 0.0f, 0.95f);
                            ImGui::SliderFloat("Right X1", &sl.crop[2], 0.05f, 1.0f);
                            ImGui::SliderFloat("Bottom Y0", &sl.crop[1], 0.0f, 0.95f);
                            ImGui::SliderFloat("Top Y1", &sl.crop[3], 0.05f, 1.0f);
                            if (ImGui::Button("Reset Crop")) {
                                sl.crop[0] = 0.0f; sl.crop[1] = 0.0f;
                                sl.crop[2] = 1.0f; sl.crop[3] = 1.0f;
                            }
                            ImGui::TreePop();
                        }

                        if (ImGui::TreeNode("4-Corner Warp")) {
                            ImGui::DragFloat2("Top Left", &sl.corners[0], 0.002f, -0.5f, 1.5f);
                            ImGui::DragFloat2("Top Right", &sl.corners[2], 0.002f, -0.5f, 1.5f);
                            ImGui::DragFloat2("Bottom Right", &sl.corners[4], 0.002f, -0.5f, 1.5f);
                            ImGui::DragFloat2("Bottom Left", &sl.corners[6], 0.002f, -0.5f, 1.5f);
                            if (ImGui::Button("Reset Warp")) {
                                sl.corners[0] = 0.0f; sl.corners[1] = 1.0f;
                                sl.corners[2] = 1.0f; sl.corners[3] = 1.0f;
                                sl.corners[4] = 1.0f; sl.corners[5] = 0.0f;
                                sl.corners[6] = 0.0f; sl.corners[7] = 0.0f;
                            }
                            ImGui::TreePop();
                        }

                        if (ImGui::TreeNode("Edge Blend")) {
                            ImGui::SliderFloat("Left", &sl.edgeBlend[0], 0.0f, 0.45f);
                            ImGui::SliderFloat("Right", &sl.edgeBlend[1], 0.0f, 0.45f);
                            ImGui::SliderFloat("Top", &sl.edgeBlend[2], 0.0f, 0.45f);
                            ImGui::SliderFloat("Bottom", &sl.edgeBlend[3], 0.0f, 0.45f);
                            ImGui::SliderFloat("Gamma", &sl.edgeGamma, 0.8f, 3.5f);
                            ImGui::TreePop();
                        }

                        ImGui::TreePop();
                    }
                    ImGui::PopID();
                }
                if (removeSliceIdx >= 0 && removeSliceIdx < static_cast<int>(c.slices.size())) {
                    c.slices.erase(c.slices.begin() + removeSliceIdx);
                }
                ImGui::TreePop();
            }

            if (ImGui::TreeNode("Blackout Masks (Block DJ / Walls)")) {
                if (ImGui::Button("+ Add Blackout Mask")) {
                    OutputMask mk;
                    mk.name = "Mask " + std::to_string(c.masks.size() + 1);
                    c.masks.push_back(std::move(mk));
                }

                int removeMaskIdx = -1;
                for (size_t mi = 0; mi < c.masks.size(); mi++) {
                    OutputMask& mk = c.masks[mi];
                    ImGui::PushID(static_cast<int>(mi));
                    ImGui::Separator();
                    ImGui::Checkbox("##mask_en", &mk.enabled);
                    ImGui::SameLine();
                    char mbuf[64];
                    std::snprintf(mbuf, sizeof(mbuf), "%s", mk.name.c_str());
                    ImGui::SetNextItemWidth(150.0f);
                    if (ImGui::InputText("##mask_name", mbuf, sizeof(mbuf))) mk.name = mbuf;
                    ImGui::SameLine();
                    if (ImGui::Button("Remove")) removeMaskIdx = static_cast<int>(mi);

                    ImGui::DragFloat2("Top Left", &mk.corners[0], 0.002f, -0.5f, 1.5f);
                    ImGui::DragFloat2("Top Right", &mk.corners[2], 0.002f, -0.5f, 1.5f);
                    ImGui::DragFloat2("Bottom Right", &mk.corners[4], 0.002f, -0.5f, 1.5f);
                    ImGui::DragFloat2("Bottom Left", &mk.corners[6], 0.002f, -0.5f, 1.5f);
                    if (ImGui::Button("Reset")) {
                        mk.corners[0] = 0.35f; mk.corners[1] = 0.65f;
                        mk.corners[2] = 0.65f; mk.corners[3] = 0.65f;
                        mk.corners[4] = 0.65f; mk.corners[5] = 0.35f;
                        mk.corners[6] = 0.35f; mk.corners[7] = 0.35f;
                    }
                    ImGui::PopID();
                }
                if (removeMaskIdx >= 0 && removeMaskIdx < static_cast<int>(c.masks.size())) {
                    c.masks.erase(c.masks.begin() + removeMaskIdx);
                }
                ImGui::TreePop();
            }
        }
        ImGui::PopID();
    }
    if (removeIdx >= 0) om->removeOutput(removeIdx, mainWin);

    ImGui::End();
}

} // namespace Fractal
