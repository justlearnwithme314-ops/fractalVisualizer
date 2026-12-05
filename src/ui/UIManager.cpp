// UIManager.cpp - Dear ImGui-based UI

#include "ui/UIManager.h"
#include "ui/SceneEditor.h"
#include "ui/ParameterPanel.h"
#include "ui/PreviewWindow.h"
#include "ui/ModuleInspector.h"
#include "ui/ModMatrixPanel.h"
#include "ui/PerformancePanel.h"
#include "ui/HistoryPanel.h"
#include "ui/TemplatesWindow.h"
#include "ui/ShowControlPanel.h"
#include "ui/PresetsPanel.h"
#include "ui/OutputManagerPanel.h"
#include "ui/AudioVideoIOPanel.h"
#include "ui/EqFuncPanel.h"
#include "ui/StagePanel.h"
#include "ui/LightingDmxPanel.h"

#include "core/Application.h"
#include "core/Renderer.h"
#include "core/Scene.h"
#include "core/ModuleGraph.h"
#include "core/Window.h"
#include "core/Transport.h"
#include "core/MidiInput.h"
#include "core/OscReceiver.h"
#include "core/ShowControl.h"
#include "core/OutputWindowManager.h"
#include "core/StageEngine.h"
#include "core/UndoHistory.h"
#include "video/VideoRecorder.h"
#include "audio/AudioCapture.h"
#include "audio/AudioAnalyzer.h"
#include "modules/MediaModules.h"
#include "core/Platform.h"

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <GLFW/glfw3.h>
#include <algorithm>
#include <cstring>
#include <cstdio>

namespace Fractal {

static const char* kProjectFilter = "Fractal projects (*.fractal)|*.fractal|All files|*.*";

UIManager::UIManager() = default;
UIManager::~UIManager() { shutdown(); }

bool UIManager::initialize(GLFWwindow* window) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    if (!ImGui_ImplGlfw_InitForOpenGL(window, true)) return false;
    if (!ImGui_ImplOpenGL3_Init("#version 330")) return false;

    m_sceneEditor = std::make_unique<SceneEditor>();
    m_parameterPanel = std::make_unique<ParameterPanel>();
    m_previewWindow = std::make_unique<PreviewWindow>();
    m_moduleInspector = std::make_unique<ModuleInspector>();
    m_modMatrixPanel = std::make_unique<ModMatrixPanel>();
    m_performancePanel = std::make_unique<PerformancePanel>();
    m_historyPanel = std::make_unique<HistoryPanel>();
    m_templatesWindow = std::make_unique<TemplatesWindow>();
    m_showControlPanel = std::make_unique<ShowControlPanel>();
    m_presetsPanel = std::make_unique<PresetsPanel>();
    m_outputManagerPanel = std::make_unique<OutputManagerPanel>();
    m_audioVideoIOPanel = std::make_unique<AudioVideoIOPanel>();
    m_eqFuncPanel = std::make_unique<EqFuncPanel>();
    m_stagePanel = std::make_unique<StagePanel>();
    m_lightingDmxPanel = std::make_unique<LightingDmxPanel>();

    applyDarkTheme();
    std::snprintf(m_pathBuffer, sizeof(m_pathBuffer), "project.fractal");

    m_initialized = true;
    return true;
}

void UIManager::shutdown() {
    if (!m_initialized) return;

    m_sceneEditor.reset();
    m_parameterPanel.reset();
    m_previewWindow.reset();
    m_moduleInspector.reset();
    m_modMatrixPanel.reset();
    m_performancePanel.reset();
    m_historyPanel.reset();
    m_templatesWindow.reset();
    m_showControlPanel.reset();
    m_presetsPanel.reset();
    m_outputManagerPanel.reset();
    m_audioVideoIOPanel.reset();
    m_eqFuncPanel.reset();
    m_stagePanel.reset();
    m_lightingDmxPanel.reset();

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    m_initialized = false;
}

bool UIManager::wantsKeyboard() const {
    return m_initialized && ImGui::GetIO().WantCaptureKeyboard;
}

bool UIManager::captureKeyBind(int key, int mods) {
    return m_showControlPanel && m_showControlPanel->handleKeyCapture(key, mods);
}

void UIManager::beginFrame() {
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
}

void UIManager::endFrame() {
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

bool UIManager::doSave(Application& app, bool saveAs) {
    std::string path = app.getProjectPath();
    if (saveAs || path.empty()) {
        path = Platform::saveFileDialog("Save Project", kProjectFilter, "fractal");
        if (path.empty()) return false;
    }
    if (!app.saveProject(path)) return false;
    setStatusText("Saved " + path);
    return true;
}

void UIManager::requestSave(bool saveAs) {
    m_saveRequested = true;
    m_saveAsRequested = m_saveAsRequested || saveAs;
}

void UIManager::guardUnsaved(Application& app, std::function<void()> action) {
    if (app.isDirty()) showUnsavedChangesDialog(std::move(action));
    else action();
}

void UIManager::showUnsavedChangesDialog(std::function<void()> onContinue) {
    m_pendingAction = std::move(onContinue);
    m_showUnsaved = true;
}

void UIManager::openSearch() {
    if (m_sceneEditor) m_sceneEditor->openSearch();
}

void UIManager::render(Application& app) {
    if (m_nativeOpenRequested) {
        m_nativeOpenRequested = false;
        guardUnsaved(app, [this, &app]() {
            std::string path = Platform::openFileDialog("Open Project", kProjectFilter);
            if (!path.empty() && app.loadProject(path)) clearSelection();
        });
    }
    if (m_saveRequested) {
        const bool saveAs = m_saveAsRequested;
        m_saveRequested = m_saveAsRequested = false;
        doSave(app, saveAs);
    }

    // Selection may dangle if the scene changed underneath us
    if (m_selected) {
        Scene* scene = app.getCurrentScene();
        if (!scene || scene->getModuleGraph()->indexOf(m_selected) < 0) m_selected = nullptr;
    }

    // Full-window dockspace whose empty centre shows the visual output
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::SetNextWindowViewport(viewport->ID);

    ImGuiWindowFlags hostFlags = ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoDocking |
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus |
        ImGuiWindowFlags_NoNavFocus | ImGuiWindowFlags_NoBackground;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::Begin("DockSpace", nullptr, hostFlags);
    ImGui::PopStyleVar(3);

    ImGuiID dockspaceId = ImGui::GetID("FractalDockSpace");
    ImGui::DockSpace(dockspaceId, ImVec2(0, 0), ImGuiDockNodeFlags_PassthruCentralNode);
    renderMenuBar(app);
    ImGui::End();

    // Default layout for first run (imgui.ini remembers user changes)
    const ImVec2 wp = viewport->WorkPos, ws = viewport->WorkSize;
    ImGui::SetNextWindowPos(ImVec2(wp.x + 10, wp.y + ws.y * 0.55f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(ws.x * 0.62f, ws.y * 0.42f), ImGuiCond_FirstUseEver);
    m_sceneEditor->render(app, m_selected);

    ImGui::SetNextWindowPos(ImVec2(wp.x + ws.x * 0.64f, wp.y + 10), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(ws.x * 0.35f, ws.y * 0.30f), ImGuiCond_FirstUseEver);
    m_previewWindow->render(app, m_selected);

    ImGui::SetNextWindowPos(ImVec2(wp.x + ws.x * 0.64f, wp.y + ws.y * 0.32f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(ws.x * 0.35f, ws.y * 0.40f), ImGuiCond_FirstUseEver);
    m_parameterPanel->render(m_selected);

    ImGui::SetNextWindowPos(ImVec2(wp.x + ws.x * 0.64f, wp.y + ws.y * 0.74f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(ws.x * 0.35f, ws.y * 0.22f), ImGuiCond_FirstUseEver);
    m_moduleInspector->render(app, m_selected);

    // Panel shortcuts (Shift+M/P/U/K/B/O/I/E/G/L) when not typing
    const ImGuiIO& io = ImGui::GetIO();
    if (!io.WantTextInput && io.KeyShift && !io.KeyCtrl && !io.KeyAlt) {
        if (ImGui::IsKeyPressed(ImGuiKey_M)) m_showModMatrix = !m_showModMatrix;
        if (ImGui::IsKeyPressed(ImGuiKey_P)) m_showPerformance = !m_showPerformance;
        if (ImGui::IsKeyPressed(ImGuiKey_U)) m_showHistory = !m_showHistory;
        if (ImGui::IsKeyPressed(ImGuiKey_K)) m_openShowControl = !m_openShowControl;
        if (ImGui::IsKeyPressed(ImGuiKey_B)) m_openPresetsPanel = !m_openPresetsPanel;
        if (ImGui::IsKeyPressed(ImGuiKey_O)) m_openOutputManager = !m_openOutputManager;
        if (ImGui::IsKeyPressed(ImGuiKey_I)) m_openAudioVideoIO = !m_openAudioVideoIO;
        if (ImGui::IsKeyPressed(ImGuiKey_E)) m_openEqFunc = !m_openEqFunc;
        if (ImGui::IsKeyPressed(ImGuiKey_G)) m_openStagePanel = !m_openStagePanel;
        if (ImGui::IsKeyPressed(ImGuiKey_L)) m_openLightingDmx = !m_openLightingDmx;
    }

    ImGui::SetNextWindowPos(ImVec2(wp.x + 20, wp.y + 40), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(640, 320), ImGuiCond_FirstUseEver);
    m_modMatrixPanel->render(app, m_selected, m_showModMatrix);

    ImGui::SetNextWindowPos(ImVec2(wp.x + 40, wp.y + 60), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(400, 480), ImGuiCond_FirstUseEver);
    m_performancePanel->render(app, m_showPerformance);

    ImGui::SetNextWindowPos(ImVec2(wp.x + 60, wp.y + 80), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(280, 360), ImGuiCond_FirstUseEver);
    m_historyPanel->render(app, m_showHistory);

    ImGui::SetNextWindowPos(ImVec2(wp.x + 80, wp.y + 60), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(560, 460), ImGuiCond_FirstUseEver);
    m_showControlPanel->render(app, m_openShowControl);

    ImGui::SetNextWindowPos(ImVec2(wp.x + 100, wp.y + 80), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(450, 500), ImGuiCond_FirstUseEver);
    m_presetsPanel->render(app, m_openPresetsPanel);

    ImGui::SetNextWindowPos(ImVec2(wp.x + 120, wp.y + 100), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(460, 500), ImGuiCond_FirstUseEver);
    m_outputManagerPanel->render(app, m_openOutputManager);

    ImGui::SetNextWindowPos(ImVec2(wp.x + 140, wp.y + 90), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(620, 520), ImGuiCond_FirstUseEver);
    m_audioVideoIOPanel->render(app, m_openAudioVideoIO);

    ImGui::SetNextWindowPos(ImVec2(wp.x + 160, wp.y + 70), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(680, 540), ImGuiCond_FirstUseEver);
    m_eqFuncPanel->render(app, m_openEqFunc);

    ImGui::SetNextWindowPos(ImVec2(wp.x + 180, wp.y + 50), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(720, 560), ImGuiCond_FirstUseEver);
    m_stagePanel->render(app, m_openStagePanel);

    ImGui::SetNextWindowPos(ImVec2(wp.x + 200, wp.y + 70), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(680, 480), ImGuiCond_FirstUseEver);
    m_lightingDmxPanel->render(app, m_openLightingDmx);

    if (m_showImGuiDemo) ImGui::ShowDemoWindow(&m_showImGuiDemo);

    m_templatesWindow->renderTemplates(app, m_showTemplates);
    m_templatesWindow->renderShortcuts(m_showShortcuts);
    renderModals(app);
    renderStatusBar(app);
}

void UIManager::renderMenuBar(Application& app) {
    if (!ImGui::BeginMenuBar()) return;

    if (ImGui::BeginMenu("File")) {
        if (ImGui::MenuItem("New Project")) guardUnsaved(app, [this, &app]() { app.newProject(); clearSelection(); });
        if (ImGui::MenuItem("Templates...")) guardUnsaved(app, [this]() { m_showTemplates = true; });
        if (ImGui::MenuItem("Open...", "Ctrl+O")) m_nativeOpenRequested = true;
        if (ImGui::BeginMenu("Open Recent", !app.getRecentProjects().empty())) {
            for (const auto& r : app.getRecentProjects()) {
                if (ImGui::MenuItem(r.c_str())) {
                    std::string path = r;
                    guardUnsaved(app, [this, &app, path]() { if (app.loadProject(path)) clearSelection(); });
                }
            }
            ImGui::EndMenu();
        }
        if (ImGui::MenuItem("Import Scenes...")) {
            std::string path = Platform::openFileDialog("Import scenes from project", kProjectFilter);
            if (!path.empty()) {
                int n = app.importProject(path);
                if (n > 0) setStatusText("Imported " + std::to_string(n) + " scene(s)");
            }
        }
        ImGui::Separator();
        const bool canSave = app.canSaveProjects();
        if (ImGui::MenuItem("Save", "Ctrl+S", false, canSave)) requestSave(false);
        if (ImGui::MenuItem("Save As...", "Ctrl+Shift+S", false, canSave)) requestSave(true);
        ImGui::Separator();
        if (ImGui::MenuItem("Export PNG Snapshot...", "Ctrl+Shift+E")) {
            if (Scene* sc = app.getCurrentScene()) {
                std::string p = Platform::saveFileDialog("Export PNG Snapshot", "PNG Image (*.png)|*.png", "png");
                if (!p.empty() && app.getRenderer()->saveTexturePNG(sc->getOutputTexture(), sc->getOutputWidth(), sc->getOutputHeight(), p)) {
                    setStatusText("Exported PNG: " + p);
                }
            }
        }
        VideoRecorder* rec = app.getVideoRecorder();
        if (rec && rec->isRecording()) {
            if (ImGui::MenuItem("Stop Video Recording")) {
                app.stopRecording();
                setStatusText("Saved video: " + rec->getOutputPath());
            }
        } else {
            if (ImGui::MenuItem("Record Video (MP4)...", nullptr, false, VideoRecorder::isAvailable())) {
                std::string p = Platform::saveFileDialog("Record MP4 Video", "MP4 Video (*.mp4)|*.mp4", "mp4");
                if (!p.empty()) {
                    if (app.startRecording(p, m_recordFPS)) setStatusText("Recording to " + p);
                    else showMessage("Video Recording", rec ? rec->getLastError() : "Failed to start");
                }
            }
        }
        ImGui::Separator();
        if (ImGui::MenuItem("New Scene", "Ctrl+N")) {
            app.createNewScene("Scene " + std::to_string(app.getSceneCount()), true);
            clearSelection();
        }
        if (ImGui::MenuItem("Rescan Modules")) app.rescanModules();
        ImGui::Separator();
        if (ImGui::MenuItem("Quit", "Alt+F4")) app.requestQuit();
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Edit")) {
        UndoHistory* hist = app.getUndoHistory();
        if (ImGui::MenuItem("Undo", "Ctrl+Z", false, hist && hist->canUndo())) { app.undo(); clearSelection(); }
        if (ImGui::MenuItem("Redo", "Ctrl+Y", false, hist && hist->canRedo())) { app.redo(); clearSelection(); }
        ImGui::Separator();
        if (ImGui::MenuItem("Copy Module", "Ctrl+C", false, m_selected != nullptr)) app.copyModule(m_selected);
        if (ImGui::MenuItem("Paste Module", "Ctrl+V", false, app.hasClipboard())) {
            app.pushUndo("Paste");
            if (Module* m = app.pasteModule()) m_selected = m;
        }
        if (ImGui::MenuItem("Delete Module", "Del", false, m_selected != nullptr)) {
            app.pushUndo("Delete");
            Module* m = m_selected; m_selected = nullptr; app.removeModule(m);
        }
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Scenes")) {
        for (int i = 0; i < app.getSceneCount(); i++) {
            Scene* s = app.getScene(i);
            std::string label = s->getName() + "##scene" + std::to_string(i);
            if (ImGui::MenuItem(label.c_str(), nullptr, i == app.getCurrentSceneIndex())) {
                app.setCurrentScene(i);
                clearSelection();
            }
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Add Empty Scene")) {
            app.createNewScene("Scene " + std::to_string(app.getSceneCount() + 1), false);
            clearSelection();
        }
        if (ImGui::MenuItem("Remove Current Scene", nullptr, false, app.getSceneCount() > 1)) {
            app.removeScene(app.getCurrentSceneIndex());
            clearSelection();
        }
        if (Scene* s = app.getCurrentScene()) {
            if (ImGui::MenuItem("Restart Scene Time")) s->restart();
            char nameBuf[128];
            std::snprintf(nameBuf, sizeof(nameBuf), "%s", s->getName().c_str());
            ImGui::SetNextItemWidth(160);
            if (ImGui::InputText("Rename", nameBuf, sizeof(nameBuf), ImGuiInputTextFlags_EnterReturnsTrue)) s->setName(nameBuf);
        }
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Module")) {
        if (ImGui::MenuItem("Add Module...")) m_sceneEditor->openAddMenu();
        if (ImGui::MenuItem("Search...", "Ctrl+F")) m_sceneEditor->openSearch();
        ImGui::Separator();
        if (ImGui::MenuItem("Copy", "Ctrl+C", false, m_selected != nullptr)) app.copyModule(m_selected);
        if (ImGui::MenuItem("Paste", "Ctrl+V", false, app.hasClipboard())) {
            if (Module* m = app.pasteModule()) m_selected = m;
        }
        if (ImGui::MenuItem("Delete", "Del", false, m_selected != nullptr)) {
            Module* m = m_selected;
            m_selected = nullptr;
            app.removeModule(m);
        }
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Media")) {
        if (ImGui::MenuItem("Add Video / YouTube URL...", nullptr, false, StreamModule::isAvailable())) {
            m_openStreamDialog = true;
        }
        if (!StreamModule::isAvailable() && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
            ImGui::SetTooltip("Built without FFmpeg - run scripts/install_dependencies.ps1 and rebuild");
        }
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Audio")) {
        AudioCapture* cap = app.getAudioCapture();
        if (!cap || !cap->isAvailable()) {
            ImGui::TextDisabled("Audio input not available");
        } else {
            if (AudioCapture::isSystemLoopbackSupported()) {
                ImGui::TextDisabled("System Audio (PC Sound - WASAPI)");
                const bool sysDefActive = cap->isCapturing() && cap->isLoopbackCapturing() && cap->getCurrentEndpointId().empty();
                if (ImGui::MenuItem("System Audio (Default Output)", nullptr, sysDefActive)) {
                    app.selectSystemAudio("");
                }
                if (ImGui::BeginMenu("System Audio Endpoints")) {
                    for (const auto& dev : cap->getLoopbackDeviceList()) {
                        if (dev.endpointId.empty()) continue;
                        const bool act = cap->isCapturing() && cap->isLoopbackCapturing() &&
                                         dev.endpointId == cap->getCurrentEndpointId();
                        std::string label = dev.name + (dev.isDefault ? " (default)" : "") + "##sys" + std::to_string(dev.index);
                        if (ImGui::MenuItem(label.c_str(), nullptr, act)) {
                            app.selectSystemAudio(dev.endpointId);
                        }
                    }
                    ImGui::EndMenu();
                }
                ImGui::Separator();
            }
            ImGui::TextDisabled("Microphone / Line-In Devices");
            for (const auto& dev : cap->getDeviceList()) {
                std::string label = dev.name + "  [" + dev.hostApi + "]" + (dev.isDefault ? " (default)" : "") +
                                    "##dev" + std::to_string(dev.index);
                const bool act = cap->isCapturing() && !cap->isLoopbackCapturing() && dev.index == cap->getCurrentDevice();
                if (ImGui::MenuItem(label.c_str(), nullptr, act)) {
                    app.selectAudioDevice(dev.index);
                }
            }
            if (ImGui::MenuItem("None", nullptr, !cap->isCapturing())) cap->stopCapture();
            ImGui::Separator();
            float gain = cap->getGain();
            if (ImGui::SliderFloat("Gain", &gain, 0.0f, 8.0f, "%.2f")) cap->setGain(gain);
        }
        if (AudioAnalyzer* an = app.getAudioAnalyzer()) {
            float smoothing = an->getSmoothing();
            if (ImGui::SliderFloat("Smoothing", &smoothing, 0.0f, 0.98f, "%.2f")) an->setSmoothing(smoothing);
            float range = an->getDynamicRange();
            if (ImGui::SliderFloat("Range (dB)", &range, 30.0f, 120.0f, "%.0f")) an->setDynamicRange(range);
        }
        ImGui::Separator();
        ImGui::MenuItem("8-Band Equalizer & Math Generators...", "Shift+E", &m_openEqFunc);
        ImGui::MenuItem("Audio & Video I/O Manager...", "Shift+I", &m_openAudioVideoIO);
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Control")) {
        if (MidiInput* midi = app.getMidiInput()) {
            ImGui::TextDisabled("MIDI Input Device");
            for (const auto& dev : midi->getDevices()) {
                std::string label = dev.name + "##midi" + std::to_string(dev.index);
                if (ImGui::MenuItem(label.c_str(), nullptr, dev.index == midi->getCurrentDevice())) {
                    midi->open(dev.index);
                }
            }
            if (ImGui::MenuItem("None##midi", nullptr, !midi->isOpen())) midi->close();
        }
        ImGui::Separator();
        if (OscReceiver* osc = app.getOscReceiver()) {
            ImGui::TextDisabled("OSC UDP Receiver");
            ImGui::SetNextItemWidth(100);
            ImGui::InputInt("UDP Port", &m_oscPort);
            m_oscPort = std::clamp(m_oscPort, 1, 65535);
            if (osc->isListening()) {
                if (ImGui::MenuItem("Stop OSC Listener")) osc->stop();
                ImGui::TextDisabled("Listening on :%d (%d msgs)", osc->getPort(), osc->getMessageCount());
            } else {
                if (ImGui::MenuItem("Start OSC Listener")) osc->start(m_oscPort);
            }
        }
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("View")) {
        ImGui::MenuItem("Stage Control Deck (AutoPilot/Cues/Overlay)", "Shift+G", &m_openStagePanel);
        ImGui::MenuItem("DMX Lighting Patcher (Art-Net)", "Shift+L", &m_openLightingDmx);
        ImGui::MenuItem("Equalizer & Math Generators", "Shift+E", &m_openEqFunc);
        ImGui::MenuItem("Audio & Video I/O Manager", "Shift+I", &m_openAudioVideoIO);
        ImGui::MenuItem("Show Control (MIDI / Serial / FX)", "Shift+K", &m_openShowControl);
        ImGui::MenuItem("Scenes & Hot-Load Presets", "Shift+B", &m_openPresetsPanel);
        ImGui::MenuItem("Screens & Projectors", "Shift+O", &m_openOutputManager);
        ImGui::Separator();
        ImGui::MenuItem("Mod Matrix", "Shift+M", &m_showModMatrix);
        ImGui::MenuItem("Performance (Macros & XY)", "Shift+P", &m_showPerformance);
        ImGui::MenuItem("Undo History", "Shift+U", &m_showHistory);
        ImGui::Separator();
        Window* win = app.getWindow();
        if (ImGui::MenuItem("Fullscreen", "F11", win && win->isFullscreen())) app.toggleFullscreen();
        if (ImGui::MenuItem("Hide UI", "Tab")) app.setUIVisible(false);
        if (win) {
            bool vsync = win->isVSync();
            if (ImGui::MenuItem("VSync", nullptr, &vsync)) win->setVSync(vsync);
        }
        ImGui::Separator();
        ImGui::MenuItem("ImGui Demo", nullptr, &m_showImGuiDemo);
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Help")) {
        if (ImGui::MenuItem("Keyboard Shortcuts...")) m_showShortcuts = true;
        if (ImGui::MenuItem("About Fractal")) m_showAbout = true;
        ImGui::EndMenu();
    }

    // Inline Transport & Recording strip in the menu bar
    if (Transport* tr = app.getTransport()) {
        ImGui::Separator();
        bool playing = tr->isPlaying();
        if (playing) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.55f, 0.25f, 1.0f));
        if (ImGui::Button(playing ? "|| Pause" : "> Play")) tr->togglePlay();
        if (playing) ImGui::PopStyleColor();
        ImGui::SameLine();
        if (ImGui::Button("|<<")) {
            tr->rewind();
            if (Scene* sc = app.getCurrentScene()) sc->restart();
        }
        ImGui::SameLine();
        float bpm = tr->getBpm();
        ImGui::SetNextItemWidth(76);
        if (ImGui::DragFloat("##bpm", &bpm, 0.25f, 20.0f, 300.0f, "%.1f BPM")) tr->setBpm(bpm);
        ImGui::SameLine();
        if (ImGui::Button("TAP")) tr->tapTempo();
        ImGui::SameLine();
        ImGui::TextDisabled("%d.%d", tr->getBarIndex(), tr->getBeatInBar());

        ImGui::SameLine();
        if (ImGui::Button("PNG")) {
            if (Scene* sc = app.getCurrentScene()) {
                std::string p = Platform::saveFileDialog("Export PNG Snapshot", "PNG Image (*.png)|*.png", "png");
                if (!p.empty() && app.getRenderer()->saveTexturePNG(sc->getOutputTexture(), sc->getOutputWidth(), sc->getOutputHeight(), p)) {
                    setStatusText("Exported PNG: " + p);
                }
            }
        }
        if (VideoRecorder* rec = app.getVideoRecorder(); rec && VideoRecorder::isAvailable()) {
            ImGui::SameLine();
            const bool isRec = rec->isRecording();
            if (isRec) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.82f, 0.16f, 0.16f, 1.0f));
            if (ImGui::Button(isRec ? "STOP REC" : "REC")) {
                if (isRec) {
                    app.stopRecording();
                    setStatusText("Saved video: " + rec->getOutputPath());
                } else {
                    std::string p = Platform::saveFileDialog("Record MP4 Video", "MP4 Video (*.mp4)|*.mp4", "mp4");
                    if (!p.empty()) app.startRecording(p, m_recordFPS);
                }
            }
            if (isRec) {
                ImGui::PopStyleColor();
                ImGui::SameLine();
                ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f), "%.1fs", rec->getDurationSeconds());
            }
        }
        if (ShowControl* sc = app.getShowControl()) {
            ImGui::SameLine();
            bool blk = sc->master().blackout;
            if (blk) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.85f, 0.15f, 0.15f, 1.0f));
            if (ImGui::Button("BLK")) sc->master().blackout = !blk;
            if (blk) ImGui::PopStyleColor();
            ImGui::SameLine();
            bool frz = sc->master().freeze;
            if (frz) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.6f, 0.9f, 1.0f));
            if (ImGui::Button("FRZ")) sc->master().freeze = !frz;
            if (frz) ImGui::PopStyleColor();
        }
        ImGui::SameLine();
        if (ImGui::Button("OUT")) m_openOutputManager = !m_openOutputManager;
        ImGui::SameLine();
        const bool ioHi = m_openAudioVideoIO || (app.getAudioCapture() && app.getAudioCapture()->isLoopbackCapturing());
        if (ioHi) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.52f, 0.30f, 1.0f));
        if (ImGui::Button("I/O")) m_openAudioVideoIO = !m_openAudioVideoIO;
        if (ioHi) ImGui::PopStyleColor();
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Audio & Video I/O Manager (Shift+I)");
        ImGui::SameLine();
        if (m_openEqFunc) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.45f, 0.72f, 1.0f));
        if (ImGui::Button("EQ/fx")) m_openEqFunc = !m_openEqFunc;
        if (m_openEqFunc) ImGui::PopStyleColor();
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("8-Band Equalizer & Custom Math Function Generators (Shift+E)");
        ImGui::SameLine();
        if (m_openStagePanel) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.22f, 0.45f, 0.78f, 1.0f));
        if (ImGui::Button("STAGE")) m_openStagePanel = !m_openStagePanel;
        if (m_openStagePanel) ImGui::PopStyleColor();
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Stage Control Deck: AutoPilot, Cues, A/B Deck, Overlay, Track, Sync (Shift+G)");
        ImGui::SameLine();
        if (m_openLightingDmx) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.65f, 0.45f, 0.15f, 1.0f));
        if (ImGui::Button("DMX")) m_openLightingDmx = !m_openLightingDmx;
        if (m_openLightingDmx) ImGui::PopStyleColor();
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Art-Net DMX512 Lighting Fixture Patcher (Shift+L)");
        if (StageEngine* se = app.getStageEngine()) {
            ImGui::SameLine();
            const bool panic = se->isGlobalPanic();
            ImGui::PushStyleColor(ImGuiCol_Button, panic ? ImVec4(0.95f, 0.12f, 0.12f, 1.0f) : ImVec4(0.45f, 0.14f, 0.14f, 1.0f));
            if (ImGui::Button("PANIC")) se->setGlobalPanic(!panic);
            ImGui::PopStyleColor();
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Global Panic Blackout (Shift+Backspace) - Kills ALL screens & DMX");
        }
    }

    ImGui::EndMenuBar();
}

void UIManager::renderStatusBar(Application& app) {
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    const float height = ImGui::GetFrameHeight();

    ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x, viewport->WorkPos.y + viewport->WorkSize.y - height));
    ImGui::SetNextWindowSize(ImVec2(viewport->WorkSize.x, height));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8, 2));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::Begin("##StatusBar", nullptr,
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus);

    const auto& stats = app.getRenderer()->getStats();
    const auto& cfg = app.getConfig();
    Scene* scene = app.getCurrentScene();
    ImGui::Text("%.0f FPS (%.1f ms)  |  %dx%d  |  %s: %d modules", stats.fps, stats.frameTimeMs,
                cfg.renderWidth, cfg.renderHeight,
                scene ? scene->getName().c_str() : "-",
                scene ? scene->getModuleGraph()->getModuleCount() : 0);

    ImGui::SameLine();
    AudioCapture* cap = app.getAudioCapture();
    AudioAnalyzer* an = app.getAudioAnalyzer();
    if (cap && cap->isCapturing()) {
        ImGui::Text("|  Audio: %s", cap->getCurrentDeviceName().c_str());
        ImGui::SameLine();
        ImGui::ProgressBar(an ? an->getVolume() : 0.0f, ImVec2(80, 0), "");
        ImGui::SameLine();
        ImGui::TextColored(an && an->isBeatDetected() ? ImVec4(1, 0.5f, 0.2f, 1) : ImVec4(0.3f, 0.3f, 0.3f, 1), "BEAT");
    } else {
        ImGui::TextDisabled("|  Audio: none (Audio menu)");
    }

    if (!m_statusText.empty()) {
        ImGui::SameLine();
        ImGui::Text("|  %s", m_statusText.c_str());
    }

    ImGui::End();
    ImGui::PopStyleVar(2);
}

void UIManager::renderModals(Application& app) {
    if (!m_autosavePrompted && app.hasAutosaveRecovery()) {
        ImGui::OpenPopup("Recover Autosave?");
        m_autosavePrompted = true;
    }
    if (ImGui::BeginPopupModal("Recover Autosave?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("An autosave snapshot from an unexpected shutdown was found.");
        ImGui::Text("Would you like to recover your previous stage session?");
        ImGui::Spacing();
        if (ImGui::Button("Recover", ImVec2(120, 0))) {
            app.recoverAutosave();
            clearSelection();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Discard", ImVec2(120, 0))) {
            app.discardAutosave();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    if (m_showUnsaved) {
        ImGui::OpenPopup("Unsaved Changes");
        m_showUnsaved = false;
    }
    if (ImGui::BeginPopupModal("Unsaved Changes", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("The project has unsaved changes. Save them first?");
        ImGui::Spacing();
        if (ImGui::Button("Save", ImVec2(110, 0))) {
            ImGui::CloseCurrentPopup();
            if (doSave(app, false) && m_pendingAction) m_pendingAction();
            m_pendingAction = nullptr;
        }
        ImGui::SameLine();
        if (ImGui::Button("Don't Save", ImVec2(110, 0))) {
            ImGui::CloseCurrentPopup();
            if (m_pendingAction) m_pendingAction();
            m_pendingAction = nullptr;
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(110, 0))) {
            ImGui::CloseCurrentPopup();
            m_pendingAction = nullptr;
        }
        ImGui::EndPopup();
    }

    // About
    if (m_showAbout) {
        ImGui::OpenPopup("About Fractal");
        m_showAbout = false;
    }
    if (ImGui::BeginPopupModal("About Fractal", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("Fractal");
        ImGui::Text("Version " FRACTAL_VERSION_STRING);
        ImGui::Text("Copyright (c) 2026 M4thL0v3R");
        ImGui::Separator();
        ImGui::Text("License and third-party notices: EULA.txt");
        ImGui::Separator();
        ImGui::Text("OpenGL: %s", app.getRenderer()->getGLVersion().c_str());
        ImGui::Text("GPU: %s", app.getRenderer()->getGLRenderer().c_str());
        ImGui::Spacing();
        ImGui::TextDisabled("Shortcuts: Tab = hide UI, F11 = fullscreen, Space = scene on/off,");
        ImGui::TextDisabled("Del = delete selected module, Ctrl+O = open project");
        if (ImGui::Button("OK", ImVec2(120, 0))) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }

    // Generic message
    if (m_showMessage) {
        ImGui::OpenPopup("Message##modal");
        m_showMessage = false;
    }
    if (ImGui::BeginPopupModal("Message##modal", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted(m_messageTitle.c_str());
        ImGui::Separator();
        ImGui::TextUnformatted(m_messageBody.c_str());
        ImGui::Spacing();
        if (ImGui::Button("OK", ImVec2(120, 0))) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }

    // Open project
    if (m_openProjectDialog) {
        ImGui::OpenPopup("Open Project");
        m_openProjectDialog = false;
    }
    if (ImGui::BeginPopupModal("Open Project", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("Project file (.fractal) - you can also drag & drop a file onto the window");
        ImGui::SetNextItemWidth(520);
        bool enter = ImGui::InputText("##openpath", m_pathBuffer, sizeof(m_pathBuffer), ImGuiInputTextFlags_EnterReturnsTrue);
        if (ImGui::Button("Open", ImVec2(120, 0)) || enter) {
            if (app.loadProject(m_pathBuffer)) clearSelection();
            else showMessage("Open Project", std::string("Could not open: ") + m_pathBuffer);
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(120, 0))) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }

    // Save project
    if (m_saveProjectDialog) {
        ImGui::OpenPopup("Save Project");
        m_saveProjectDialog = false;
    }
    if (ImGui::BeginPopupModal("Save Project", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("Save as (.fractal)");
        ImGui::SetNextItemWidth(520);
        bool enter = ImGui::InputText("##savepath", m_pathBuffer, sizeof(m_pathBuffer), ImGuiInputTextFlags_EnterReturnsTrue);
        if (ImGui::Button("Save", ImVec2(120, 0)) || enter) {
            if (!app.saveProject(m_pathBuffer)) showMessage("Save Project", std::string("Could not save: ") + m_pathBuffer);
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(120, 0))) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }

    // Add stream
    if (m_openStreamDialog) {
        ImGui::OpenPopup("Add Video Stream");
        m_openStreamDialog = false;
    }
    if (ImGui::BeginPopupModal("Add Video Stream", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("YouTube URL (needs yt-dlp), http(s) stream URL, or local video file path");
        ImGui::SetNextItemWidth(620);
        bool enter = ImGui::InputText("##url", m_urlBuffer, sizeof(m_urlBuffer), ImGuiInputTextFlags_EnterReturnsTrue);
        if ((ImGui::Button("Add", ImVec2(120, 0)) || enter) && m_urlBuffer[0]) {
            if (Module* m = app.addStreamModule(m_urlBuffer)) m_selected = m;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(120, 0))) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}

void UIManager::showMessage(const std::string& title, const std::string& message) {
    m_messageTitle = title;
    m_messageBody = message;
    m_showMessage = true;
}

void UIManager::applyDarkTheme() {
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();

    style.WindowRounding = 2.0f;
    style.FrameRounding = 2.0f;
    style.GrabRounding = 2.0f;
    style.ScrollbarRounding = 2.0f;

    ImVec4* colors = style.Colors;
    colors[ImGuiCol_WindowBg] = ImVec4(0.12f, 0.12f, 0.14f, 0.94f);
    colors[ImGuiCol_ChildBg] = ImVec4(0.10f, 0.10f, 0.12f, 1.00f);
    colors[ImGuiCol_PopupBg] = ImVec4(0.14f, 0.14f, 0.16f, 1.00f);
    colors[ImGuiCol_Border] = ImVec4(0.30f, 0.30f, 0.35f, 0.50f);
    colors[ImGuiCol_FrameBg] = ImVec4(0.18f, 0.18f, 0.22f, 1.00f);
    colors[ImGuiCol_FrameBgHovered] = ImVec4(0.25f, 0.25f, 0.30f, 1.00f);
    colors[ImGuiCol_FrameBgActive] = ImVec4(0.30f, 0.30f, 0.38f, 1.00f);
    colors[ImGuiCol_TitleBg] = ImVec4(0.08f, 0.08f, 0.10f, 1.00f);
    colors[ImGuiCol_TitleBgActive] = ImVec4(0.15f, 0.15f, 0.20f, 1.00f);
    colors[ImGuiCol_MenuBarBg] = ImVec4(0.14f, 0.14f, 0.16f, 1.00f);
    colors[ImGuiCol_Header] = ImVec4(0.22f, 0.22f, 0.28f, 1.00f);
    colors[ImGuiCol_HeaderHovered] = ImVec4(0.30f, 0.30f, 0.40f, 1.00f);
    colors[ImGuiCol_HeaderActive] = ImVec4(0.35f, 0.35f, 0.50f, 1.00f);
    colors[ImGuiCol_Button] = ImVec4(0.20f, 0.20f, 0.28f, 1.00f);
    colors[ImGuiCol_ButtonHovered] = ImVec4(0.30f, 0.30f, 0.42f, 1.00f);
    colors[ImGuiCol_ButtonActive] = ImVec4(0.35f, 0.35f, 0.50f, 1.00f);
    colors[ImGuiCol_Tab] = ImVec4(0.14f, 0.14f, 0.18f, 1.00f);
    colors[ImGuiCol_TabHovered] = ImVec4(0.30f, 0.30f, 0.40f, 1.00f);
    colors[ImGuiCol_TabSelected] = ImVec4(0.22f, 0.22f, 0.30f, 1.00f);
    colors[ImGuiCol_SliderGrab] = ImVec4(0.50f, 0.50f, 0.65f, 1.00f);
    colors[ImGuiCol_SliderGrabActive] = ImVec4(0.60f, 0.60f, 0.80f, 1.00f);
    colors[ImGuiCol_DockingEmptyBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
}

} // namespace Fractal
