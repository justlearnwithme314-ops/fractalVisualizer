// SceneEditor.cpp - Module graph visual editor

#include "ui/SceneEditor.h"
#include "ui/ParamWidgets.h"
#include "core/Application.h"
#include "core/ModuleFactory.h"
#include "core/ModuleGraph.h"
#include "core/Scene.h"
#include "core/StageEngine.h"
#include "modules/Module.h"
#include "modules/InteractiveModules.h"

#include <imgui.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <unordered_map>

namespace Fractal {

SceneEditor::SceneEditor() = default;
SceneEditor::~SceneEditor() = default;

static std::string toLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

static ImU32 categoryColor(ModuleCategory cat) {
    switch (cat) {
        case ModuleCategory::Generator: return IM_COL32(55, 100, 65, 255);
        case ModuleCategory::Effect:    return IM_COL32(60, 70, 120, 255);
        case ModuleCategory::Layer:     return IM_COL32(115, 75, 45, 255);
        case ModuleCategory::Geometry:  return IM_COL32(50, 100, 110, 255);
        case ModuleCategory::Transform: return IM_COL32(95, 95, 50, 255);
        case ModuleCategory::Media:     return IM_COL32(110, 55, 95, 255);
        case ModuleCategory::Color:     return IM_COL32(110, 50, 50, 255);
        default:                        return IM_COL32(75, 75, 90, 255);
    }
}

// Rows a parameter takes in a node body (colors show R/G/B/A, points X/Y)
static int paramRows(const ModuleParameter& p) {
    if (p.hidden) return 0;
    if (p.type == ParameterType::Color) return 4;
    if (p.type == ParameterType::Point2D) return 2;
    return 1;
}

static int visibleParamCount(const Module* m) {
    int n = 0;
    for (const auto& p : m->getParameters()) n += paramRows(p);
    return n;
}

// Pins shown: all, or for growing modules the used ones plus one free pin
static int visiblePins(const Module* m, const ModuleGraph* g) {
    if (!m->hasDynamicInputs()) return m->getInputCount();
    int used = 0;
    for (const auto& c : g->getConnections())
        if (c.target == m) used = std::max(used, c.targetInputIndex + 1);
    return std::min(m->getInputCount(), used + 1);
}

float SceneEditor::nodeHeight(const Module* m, int pins) const {
    const float row = m_frameH + 2.0f * m_zoom;
    const float header = m_frameH + 6.0f * m_zoom;
    float h = header + 6.0f * m_zoom;
    if (!m->editorCollapsed) h += visibleParamCount(m) * row;
    float pinsH = header * 0.5f + pins * m_frameH * 0.9f + 6.0f * m_zoom;
    return std::max(h, pinsH);
}

// ---------------------------------------------------------------------------

void SceneEditor::render(Application& app, Module*& selected) {
    if (!ImGui::Begin("Scene Editor")) {
        ImGui::End();
        return;
    }

    Scene* scene = app.getCurrentScene();
    if (!scene) {
        ImGui::TextDisabled("No scene");
        ImGui::End();
        return;
    }

    const bool locked = app.getStageEngine() && app.getStageEngine()->isStageLocked();
    if (locked) ImGui::BeginDisabled();
    if (ImGui::Button("+ Add Module")) {
        m_addPos[0] = (-m_scrollX + 40.0f) / m_zoom;
        m_addPos[1] = (-m_scrollY + 40.0f) / m_zoom;
        m_openAddMenu = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("Search...")) m_openSearch = true;
    ImGui::SameLine();
    if (ImGui::Button("Auto Layout")) { app.pushUndo("Auto Layout"); autoLayout(app); }
    if (locked) ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Reset View")) { m_scrollX = 20; m_scrollY = 20; m_zoom = 1.0f; }
    ImGui::SameLine();
    ImGui::Checkbox("Minimap", &m_showMinimap);
    ImGui::SameLine();
    ImGui::Checkbox("Snap", &m_gridSnap);
    ImGui::SameLine();
    bool enabled = scene->isEnabled();
    if (ImGui::Checkbox("Scene On", &enabled)) scene->setEnabled(enabled);
    ImGui::SameLine();
    if (locked) ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "[STAGE LOCKED - Edit Blocked]");
    else ImGui::TextDisabled("right-click: add module | drag pins to connect");

    if (locked) m_openAddMenu = false;
    if (m_openAddMenu) {
        ImGui::OpenPopup("##AddModuleMenu");
        m_openAddMenu = false;
    }
    if (ImGui::BeginPopup("##AddModuleMenu")) {
        renderAddMenuContents(app, selected);
        ImGui::EndPopup();
    }
    renderSearchPopup(app, selected);
    renderGraphView(app, selected);

    ImGui::End();
}

Module* SceneEditor::addAt(Application& app, const ModuleRegistryEntry& e, Module*& selected) {
    app.pushUndo("Add " + e.name);
    // Effects/layers added while something is selected get it as input 1
    Module* m = app.addModule(e, selected, m_addPos);
    if (m) selected = m;
    return m;
}

// The Add Module menu: built-in groups, ISF library folders, scene items
void SceneEditor::renderAddMenuContents(Application& app, Module*& selected) {
    const auto& reg = app.getModuleRegistry();

    for (const auto& menu : ModuleFactory::builtinMenus()) {
        if (ImGui::BeginMenu(menu.c_str())) {
            for (const auto& e : reg) {
                if (!e.builtin || e.category != menu) continue;
                if (ImGui::MenuItem(e.name.c_str())) addAt(app, e, selected);
                if (!e.description.empty() && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", e.description.c_str());
            }
            ImGui::EndMenu();
        }
    }
    ImGui::Separator();

    std::set<std::string> folders;
    for (const auto& e : reg) if (!e.builtin) folders.insert(e.category);
    for (const auto& folder : folders) {
        if (ImGui::BeginMenu(folder.c_str())) {
            for (const auto& e : reg) {
                if (e.builtin || e.category != folder) continue;
                if (ImGui::MenuItem(e.name.c_str())) addAt(app, e, selected);
                if (!e.description.empty() && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", e.description.c_str());
            }
            ImGui::EndMenu();
        }
    }
    if (folders.empty()) ImGui::TextDisabled("(no ISF library found in Modules/)");
    ImGui::Separator();

    if (ImGui::BeginMenu("Scenes")) {
        bool any = false;
        for (int i = 0; i < app.getSceneCount(); i++) {
            Scene* s = app.getScene(i);
            if (s == app.getCurrentScene()) continue;
            any = true;
            std::string label = s->getName() + "##sc" + std::to_string(i);
            if (ImGui::MenuItem(label.c_str())) {
                if (Module* m = app.addSceneModule(s->getName(), m_addPos)) selected = m;
            }
        }
        if (!any) ImGui::TextDisabled("(no other scenes)");
        ImGui::EndMenu();
    }
    if (ImGui::MenuItem("SceneInput")) {
        ModuleRegistryEntry e;
        e.name = "SceneInput";
        e.typeId = "SceneInput";
        if (Module* m = app.addModule(e, nullptr, m_addPos)) selected = m;
    }
    if (ImGui::MenuItem("Search...")) m_openSearch = true;
    if (ImGui::MenuItem("Paste", "Ctrl+V", false, app.hasClipboard())) {
        if (Module* m = app.pasteModule(m_addPos)) selected = m;
    }
}

void SceneEditor::renderSearchPopup(Application& app, Module*& selected) {
    if (m_openSearch) {
        ImGui::OpenPopup("Search Modules");
        m_openSearch = false;
        m_focusSearch = true;
    }
    ImGui::SetNextWindowSize(ImVec2(380, 460), ImGuiCond_Appearing);
    if (!ImGui::BeginPopup("Search Modules")) return;

    if (m_focusSearch) { ImGui::SetKeyboardFocusHere(); m_focusSearch = false; }
    char buf[256];
    std::snprintf(buf, sizeof(buf), "%s", m_searchFilter.c_str());
    ImGui::SetNextItemWidth(-1);
    bool enter = ImGui::InputTextWithHint("##search", "Type to search all modules...", buf, sizeof(buf),
                                          ImGuiInputTextFlags_EnterReturnsTrue);
    m_searchFilter = buf;
    ImGui::Separator();

    const std::string f = toLower(m_searchFilter);
    const ModuleRegistryEntry* first = nullptr;
    ImGui::BeginChild("##results");
    for (const auto& e : app.getModuleRegistry()) {
        if (!f.empty() && toLower(e.name).find(f) == std::string::npos &&
            toLower(e.category).find(f) == std::string::npos) continue;
        if (!first) first = &e;
        std::string label = e.name + "##" + e.category + e.path;
        if (ImGui::Selectable(label.c_str())) {
            addAt(app, e, selected);
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine(240);
        ImGui::TextDisabled("%s", e.category.c_str());
    }
    ImGui::EndChild();
    if (enter && first) {
        addAt(app, *first, selected);
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void SceneEditor::autoLayout(Application& app) {
    Scene* scene = app.getCurrentScene();
    if (!scene) return;
    ModuleGraph* graph = scene->getModuleGraph();

    std::unordered_map<Module*, int> depth;
    for (Module* m : graph->getRenderOrder()) {
        int d = 0;
        for (Module* in : graph->getInputModules(m)) d = std::max(d, depth[in] + 1);
        depth[m] = d;
    }
    std::map<int, float> colY;
    for (Module* m : graph->getRenderOrder()) {
        int col = depth[m];
        m->editorX = col * 260.0f;
        m->editorY = colY[col];
        colY[col] += nodeHeight(m, visiblePins(m, graph)) / m_zoom + 30.0f;
    }
}

// ---------------------------------------------------------------------------

void SceneEditor::renderGraphView(Application& app, Module*& selected) {
    Scene* scene = app.getCurrentScene();
    ModuleGraph* graph = scene->getModuleGraph();
    const bool locked = app.getStageEngine() && app.getStageEngine()->isStageLocked();

    ImGui::BeginChild("GraphView", ImVec2(0, 0), ImGuiChildFlags_Borders,
                      ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoMove);
    ImGui::SetWindowFontScale(m_zoom);
    m_frameH = ImGui::GetFrameHeight();
    ImGuiIO& io = ImGui::GetIO();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 canvasPos = ImGui::GetCursorScreenPos();
    ImVec2 canvasSize = ImGui::GetContentRegionAvail();
    canvasSize.x = std::max(canvasSize.x, 50.0f);
    canvasSize.y = std::max(canvasSize.y, 50.0f);
    const ImVec2 canvasEnd(canvasPos.x + canvasSize.x, canvasPos.y + canvasSize.y);

    m_mouseEditor[0] = (io.MousePos.x - canvasPos.x - m_scrollX) / m_zoom;
    m_mouseEditor[1] = (io.MousePos.y - canvasPos.y - m_scrollY) / m_zoom;

    dl->AddRectFilled(canvasPos, canvasEnd, IM_COL32(22, 22, 26, 255));
    dl->PushClipRect(canvasPos, canvasEnd, true);
    const float grid = 32.0f * m_zoom;
    for (float x = std::fmod(m_scrollX, grid); x < canvasSize.x; x += grid)
        dl->AddLine(ImVec2(canvasPos.x + x, canvasPos.y), ImVec2(canvasPos.x + x, canvasEnd.y), IM_COL32(34, 34, 42, 255));
    for (float y = std::fmod(m_scrollY, grid); y < canvasSize.y; y += grid)
        dl->AddLine(ImVec2(canvasPos.x, canvasPos.y + y), ImVec2(canvasEnd.x, canvasPos.y + y), IM_COL32(34, 34, 42, 255));

    // Background: pan with middle or left drag, zoom with the wheel, right-click = add menu
    ImGui::SetCursorScreenPos(canvasPos);
    ImGui::SetNextItemAllowOverlap();
    ImGui::InvisibleButton("##canvas", canvasSize,
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonMiddle | ImGuiButtonFlags_MouseButtonRight);
    const bool canvasHovered = ImGui::IsItemHovered();
    if (ImGui::IsItemActive() && (ImGui::IsMouseDragging(ImGuiMouseButton_Middle) || ImGui::IsMouseDragging(ImGuiMouseButton_Left))) {
        m_scrollX += io.MouseDelta.x;
        m_scrollY += io.MouseDelta.y;
    }
    if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) selected = nullptr;
    if (!locked && ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
        m_addPos[0] = m_mouseEditor[0];
        m_addPos[1] = m_mouseEditor[1];
        ImGui::OpenPopup("##canvasmenu");
    }
    if (canvasHovered && io.MouseWheel != 0.0f) {
        // Zoom around the mouse
        float old = m_zoom;
        m_zoom = std::clamp(m_zoom * (1.0f + io.MouseWheel * 0.1f), 0.4f, 2.0f);
        float mx = io.MousePos.x - canvasPos.x, my = io.MousePos.y - canvasPos.y;
        m_scrollX = mx - (mx - m_scrollX) * (m_zoom / old);
        m_scrollY = my - (my - m_scrollY) * (m_zoom / old);
    }
    if (ImGui::BeginPopup("##canvasmenu")) {
        ImGui::SetWindowFontScale(1.0f);
        renderAddMenuContents(app, selected);
        ImGui::EndPopup();
    }

    const auto& modules = graph->getModules();
    const float nodeW = 240.0f * m_zoom;
    const float pinR = 5.5f * m_zoom;
    const float headerH = m_frameH + 6.0f * m_zoom;

    auto nodeMin = [&](const Module* m) {
        return ImVec2(canvasPos.x + m_scrollX + m->editorX * m_zoom, canvasPos.y + m_scrollY + m->editorY * m_zoom);
    };
    auto inputPin = [&](const Module* m, int i) {
        ImVec2 p = nodeMin(m);
        return ImVec2(p.x, p.y + headerH * 0.5f + i * m_frameH * 0.9f);
    };
    auto outputPin = [&](const Module* m) {
        ImVec2 p = nodeMin(m);
        return ImVec2(p.x + nodeW, p.y + headerH * 0.5f);
    };

    // Connections underneath the nodes
    for (const auto& c : graph->getConnections()) {
        ImVec2 a = outputPin(c.source);
        ImVec2 b = inputPin(c.target, c.targetInputIndex);
        float dx = std::max(40.0f * m_zoom, std::fabs(b.x - a.x) * 0.5f);
        ImU32 col = (c.source == selected || c.target == selected) ? IM_COL32(255, 200, 90, 255) : IM_COL32(150, 150, 200, 210);
        dl->AddBezierCubic(a, ImVec2(a.x + dx, a.y), ImVec2(b.x - dx, b.y), b, col, 2.0f * m_zoom);
    }

    Module* hoveredInputModule = nullptr;
    int hoveredInputIndex = -1;
    Module* toDelete = nullptr;

    for (size_t idx = 0; idx < modules.size(); idx++) {
        Module* mod = modules[idx].get();
        ImGui::PushID(mod);
        const ImVec2 p0 = nodeMin(mod);
        const int pins = visiblePins(mod, graph);
        const float h = nodeHeight(mod, pins);
        const ImVec2 p1(p0.x + nodeW, p0.y + h);
        const bool visible = p1.x >= canvasPos.x - 50 && p0.x <= canvasEnd.x + 50 &&
                             p1.y >= canvasPos.y - 50 && p0.y <= canvasEnd.y + 50;

        // Body + header (Comment nodes render as tinted sticky notes)
        CommentModule* comment = dynamic_cast<CommentModule*>(mod);
        ImU32 bodyCol = IM_COL32(38, 38, 46, 245);
        ImU32 hcol = mod->isPowered() ? categoryColor(mod->getCategory()) : IM_COL32(55, 55, 55, 255);
        if (comment) {
            if (auto* cp = comment->getParameter("Color")) {
                uint8_t r = uint8_t(std::clamp(cp->colorValue[0], 0.0f, 1.0f) * 255.0f);
                uint8_t g = uint8_t(std::clamp(cp->colorValue[1], 0.0f, 1.0f) * 255.0f);
                uint8_t b = uint8_t(std::clamp(cp->colorValue[2], 0.0f, 1.0f) * 255.0f);
                hcol = IM_COL32(r, g, b, 235);
                bodyCol = IM_COL32(uint8_t(r * 0.35f), uint8_t(g * 0.35f), uint8_t(b * 0.35f), 220);
            }
        }
        dl->AddRectFilled(p0, p1, bodyCol, 5.0f * m_zoom);
        dl->AddRectFilled(p0, ImVec2(p1.x, p0.y + headerH), hcol, 5.0f * m_zoom, ImDrawFlags_RoundCornersTop);
        ImU32 border = (mod == selected) ? IM_COL32(255, 200, 90, 255) : IM_COL32(90, 90, 120, 255);
        dl->AddRect(p0, p1, border, 5.0f * m_zoom, 0, mod == selected ? 2.0f : 1.0f);

        // Header drag handle (submitted first; buttons on top of it)
        ImGui::SetCursorScreenPos(p0);
        ImGui::SetNextItemAllowOverlap();
        ImGui::InvisibleButton("##header", ImVec2(nodeW, headerH), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
        if (ImGui::IsItemActivated()) {
            selected = mod;
            m_draggingNode = mod;
        }
        if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
            mod->editorX += io.MouseDelta.x / m_zoom;
            mod->editorY += io.MouseDelta.y / m_zoom;
        }
        if (m_draggingNode == mod && ImGui::IsItemDeactivated()) {
            if (m_gridSnap) {
                mod->editorX = std::round(mod->editorX / 20.0f) * 20.0f;
                mod->editorY = std::round(mod->editorY / 20.0f) * 20.0f;
            }
            app.pushUndo("Move " + mod->getName());
            m_draggingNode = nullptr;
        }
        if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) mod->editorCollapsed = !mod->editorCollapsed;
        if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
            selected = mod;
            ImGui::OpenPopup("##nodemenu");
        }

        // Title
        std::string title = comment && !comment->getString("Title").empty() ? comment->getString("Title") : mod->getName();
        ImGui::PushClipRect(p0, ImVec2(p1.x - 3.4f * m_frameH, p0.y + headerH), true);
        dl->AddText(ImVec2(p0.x + 8 * m_zoom, p0.y + (headerH - ImGui::GetFontSize()) * 0.5f),
                    mod->isPowered() ? IM_COL32(240, 240, 250, 255) : IM_COL32(150, 150, 150, 255), title.c_str());
        ImGui::PopClipRect();

        // Header buttons: collapse, bypass, power
        const float bs = m_frameH * 0.95f;
        float bx = p1.x - 3.0f * (bs + 2 * m_zoom) - 4 * m_zoom;
        const float by = p0.y + (headerH - bs) * 0.5f;
        auto headerToggle = [&](const char* id, const char* txt, bool on, ImU32 onCol, const char* tip) {
            ImGui::SetCursorScreenPos(ImVec2(bx, by));
            ImGui::PushStyleColor(ImGuiCol_Button, on ? ImGui::ColorConvertU32ToFloat4(onCol) : ImVec4(0.15f, 0.15f, 0.18f, 1));
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, 0));
            bool clicked = ImGui::Button((std::string(txt) + id).c_str(), ImVec2(bs, bs));
            ImGui::PopStyleVar();
            ImGui::PopStyleColor();
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tip);
            bx += bs + 2 * m_zoom;
            return clicked;
        };
        if (headerToggle("##col", mod->editorCollapsed ? ">" : "v", false, 0, "Collapse / expand"))
            mod->editorCollapsed = !mod->editorCollapsed;
        if (mod->getInputCount() > 0) {
            if (headerToggle("##byp", "B", mod->isBypassed(), IM_COL32(200, 140, 30, 255), "Bypass (pass input 1 through)"))
                mod->setBypassed(!mod->isBypassed());
        } else {
            bx += bs + 2 * m_zoom;
        }
        if (headerToggle("##pow", "P", mod->isPowered(), IM_COL32(60, 160, 70, 255), "Power"))
            mod->setPowered(!mod->isPowered());

        // Parameters inside the node
        if (!mod->editorCollapsed && visible) {
            const float pad = 8.0f * m_zoom;
            const float labelW = nodeW * 0.42f;
            const float linkW = m_frameH;
            const float valueW = nodeW - labelW - linkW - pad * 2 - 4 * m_zoom;
            float y = p0.y + headerH + 3.0f * m_zoom;
            auto rowLabel = [&](float yy, const std::string& text, bool dim) {
                ImGui::PushClipRect(ImVec2(p0.x + pad, yy), ImVec2(p0.x + pad + labelW - 4 * m_zoom, yy + m_frameH), true);
                dl->AddText(ImVec2(p0.x + pad, yy + (m_frameH - ImGui::GetFontSize()) * 0.5f),
                            dim ? IM_COL32(120, 120, 130, 255) : IM_COL32(205, 205, 220, 255), text.c_str());
                ImGui::PopClipRect();
            };
            for (auto& p : mod->getParameters()) {
                if (p.hidden) continue;
                ImGui::PushID(p.name.c_str());
                const std::string& label = p.displayName();
                if (p.disabled) ImGui::BeginDisabled();
                if (p.type == ParameterType::Color || p.type == ParameterType::Point2D) {
                    // One row per component ("Key Color R", "Center X"...)
                    const bool color = p.type == ParameterType::Color;
                    const char* suffix[4] = {" R", " G", " B", " A"};
                    const char* axis[2] = {" X", " Y"};
                    for (int k = 0; k < (color ? 4 : 2); k++) {
                        ImGui::PushID(k);
                        rowLabel(y, label + (color ? suffix[k] : axis[k]), p.disabled);
                        ImGui::SetCursorScreenPos(ImVec2(p0.x + pad + labelW, y));
                        ImGui::SetNextItemWidth(valueW);
                        float* v = color ? &p.colorValue[k] : &p.pointValue[k];
                        float lo = color ? 0.0f : p.pointMin[k], hi = color ? 1.0f : p.pointMax[k];
                        if (ImGui::DragFloat("##c", v, std::max(0.001f, (hi - lo) / 200.0f), lo, hi, "%.3f")) selected = mod;
                        if (ImGui::IsItemActivated()) selected = mod;
                        ImGui::PopID();
                        y += m_frameH + 2.0f * m_zoom;
                    }
                } else {
                    rowLabel(y, label, p.disabled);
                    ImGui::SetCursorScreenPos(ImVec2(p0.x + pad + labelW, y));
                    if (ParamWidgets::drawValue(p, true, valueW)) selected = mod;
                    if (ImGui::IsItemActivated()) selected = mod;
                    ImGui::SetCursorScreenPos(ImVec2(p1.x - pad - linkW + 4 * m_zoom, y));
                    ParamWidgets::drawLinkButton(p);
                    y += m_frameH + 2.0f * m_zoom;
                }
                if (p.disabled) ImGui::EndDisabled();
                ImGui::PopID();
            }
        }

        // Node context menu
        if (ImGui::BeginPopup("##nodemenu")) {
            ImGui::SetWindowFontScale(1.0f);
            bool powered = mod->isPowered();
            if (ImGui::MenuItem("Power", nullptr, &powered)) mod->setPowered(powered);
            bool bypassed = mod->isBypassed();
            if (ImGui::MenuItem("Bypass", nullptr, &bypassed, mod->getInputCount() > 0)) mod->setBypassed(bypassed);
            if (ImGui::MenuItem("Collapse", nullptr, mod->editorCollapsed)) mod->editorCollapsed = !mod->editorCollapsed;
            if (ImGui::MenuItem("Disconnect All", nullptr, false, !locked)) { app.pushUndo("Disconnect All"); graph->disconnectAll(mod); }
            ImGui::Separator();
            if (ImGui::MenuItem("Copy", "Ctrl+C")) app.copyModule(mod);
            if (ImGui::MenuItem("Duplicate", "Ctrl+D", false, !locked)) { app.pushUndo("Duplicate"); app.copyModule(mod); if (Module* m = app.pasteModule()) selected = m; }
            if (ImGui::MenuItem("Delete", "Del", false, !locked && mod->getTypeName() != "Output")) toDelete = mod;
            ImGui::EndPopup();
        }

        // Input pins
        for (int i = 0; i < pins; i++) {
            ImVec2 c = inputPin(mod, i);
            ImGui::SetCursorScreenPos(ImVec2(c.x - pinR * 1.6f, c.y - pinR * 1.6f));
            ImGui::PushID(i);
            ImGui::InvisibleButton("##in", ImVec2(pinR * 3.2f, pinR * 3.2f), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
            bool hov = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
            if (hov) { hoveredInputModule = mod; hoveredInputIndex = i; }
            if (!locked && ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
                app.pushUndo("Disconnect");
                graph->disconnect(mod, i);
            }
            Module* src = graph->getInputSource(mod, i);
            if (hov && !m_dragSource) {
                ImGui::SetTooltip("%s: %s\n(right-click to disconnect)", mod->getInputName(i).c_str(),
                                  src ? src->getName().c_str() : "not connected");
            }
            ImGui::PopID();
            dl->AddCircleFilled(c, pinR, hov ? IM_COL32(255, 220, 120, 255) : (src ? IM_COL32(150, 150, 225, 255) : IM_COL32(70, 70, 90, 255)));
            dl->AddCircle(c, pinR, IM_COL32(210, 210, 235, 255));
        }

        // Output pin (drag source) - hidden for Output and Comment nodes
        if (!comment && mod->getTypeName() != "Output") {
            ImVec2 c = outputPin(mod);
            ImGui::SetCursorScreenPos(ImVec2(c.x - pinR * 1.6f, c.y - pinR * 1.6f));
            ImGui::InvisibleButton("##out", ImVec2(pinR * 3.2f, pinR * 3.2f));
            if (!locked && ImGui::IsItemActivated()) m_dragSource = mod;
            bool hov = ImGui::IsItemHovered();
            if (hov && !m_dragSource) ImGui::SetTooltip("Drag onto an input to connect");
            dl->AddCircleFilled(c, pinR, hov ? IM_COL32(255, 220, 120, 255) : IM_COL32(205, 205, 240, 255));
        }

        // Clicking anywhere on the node selects it
        if (ImGui::IsMouseHoveringRect(p0, p1) && ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
            ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem))
            selected = mod;

        ImGui::PopID();
    }

    // Drag-to-connect
    if (m_dragSource) {
        ImVec2 a = outputPin(m_dragSource);
        ImVec2 b = io.MousePos;
        float dx = std::max(40.0f * m_zoom, std::fabs(b.x - a.x) * 0.5f);
        dl->AddBezierCubic(a, ImVec2(a.x + dx, a.y), ImVec2(b.x - dx, b.y), b, IM_COL32(255, 220, 120, 255), 2.0f * m_zoom);
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            if (hoveredInputModule && hoveredInputModule != m_dragSource) {
                app.pushUndo("Connect");
                graph->connect(m_dragSource, hoveredInputModule, hoveredInputIndex);
            }
            m_dragSource = nullptr;
        }
    }

    // Minimap in bottom-right corner of the canvas
    if (m_showMinimap && !modules.empty() && canvasSize.x > 260.0f && canvasSize.y > 180.0f) {
        const float mw = 176.0f, mh = 112.0f, pad = 10.0f;
        ImVec2 mp0(canvasEnd.x - mw - pad, canvasEnd.y - mh - pad);
        ImVec2 mp1(mp0.x + mw, mp0.y + mh);
        dl->AddRectFilled(mp0, mp1, IM_COL32(14, 15, 20, 220), 4.0f);
        dl->AddRect(mp0, mp1, IM_COL32(85, 90, 115, 220), 4.0f);

        float minX = 1e9f, minY = 1e9f, maxX = -1e9f, maxY = -1e9f;
        for (const auto& mPtr : modules) {
            const Module* m = mPtr.get();
            float nh = nodeHeight(m, visiblePins(m, graph)) / m_zoom;
            minX = std::min(minX, m->editorX);
            minY = std::min(minY, m->editorY);
            maxX = std::max(maxX, m->editorX + 240.0f);
            maxY = std::max(maxY, m->editorY + nh);
        }
        float vx0 = -m_scrollX / m_zoom, vy0 = -m_scrollY / m_zoom;
        float vx1 = (canvasSize.x - m_scrollX) / m_zoom, vy1 = (canvasSize.y - m_scrollY) / m_zoom;
        minX = std::min(minX, vx0) - 80.0f; minY = std::min(minY, vy0) - 80.0f;
        maxX = std::max(maxX, vx1) + 80.0f; maxY = std::max(maxY, vy1) + 80.0f;
        float spanX = std::max(100.0f, maxX - minX), spanY = std::max(100.0f, maxY - minY);
        float sc = std::min((mw - 8.0f) / spanX, (mh - 8.0f) / spanY);
        auto toMini = [&](float ex, float ey) {
            return ImVec2(mp0.x + 4.0f + (ex - minX) * sc, mp0.y + 4.0f + (ey - minY) * sc);
        };
        for (const auto& c : graph->getConnections()) {
            ImVec2 a = toMini(c.source->editorX + 240.0f, c.source->editorY + 12.0f);
            ImVec2 b = toMini(c.target->editorX, c.target->editorY + 12.0f + c.targetInputIndex * 18.0f);
            dl->AddLine(a, b, IM_COL32(130, 140, 190, 160), 1.0f);
        }
        for (const auto& mPtr : modules) {
            const Module* m = mPtr.get();
            float nh = nodeHeight(m, visiblePins(m, graph)) / m_zoom;
            ImVec2 a = toMini(m->editorX, m->editorY);
            ImVec2 b = toMini(m->editorX + 240.0f, m->editorY + nh);
            dl->AddRectFilled(a, b, categoryColor(m->getCategory()), 2.0f);
            if (m == selected) dl->AddRect(a, b, IM_COL32(255, 210, 90, 255), 2.0f);
        }
        ImVec2 va = toMini(vx0, vy0), vb = toMini(vx1, vy1);
        dl->AddRect(va, vb, IM_COL32(240, 240, 255, 190), 0.0f, 0, 1.5f);

        ImGui::SetCursorScreenPos(mp0);
        ImGui::InvisibleButton("##minimap", ImVec2(mw, mh));
        if (ImGui::IsItemActive() && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            float wx = (io.MousePos.x - mp0.x - 4.0f) / sc + minX;
            float wy = (io.MousePos.y - mp0.y - 4.0f) / sc + minY;
            m_scrollX = canvasSize.x * 0.5f - wx * m_zoom;
            m_scrollY = canvasSize.y * 0.5f - wy * m_zoom;
        }
    }

    dl->PopClipRect();

    if (modules.empty()) {
        ImGui::SetCursorScreenPos(ImVec2(canvasPos.x + 20, canvasPos.y + 20));
        ImGui::TextDisabled("Empty scene - right-click to add a module");
    }

    // Keyboard shortcuts while the editor has focus (disabled when Stage Locked)
    if (!locked && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !io.WantTextInput) {
        if (selected && ImGui::IsKeyPressed(ImGuiKey_Delete)) toDelete = selected;
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_C) && selected) app.copyModule(selected);
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_V) && app.hasClipboard()) {
            app.pushUndo("Paste");
            if (Module* m = app.pasteModule(m_mouseEditor)) selected = m;
        }
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_D) && selected) {
            app.pushUndo("Duplicate");
            app.copyModule(selected);
            if (Module* m = app.pasteModule()) selected = m;
        }
    }
    if (toDelete && !locked) {
        app.pushUndo("Delete " + toDelete->getName());
        if (selected == toDelete) selected = nullptr;
        if (m_dragSource == toDelete) m_dragSource = nullptr;
        app.removeModule(toDelete);
    }

    ImGui::EndChild();
}

} // namespace Fractal
