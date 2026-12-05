// UIManager.h - Dear ImGui-based UI management

#pragma once

#include <string>
#include <memory>
#include <functional>

struct GLFWwindow;

namespace Fractal {

class Application;
class Module;
class SceneEditor;
class ParameterPanel;
class PreviewWindow;
class ModuleInspector;
class ModMatrixPanel;
class PerformancePanel;
class HistoryPanel;
class TemplatesWindow;
class ShowControlPanel;
class PresetsPanel;
class OutputManagerPanel;
class AudioVideoIOPanel;
class EqFuncPanel;
class StagePanel;
class LightingDmxPanel;

class UIManager {
public:
    UIManager();
    ~UIManager();

    bool initialize(GLFWwindow* window);
    void shutdown();

    // Call each frame
    void beginFrame();
    void render(Application& app);
    void endFrame();

    // Selection (shared by all panels)
    Module* getSelectedModule() const { return m_selected; }
    void setSelectedModule(Module* m) { m_selected = m; }
    // Call when the current scene changes or a module is deleted
    void clearSelection() { m_selected = nullptr; }

    // True when ImGui wants the keyboard (typing in a text field, etc.)
    bool wantsKeyboard() const;
    bool captureKeyBind(int key, int mods);

    void showMessage(const std::string& title, const std::string& message);
    void showAboutDialog() { m_showAbout = true; }
    void showOpenProjectDialog() { m_nativeOpenRequested = true; }
    void openSearch();
    void requestSave(bool saveAs);
    // Runs onContinue after the user saves or discards (not on cancel)
    void showUnsavedChangesDialog(std::function<void()> onContinue);
    void setStatusText(const std::string& text) { m_statusText = text; }

    void applyDarkTheme();

private:
    void renderMenuBar(Application& app);
    void renderStatusBar(Application& app);
    void renderModals(Application& app);
    bool doSave(Application& app, bool saveAs);
    void guardUnsaved(Application& app, std::function<void()> action);

    std::unique_ptr<SceneEditor> m_sceneEditor;
    std::unique_ptr<ParameterPanel> m_parameterPanel;
    std::unique_ptr<PreviewWindow> m_previewWindow;
    std::unique_ptr<ModuleInspector> m_moduleInspector;
    std::unique_ptr<ModMatrixPanel> m_modMatrixPanel;
    std::unique_ptr<PerformancePanel> m_performancePanel;
    std::unique_ptr<HistoryPanel> m_historyPanel;
    std::unique_ptr<TemplatesWindow> m_templatesWindow;
    std::unique_ptr<ShowControlPanel> m_showControlPanel;
    std::unique_ptr<PresetsPanel> m_presetsPanel;
    std::unique_ptr<OutputManagerPanel> m_outputManagerPanel;
    std::unique_ptr<AudioVideoIOPanel> m_audioVideoIOPanel;
    std::unique_ptr<EqFuncPanel> m_eqFuncPanel;
    std::unique_ptr<StagePanel> m_stagePanel;
    std::unique_ptr<LightingDmxPanel> m_lightingDmxPanel;

    Module* m_selected = nullptr;

    bool m_showModMatrix = false;
    bool m_showPerformance = false;
    bool m_showHistory = false;
    bool m_openShowControl = false;
    bool m_openPresetsPanel = false;
    bool m_openOutputManager = false;
    bool m_openAudioVideoIO = false;
    bool m_openEqFunc = false;
    bool m_openStagePanel = false;
    bool m_openLightingDmx = false;
    bool m_autosavePrompted = false;
    bool m_showTemplates = false;
    bool m_showShortcuts = false;
    bool m_showAbout = false;
    int m_oscPort = 9000;
    int m_recordFPS = 30;
    bool m_showMessage = false;
    bool m_openProjectDialog = false;
    bool m_nativeOpenRequested = false;
    bool m_saveRequested = false;
    bool m_saveAsRequested = false;
    bool m_showUnsaved = false;
    std::function<void()> m_pendingAction;
    bool m_saveProjectDialog = false;
    bool m_openStreamDialog = false;
    bool m_showImGuiDemo = false;
    char m_pathBuffer[1024] = {};
    char m_urlBuffer[2048] = {};
    std::string m_statusText;
    std::string m_messageTitle;
    std::string m_messageBody;

    bool m_initialized = false;
};

} // namespace Fractal
