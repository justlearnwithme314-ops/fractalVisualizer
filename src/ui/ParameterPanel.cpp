// ParameterPanel.cpp - Module parameter editing UI (full size widgets + links)

#include "ui/ParameterPanel.h"
#include "ui/ParamWidgets.h"
#include "modules/Module.h"
#include "modules/InteractiveModules.h"

#include <imgui.h>
#include <algorithm>
#include <cstdio>

namespace Fractal {

ParameterPanel::ParameterPanel() = default;
ParameterPanel::~ParameterPanel() = default;

void ParameterPanel::render(Module* module) {
    if (!ImGui::Begin("Parameters")) {
        ImGui::End();
        return;
    }

    if (!module) {
        ImGui::TextDisabled("No module selected");
        ImGui::End();
        return;
    }

    ImGui::Text("%s", module->getName().c_str());
    if (!module->getDescription().empty()) ImGui::TextDisabled("%s", module->getDescription().c_str());
    ImGui::Separator();

    bool powered = module->isPowered();
    if (ImGui::Checkbox("Power", &powered)) module->setPowered(powered);
    if (module->getInputCount() > 0) {
        ImGui::SameLine();
        bool bypassed = module->isBypassed();
        if (ImGui::Checkbox("Bypass", &bypassed)) module->setBypassed(bypassed);
    }
    ImGui::Separator();

    auto& params = module->getParameters();
    if (params.empty()) ImGui::TextDisabled("No parameters");
    const float width = std::max(120.0f, ImGui::GetContentRegionAvail().x * 0.6f);
    for (auto& param : params) {
        if (param.hidden) continue;
        ImGui::PushID(param.name.c_str());
        if (param.disabled) ImGui::BeginDisabled();
        ParamWidgets::drawLinkButton(param);
        ImGui::SameLine();
        renderParameter(param, width);
        if (param.disabled) ImGui::EndDisabled();
        ImGui::PopID();
    }

    if (auto* formula = dynamic_cast<FormulaModule*>(module)) {
        ImGui::SeparatorText("GLSL Formula Code");
        static Module* s_lastFormulaMod = nullptr;
        static char s_codeBuf[8192] = {};
        if (s_lastFormulaMod != module) {
            s_lastFormulaMod = module;
            std::snprintf(s_codeBuf, sizeof(s_codeBuf), "%s", formula->getString("Code").c_str());
        }
        ImGui::TextDisabled("Inputs: uv, res, t, speed, paramA..C, inputImage, audioVolume/Bass/Mid/Treble/Onset");
        ImGui::InputTextMultiline("##formulaCode", s_codeBuf, sizeof(s_codeBuf),
                                  ImVec2(-1, 180), ImGuiInputTextFlags_AllowTabInput);
        if (ImGui::Button("Compile & Apply")) {
            if (auto* p = formula->getParameter("Preset")) p->intValue = 4; // Custom
            formula->compileCode(s_codeBuf);
        }
        if (!formula->getError().empty()) {
            ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.3f, 1.0f), "%s", formula->getError().c_str());
        }
    }

    if (auto* paint = dynamic_cast<PaintCanvasModule*>(module)) {
        ImGui::SeparatorText("Paint Pad (Drag to Draw)");
        ImVec2 avail = ImGui::GetContentRegionAvail();
        float w = std::max(140.0f, avail.x);
        float h = std::min(160.0f, w * 0.5625f);
        ImVec2 p0 = ImGui::GetCursorScreenPos();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(p0, ImVec2(p0.x + w, p0.y + h), IM_COL32(18, 20, 24, 255), 3.0f);
        if (uint32_t tex = paint->getOutputTexture()) {
            dl->AddImage(static_cast<ImTextureID>(static_cast<uintptr_t>(tex)),
                         p0, ImVec2(p0.x + w, p0.y + h), ImVec2(0, 1), ImVec2(1, 0));
        }
        dl->AddRect(p0, ImVec2(p0.x + w, p0.y + h), IM_COL32(90, 95, 115, 255), 3.0f);
        ImGui::InvisibleButton("##paintpad", ImVec2(w, h));
        if (ImGui::IsItemActive() && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            ImVec2 mp = ImGui::GetIO().MousePos;
            float nx = (mp.x - p0.x) / w;
            float ny = 1.0f - (mp.y - p0.y) / h;
            paint->paintAt(nx, ny, ImGui::IsItemActivated());
        }
    }

    ImGui::End();
}

void ParameterPanel::renderParameter(ModuleParameter& p, float width) {
    ParamWidgets::drawValue(p, false, width);
}

} // namespace Fractal
