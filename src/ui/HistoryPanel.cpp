// HistoryPanel.cpp - Interactive undo/redo history panel

#include "ui/HistoryPanel.h"
#include "core/Application.h"
#include "core/UndoHistory.h"

#include <imgui.h>

namespace Fractal {

void HistoryPanel::render(Application& app, bool& open) {
    if (!open) return;
    if (!ImGui::Begin("History", &open)) {
        ImGui::End();
        return;
    }

    UndoHistory* hist = app.getUndoHistory();
    if (!hist) { ImGui::End(); return; }

    ImGui::BeginDisabled(!hist->canUndo());
    if (ImGui::Button("Undo (Ctrl+Z)")) app.undo();
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!hist->canRedo());
    if (ImGui::Button("Redo (Ctrl+Y)")) app.redo();
    ImGui::EndDisabled();
    ImGui::Separator();

    const auto& entries = hist->getEntries();
    const int cursor = hist->getCursor();
    ImGui::BeginChild("##histlist");
    for (int i = int(entries.size()) - 1; i >= 0; i--) {
        bool active = (i == cursor);
        bool future = (i > cursor);
        if (future) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.5f, 0.5f, 0.55f, 1.0f));
        std::string label = std::to_string(i + 1) + ". " + entries[i].label + "##h" + std::to_string(i);
        if (ImGui::Selectable(label.c_str(), active)) {
            app.jumpToUndo(i);
        }
        if (future) ImGui::PopStyleColor();
    }
    ImGui::EndChild();

    ImGui::End();
}

} // namespace Fractal
