// PreviewWindow.cpp - Render output preview

#include "ui/PreviewWindow.h"
#include "core/Application.h"
#include "core/Scene.h"
#include "modules/Module.h"

#include <imgui.h>
#include <cstdint>

namespace Fractal {

PreviewWindow::PreviewWindow() = default;
PreviewWindow::~PreviewWindow() = default;

void PreviewWindow::render(Application& app, Module* selected) {
    if (!ImGui::Begin("Preview")) {
        ImGui::End();
        return;
    }

    if (ImGui::RadioButton("Selected module", m_showSelected)) m_showSelected = true;
    ImGui::SameLine();
    if (ImGui::RadioButton("Scene output", !m_showSelected)) m_showSelected = false;

    uint32_t tex = 0;
    int w = 0, h = 0;
    Scene* scene = app.getCurrentScene();
    if (m_showSelected && selected) {
        // Show what the module effectively outputs (bypass passes input through)
        tex = scene ? scene->getEffectiveOutput(selected) : 0;
        w = selected->getOutputWidth();
        h = selected->getOutputHeight();
    } else if (scene) {
        tex = scene->getOutputTexture();
        w = scene->getOutputWidth();
        h = scene->getOutputHeight();
    }

    ImVec2 avail = ImGui::GetContentRegionAvail();
    if (tex && w > 0 && h > 0 && avail.x > 4 && avail.y > 4) {
        const float aspect = static_cast<float>(w) / h;
        float dw = avail.x, dh = avail.x / aspect;
        if (dh > avail.y) { dh = avail.y; dw = dh * aspect; }

        ImVec2 cur = ImGui::GetCursorPos();
        ImGui::SetCursorPos(ImVec2(cur.x + (avail.x - dw) * 0.5f, cur.y + (avail.y - dh) * 0.5f));
        // GL textures are bottom-up: flip V
        ImGui::Image(static_cast<ImTextureID>(static_cast<uintptr_t>(tex)), ImVec2(dw, dh), ImVec2(0, 1), ImVec2(1, 0));
    } else {
        const char* msg = (m_showSelected && !selected) ? "Select a module" : "No output";
        ImVec2 ts = ImGui::CalcTextSize(msg);
        ImVec2 cur = ImGui::GetCursorPos();
        ImGui::SetCursorPos(ImVec2(cur.x + (avail.x - ts.x) * 0.5f, cur.y + (avail.y - ts.y) * 0.5f));
        ImGui::TextDisabled("%s", msg);
    }

    ImGui::End();
}

} // namespace Fractal
