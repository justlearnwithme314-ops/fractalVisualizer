// TemplatesWindow.cpp - Curated starter patches & keyboard shortcuts reference

#include "ui/TemplatesWindow.h"
#include "core/Application.h"
#include "ui/UIManager.h"

#include <imgui.h>

namespace Fractal {

struct TemplateDesc {
    const char* name;
    const char* category;
    const char* summary;
};

static const TemplateDesc kTemplates[] = {
    {"Audio Spectrum + Fractal", "Classic", "Julia set fractal layered with an audio-reactive spectrum"},
    {"Audio-Reactive Fluid", "Simulation", "GPU Navier-Stokes fluid + Bloom + Fire ColorRamp"},
    {"Reaction-Diffusion Kaleido", "Simulation", "Gray-Scott cellular Coral + Kaleidoscope + Hue Shift"},
    {"3D Audio Ribbon + Bloom", "3D Audio", "3D flowing audio ribbon rotated in space with multi-pass Bloom"},
    {"Cyberpunk Metaballs + Feedback", "3D / Feedback", "Raymarched 3D metaballs fed through zoom-rotating Feedback + Neon LUT"},
    {"3D Primitives + Plexus", "3D Geometry", "Audio-displaced Torus + 3D ProximityLines plexus + DepthTest + Bloom"},
    {"Spectrogram + Projection Warp", "VJ / Mapping", "AudioTexture waterfall + 5-point Curves + 4-corner Projection grid"}
};

void TemplatesWindow::renderTemplates(Application& app, bool& open) {
    if (open) {
        ImGui::OpenPopup("Starter Templates");
        open = false;
    }
    ImGui::SetNextWindowSize(ImVec2(540, 420), ImGuiCond_Appearing);
    if (!ImGui::BeginPopupModal("Starter Templates", nullptr, ImGuiWindowFlags_NoResize)) return;

    ImGui::TextWrapped("Start from a working audio-reactive patch (replaces current project after saving/discarding changes):");
    ImGui::Separator();

    ImGui::BeginChild("##tplList", ImVec2(0, -34));
    for (int i = 0; i < int(sizeof(kTemplates) / sizeof(kTemplates[0])); i++) {
        const auto& t = kTemplates[i];
        ImGui::PushID(i);
        ImGui::TextColored(ImVec4(0.4f, 0.85f, 1.0f, 1.0f), "[%s]", t.category);
        ImGui::SameLine();
        ImGui::Text("%s", t.name);
        ImGui::TextDisabled("  %s", t.summary);
        ImGui::SameLine(ImGui::GetContentRegionAvail().x - 75);
        if (ImGui::Button("Load", ImVec2(75, 0))) {
            app.loadTemplate(i);
            if (auto* ui = app.getUIManager()) ui->clearSelection();
            ImGui::CloseCurrentPopup();
        }
        ImGui::Separator();
        ImGui::PopID();
    }
    ImGui::EndChild();

    if (ImGui::Button("Close", ImVec2(120, 0))) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void TemplatesWindow::renderShortcuts(bool& open) {
    if (open) {
        ImGui::OpenPopup("Keyboard Shortcuts");
        open = false;
    }
    ImGui::SetNextWindowSize(ImVec2(480, 420), ImGuiCond_Appearing);
    if (!ImGui::BeginPopupModal("Keyboard Shortcuts", nullptr, ImGuiWindowFlags_NoResize)) return;

    struct ShortcutRow { const char* key; const char* action; };
    static const ShortcutRow kRows[] = {
        {"Space", "Play / Pause global BPM transport"},
        {"Tab", "Hide / Show all UI panels"},
        {"F11", "Toggle Fullscreen"},
        {"Escape", "Exit fullscreen and show UI"},
        {"Ctrl + Z", "Undo last graph edit"},
        {"Ctrl + Y / Ctrl+Shift+Z", "Redo graph edit"},
        {"Ctrl + C / Ctrl + V", "Copy / Paste selected module"},
        {"Ctrl + D", "Duplicate selected module"},
        {"Delete", "Delete selected module"},
        {"Ctrl + F", "Search & add module"},
        {"Ctrl + N", "New scene"},
        {"Ctrl + O", "Open project (.fractal)"},
        {"Ctrl + S / Ctrl+Shift+S", "Save / Save As project"},
        {"Ctrl + Shift + E", "Export PNG snapshot"},
        {"Shift + M", "Toggle Mod Matrix panel"},
        {"Shift + P", "Toggle Performance (Macros & XY Pads) panel"},
        {"Shift + U", "Toggle Undo History panel"},
        {"Shift + K", "Toggle Show Control (MIDI / Serial / Bindings)"},
        {"Shift + B", "Toggle Scenes & Hot-Load Presets"},
        {"Shift + O", "Toggle Screens & Projectors Output Manager"},
        {"Shift + I", "Toggle Audio & Video I/O Manager (incl. System Audio)"},
        {"Shift + E", "Toggle 8-Band Equalizer & Math Function Generators"},
        {"Shift + G", "Toggle Stage Control Deck (AutoPilot, Cues, Deck, Overlay, Track)"},
        {"Shift + L", "Toggle Art-Net DMX512 Lighting Fixture Patcher"},
        {"Shift + Backspace", "Global Panic Blackout (Kills ALL projectors & DMX)"},
        {"1 - 9", "Switch to Scene 1..9 (with transition)"},
        {"[ / ] or PgUp / PgDn", "Previous / Next scene"},
        {"F1 - F10", "Hot-load Quick Preset Slot 1..10"},
        {"Shift + F1 - F10", "Save current patch to Quick Preset Slot 1..10"},
        {"Right-Click (Canvas)", "Open categorized Add Module menu"},
        {"Middle-Drag / Wheel", "Pan and zoom node graph"},
        {"Right-Click (Input Pin)", "Disconnect cable"}
    };

    if (ImGui::BeginTable("##ShortcutsTable", 2, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY, ImVec2(0, -34))) {
        ImGui::TableSetupColumn("Shortcut", ImGuiTableColumnFlags_WidthFixed, 175.0f);
        ImGui::TableSetupColumn("Action", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableHeadersRow();
        for (const auto& r : kRows) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn(); ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.4f, 1.0f), "%s", r.key);
            ImGui::TableNextColumn(); ImGui::TextUnformatted(r.action);
        }
        ImGui::EndTable();
    }

    if (ImGui::Button("Close", ImVec2(120, 0))) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

} // namespace Fractal
