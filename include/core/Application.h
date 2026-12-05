// Application.h - Main application controller

#pragma once

#include <string>
#include <memory>
#include <vector>

#include "core/ModuleFactory.h"
#include "modules/Module.h"
#include <nlohmann/json_fwd.hpp>

namespace Fractal {

class Window;
class Renderer;
class Scene;
class Module;
class UIManager;
class AudioCapture;
class AudioAnalyzer;
class Transport;
class MidiInput;
class MidiOutput;
class OscReceiver;
class SerialManager;
class ShowControl;
class PresetManager;
class OutputWindowManager;
class VideoRecorder;
class UndoHistory;
class StageEngine;
class StageOverlay;
class MidiFeedback;
class LanBeatSync;
class DmxPatcher;
class AudioTrackPlayer;

struct AppConfig {
    int windowWidth = 1600;
    int windowHeight = 900;
    int renderWidth = 1280;     // resolution every module renders at
    int renderHeight = 720;
    bool fullscreen = false;
    bool vsync = true;
    bool audio = true;
    std::string title = "Fractal";
    std::vector<std::string> modulePaths = {"Modules", "Modules2"};   // also searched next to the exe

    // Automated / headless test & batch render flags
    int exitAfterFrames = 0;
    std::string screenshotPath;   // saved on the last frame of a test run
    std::string saveTestPath;     // project saved on the last frame of a test run
    bool testModules = false;     // --test-modules: check every module and exit
    std::string testSheetPath;

    std::string validatePath;     // --validate <file.fractal>
    std::string renderOutPath;    // --render <out.mp4>
    double renderDuration = 3.0;  // --duration <sec>
    int renderFPS = 30;           // --fps <N>
    std::string frameTimesArg;    // --frame <t1,t2,...>
    std::string frameOutDir = "."; // --out-dir <dir>
};

struct MathFunctionGen {
    std::string name;
    std::string expression;
    float minOut = 0.0f;
    float maxOut = 1.0f;
    bool clamp01 = true;
    float rawOutput = 0.0f;
    float output = 0.0f;
    std::string error;
    static constexpr int kHistorySize = 120;
    float history[kHistorySize] = {};
    int historyHead = 0;
};

struct PerformanceState {
    float macros[8] = {0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f};
    std::string macroNames[8] = {"Macro 1", "Macro 2", "Macro 3", "Macro 4",
                                 "Macro 5", "Macro 6", "Macro 7", "Macro 8"};
    int macroMidiCC[8] = {-1, -1, -1, -1, -1, -1, -1, -1};
    float xyPad[2][2] = {{0.5f, 0.5f}, {0.5f, 0.5f}};
    MathFunctionGen funcGens[4] = {
        {"Sine LFO", "0.5 + 0.5 * sin(t * 2.0)", 0.0f, 1.0f, true},
        {"Bass Pulse", "clamp(bass * 1.4 - 0.15, 0, 1) ^ 2", 0.0f, 1.0f, true},
        {"Treble Spin", "fract(t * (0.2 + treble * 1.8))", 0.0f, 1.0f, true},
        {"Harmonic Wave", "0.5 + 0.35 * sin(t * 3.0) * cos(t * 1.5 + bass * 3.0)", 0.0f, 1.0f, true}
    };
};

class Application {
public:
    static Application& getInstance();

    bool initialize(int argc, char* argv[]);
    void run();
    void shutdown();
    int exitCode() const { return m_exitCode; }
    // Asks to save unsaved changes first
    void requestQuit();

    // Subsystems
    Window* getWindow() const { return m_window.get(); }
    Renderer* getRenderer() const { return m_renderer.get(); }
    UIManager* getUIManager() const { return m_uiManager.get(); }
    AudioCapture* getAudioCapture() const { return m_audioCapture.get(); }
    AudioAnalyzer* getAudioAnalyzer() const { return m_audioAnalyzer.get(); }
    Transport* getTransport() const { return m_transport.get(); }
    MidiInput* getMidiInput() const { return m_midiInput.get(); }
    MidiOutput* getMidiOutput() const { return m_midiOutput.get(); }
    OscReceiver* getOscReceiver() const { return m_oscReceiver.get(); }
    SerialManager* getSerialManager() const { return m_serialManager.get(); }
    ShowControl* getShowControl() const { return m_showControl.get(); }
    PresetManager* getPresetManager() const { return m_presetManager.get(); }
    OutputWindowManager* getOutputManager() const { return m_outputManager.get(); }
    VideoRecorder* getVideoRecorder() const { return m_videoRecorder.get(); }
    UndoHistory* getUndoHistory() const { return m_undoHistory.get(); }
    StageEngine* getStageEngine() const { return m_stageEngine.get(); }
    StageOverlay* getStageOverlay() const { return m_stageOverlay.get(); }
    MidiFeedback* getMidiFeedback() const { return m_midiFeedback.get(); }
    LanBeatSync* getLanBeatSync() const { return m_lanBeatSync.get(); }
    DmxPatcher* getDmxPatcher() const { return m_dmxPatcher.get(); }
    AudioTrackPlayer* getAudioTrackPlayer() const { return m_audioTrackPlayer.get(); }
    PerformanceState& getPerformanceState() { return m_performance; }
    const PerformanceState& getPerformanceState() const { return m_performance; }
    AudioFrame buildLiveAudioFrame() const;
    const AppConfig& getConfig() const { return m_config; }

    // Scenes
    Scene* getCurrentScene() const { return m_currentScene; }
    int getCurrentSceneIndex() const;
    int getSceneCount() const { return static_cast<int>(m_scenes.size()); }
    Scene* getScene(int index) const;
    Scene* createNewScene(const std::string& name, bool withDefaultContent = false);
    void removeScene(int index);
    void setCurrentScene(int index);
    void switchScene(int index, bool withTransition = true);
    int getTransitionType() const { return m_transitionType; }
    void setTransitionType(int t) { m_transitionType = t; }
    float getTransitionDuration() const { return m_transitionDuration; }
    void setTransitionDuration(float d) { m_transitionDuration = d; }
    uint32_t getFinalOutputTexture() const { return m_finalOutputTex; }

    // Modules
    const std::vector<ModuleRegistryEntry>& getModuleRegistry() const { return m_moduleRegistry; }
    void rescanModules();
    // Create, initialize and add a module to the current scene. If connectFrom is
    // given and the new module has inputs, connectFrom is wired into input 0 and
    // the new module becomes the scene output.
    // pos (optional) = node position in editor units
    Module* addModule(const ModuleRegistryEntry& entry, Module* connectFrom = nullptr, const float* pos = nullptr);
    Module* addStreamModule(const std::string& url, Module* connectFrom = nullptr);
    Module* addSceneModule(const std::string& sceneName, const float* pos = nullptr);
    void removeModule(Module* module);
    Scene* findScene(const std::string& name) const;

    // Copy / paste / duplicate (modules keep parameters and links)
    void copyModule(const Module* module);
    bool hasClipboard() const { return !m_clipboard.empty(); }
    Module* pasteModule(const float* pos = nullptr);

    // Undo / Redo, Presets & Templates
    void pushUndo(const std::string& label);
    bool undo();
    bool redo();
    bool jumpToUndo(int index);
    bool loadTemplate(int templateIndex);
    bool saveQuickPresetSlot(int slotIndex);
    bool loadQuickPresetSlot(int slotIndex);
    bool hotLoadPresetFile(const std::string& path);
    bool savePresetToDisk(const std::string& name);
    bool fireCue(int cueIndex);
    bool fireNextCue();
    bool hasAutosaveRecovery() const;
    bool recoverAutosave();
    void discardAutosave();

    // Recording
    bool startRecording(const std::string& path, int fps = 30);
    void stopRecording();

    // Projects (.fractal files are JSON)
    static constexpr int kProjectVersion = 2;
    void newProject();
    bool loadProject(const std::string& path);
    bool saveProject(const std::string& path);
    int importProject(const std::string& path);   // appends the file's scenes, returns count
    bool canSaveProjects() const;
    const std::string& getProjectPath() const { return m_projectPath; }
    bool isDirty() const { return m_dirty; }
    const std::vector<std::string>& getRecentProjects() const { return m_recentProjects; }

    // Audio
    bool selectAudioDevice(int deviceIndex);
    bool selectSystemAudio(const std::string& endpointId = "");

    // UI
    bool isUIVisible() const { return m_uiVisible; }
    void setUIVisible(bool v) { m_uiVisible = v; }
    void toggleFullscreen();

private:
    Application();
    ~Application();
    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    bool parseArgs(int argc, char* argv[]);
    void handleKeyInput(int key, int action, int mods);
    void populateDefaultScene(Scene* scene);
    Module* addModuleInternal(std::unique_ptr<Module> module, Module* connectFrom, const float* pos = nullptr);
    void drawOutputToScreen();
    nlohmann::json buildProjectJSON(const std::string& baseDir) const;
    std::vector<std::unique_ptr<Scene>> scenesFromJSON(const nlohmann::json& project, const std::string& baseDir);
    size_t projectHash() const;
    void markSaved();
    void updateDirtyState(float dt);
    void updateTitle();
    void loadUserSettings();
    void saveUserSettings() const;
    void addRecentProject(const std::string& path);
    bool applySnapshotJson(const std::string& snapshot);
    int runValidateCLI();
    int runOfflineRenderCLI();
    int runFrameExportCLI();
    void evaluateMathFunctionGens();
    void processMidiAndGamepad(float dt);
    void executeControlAction(int actionInt, const std::string& targetName, int targetIndex, bool pressed, bool isEdge);

    std::unique_ptr<Window> m_window;
    std::unique_ptr<Renderer> m_renderer;
    std::unique_ptr<UIManager> m_uiManager;
    std::unique_ptr<AudioCapture> m_audioCapture;
    std::unique_ptr<AudioAnalyzer> m_audioAnalyzer;
    std::unique_ptr<Transport> m_transport;
    std::unique_ptr<MidiInput> m_midiInput;
    std::unique_ptr<MidiOutput> m_midiOutput;
    std::unique_ptr<OscReceiver> m_oscReceiver;
    std::unique_ptr<SerialManager> m_serialManager;
    std::unique_ptr<ShowControl> m_showControl;
    std::unique_ptr<PresetManager> m_presetManager;
    std::unique_ptr<OutputWindowManager> m_outputManager;
    std::unique_ptr<VideoRecorder> m_videoRecorder;
    std::unique_ptr<UndoHistory> m_undoHistory;
    std::unique_ptr<StageEngine> m_stageEngine;
    std::unique_ptr<StageOverlay> m_stageOverlay;
    std::unique_ptr<MidiFeedback> m_midiFeedback;
    std::unique_ptr<LanBeatSync> m_lanBeatSync;
    std::unique_ptr<DmxPatcher> m_dmxPatcher;
    std::unique_ptr<AudioTrackPlayer> m_audioTrackPlayer;
    float m_autosaveTimer = 0.0f;
    std::string m_autosaveFoundPath;
    PerformanceState m_performance;
    float m_midiCCSnapshot[128] = {};
    float m_mouseX = 0.5f;
    float m_mouseY = 0.5f;
    float m_gamepadAxes[6] = {0.5f, 0.5f, 0.5f, 0.5f, 0.0f, 0.0f};
    float m_imageLuma = 0.0f;
    float m_imageMotion = 0.0f;
    double m_recordAccum = 0.0;

    Scene* m_prevScene = nullptr;
    float m_transitionProgress = 1.0f;
    float m_transitionDuration = 0.6f;
    int m_transitionType = 1; // 0=Cut, 1=Crossfade, 2=Additive, 3=Wipe, 4=Zoom
    uint32_t m_finalOutputTex = 0;
    uint32_t m_frozenOutputTex = 0;
    float m_strobeAccum = 0.0f;

    std::vector<std::unique_ptr<Scene>> m_scenes;
    Scene* m_currentScene = nullptr;

    std::vector<ModuleRegistryEntry> m_moduleRegistry;
    std::string m_projectPath;
    std::string m_clipboard;        // JSON of the copied module
    std::string m_pendingProject;   // from the command line

    AppConfig m_config;
    bool m_running = false;
    bool m_initialized = false;
    bool m_uiVisible = true;
    bool m_quitConfirmed = false;
    int m_exitCode = 0;
    bool m_dirty = false;
    size_t m_savedHash = 0;
    float m_dirtyCheckTimer = 0.0f;
    std::string m_lastTitle;
    std::vector<std::string> m_recentProjects;
};

} // namespace Fractal
