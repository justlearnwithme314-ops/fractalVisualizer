// SceneEditor.h - Module graph visual editor

#pragma once

#include <string>
#include <unordered_map>

namespace Fractal {

class Application;
class Module;
struct ModuleRegistryEntry;

// Node editor for the current scene's module graph.
//  - right-click empty space: Add Module menu
//  - parameters are edited directly in the nodes; "L" links a parameter to audio
//  - drag a node's header to move it; P = power, B = bypass, v = collapse
//  - drag from the output pin (right) onto an input pin (left) to connect,
//    right-click an input pin to disconnect
//  - Ctrl+C / Ctrl+V / Ctrl+D copy, paste, duplicate; Del deletes
//  - middle-drag (or drag empty space) pans, mouse wheel zooms

class SceneEditor {
public:
    SceneEditor();
    ~SceneEditor();

    void render(Application& app, Module*& selected);

    // Open the add menu / search from outside (menu bar)
    void openAddMenu() { m_openAddMenu = true; }
    void openSearch() { m_openSearch = true; }

private:
    void renderAddMenuContents(Application& app, Module*& selected);
    void renderSearchPopup(Application& app, Module*& selected);
    void renderGraphView(Application& app, Module*& selected);
    void autoLayout(Application& app);
    Module* addAt(Application& app, const ModuleRegistryEntry& e, Module*& selected);
    float nodeHeight(const Module* m, int pins) const;

    std::string m_searchFilter;
    bool m_openAddMenu = false;
    bool m_openSearch = false;
    bool m_focusSearch = false;

    float m_scrollX = 20.0f;
    float m_scrollY = 20.0f;
    float m_zoom = 1.0f;

    // Where (in editor units) a module added from the menu should appear
    float m_addPos[2] = {0.0f, 0.0f};
    float m_mouseEditor[2] = {0.0f, 0.0f};

    Module* m_dragSource = nullptr;   // output pin being dragged
    Module* m_draggingNode = nullptr; // node being dragged (for undo snapshot)
    float m_frameH = 20.0f;
    bool m_showMinimap = true;
    bool m_gridSnap = false;
};

} // namespace Fractal
