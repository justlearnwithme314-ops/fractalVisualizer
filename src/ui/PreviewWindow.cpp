// PreviewWindow.cpp - Render output preview

#include "ui/PreviewWindow.h"
#include "core/Application.h"
#include "core/Scene.h"
#include "core/StageEngine.h"
#include "modules/Module.h"

#include <imgui.h>
#include <algorithm>
#include <cstdint>

namespace Fractal {

PreviewWindow::PreviewWindow() = default;
PreviewWindow::~PreviewWindow() = default;

void PreviewWindow::render(Application& app, Module* selected) {
    if (!ImGui::Begin("Preview")) {
        ImGui::End();
        return;
    }

    ImGui::RadioButton("Selected", &m_mode, 0);
    ImGui::SameLine();
    ImGui::RadioButton("Scene / Master", &m_mode, 1);
    ImGui::SameLine();
    ImGui::RadioButton("Deck B / Next Cue", &m_mode, 2);

    uint32_t tex = 0;
    int w = 0, h = 0;
    Scene* scene = app.getCurrentScene();
    if (m_mode == 0 && selected) {
        tex = scene ? scene->getEffectiveOutput(selected) : 0;
        w = selected->getOutputWidth();
        h = selected->getOutputHeight();
    } else if (m_mode == 2 && app.getSceneCount() > 0) {
        int previewIdx = (app.getCurrentSceneIndex() + 1) % app.getSceneCount();
        if (StageEngine* se = app.getStageEngine(); se && se->deck().enabled) {
            previewIdx = std::clamp(se->deck().deckB, 0, app.getSceneCount() - 1);
        } else if (StageEngine* se = app.getStageEngine(); se && !se->cues().empty()) {
            int nextCue = (se->activeCueIndex() + 1) % int(se->cues().size());
            const std::string& sn = se->cues()[nextCue].sceneName;
            for (int i = 0; i < app.getSceneCount(); i++) {
                if (app.getScene(i) && app.getScene(i)->getName() == sn) { previewIdx = i; break; }
            }
        }
        if (Scene* nextSc = app.getScene(previewIdx)) {
            tex = nextSc->getOutputTexture();
            w = nextSc->getOutputWidth();
            h = nextSc->getOutputHeight();
        }
    } else if (m_mode == 1) {
        if (app.getFinalOutputTexture()) {
            tex = app.getFinalOutputTexture();
            w = app.getConfig().renderWidth;
            h = app.getConfig().renderHeight;
        } else if (scene) {
            tex = scene->getOutputTexture();
            w = scene->getOutputWidth();
            h = scene->getOutputHeight();
        }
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
        const char* msg = (m_mode == 0 && !selected) ? "Select a module"
                        : (m_mode == 2 ? "Render Deck B or trigger next cue to populate preview" : "No output");
        ImVec2 ts = ImGui::CalcTextSize(msg);
        ImVec2 cur = ImGui::GetCursorPos();
        ImGui::SetCursorPos(ImVec2(cur.x + (avail.x - ts.x) * 0.5f, cur.y + (avail.y - ts.y) * 0.5f));
        ImGui::TextDisabled("%s", msg);
    }

    ImGui::End();
}

} // namespace Fractal
