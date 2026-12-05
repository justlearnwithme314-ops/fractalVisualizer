// Application.cpp - Main application controller

#include "core/Application.h"
#include "core/GL.h"
#include "core/Window.h"
#include "core/Renderer.h"
#include "core/RenderTarget.h"
#include "core/Scene.h"
#include "core/ModuleGraph.h"
#include "core/TextureManager.h"
#include "core/Platform.h"
#include "core/SelfTest.h"
#include "core/Transport.h"
#include "core/Expression.h"
#include "core/MidiInput.h"
#include "core/MidiOutput.h"
#include "core/OscReceiver.h"
#include "core/SerialManager.h"
#include "core/ShowControl.h"
#include "core/PresetManager.h"
#include "core/OutputWindowManager.h"
#include "core/UndoHistory.h"
#include "core/StageEngine.h"
#include "core/StageOverlay.h"
#include "core/MidiFeedback.h"
#include "core/LanBeatSync.h"
#include "core/DmxPatcher.h"
#include "audio/AudioCapture.h"
#include "audio/AudioAnalyzer.h"
#include "audio/AudioTrackPlayer.h"
#include "video/VideoRecorder.h"
#include "modules/Module.h"
#include "modules/BasicModules.h"
#include "modules/MediaModules.h"
#include "ui/UIManager.h"

#include <GLFW/glfw3.h>
#include <nlohmann/json.hpp>

#include <iostream>
#include <fstream>
#include <filesystem>
#include <algorithm>
#include <array>
#include <cstdlib>
#include <functional>
#include <sstream>

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace Fractal {

static fs::path settingsFile();

Application& Application::getInstance() {
    static Application instance;
    return instance;
}

Application::Application() = default;
Application::~Application() = default;

static bool endsWith(const std::string& s, const std::string& suffix) {
    return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

bool Application::parseArgs(int argc, char* argv[]) {
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        auto nextInt = [&](int& out) {
            if (i + 1 < argc) { try { out = std::stoi(argv[++i]); } catch (...) {} }
        };
        if (arg == "--fullscreen") m_config.fullscreen = true;
        else if (arg == "--width") nextInt(m_config.windowWidth);
        else if (arg == "--height") nextInt(m_config.windowHeight);
        else if (arg == "--render-width") nextInt(m_config.renderWidth);
        else if (arg == "--render-height") nextInt(m_config.renderHeight);
        else if (arg == "--no-audio") m_config.audio = false;
        else if (arg == "--no-vsync") m_config.vsync = false;
        else if (arg == "--frames") nextInt(m_config.exitAfterFrames);
        else if (arg == "--screenshot" && i + 1 < argc) m_config.screenshotPath = argv[++i];
        else if (arg == "--save-as" && i + 1 < argc) m_config.saveTestPath = argv[++i];
        else if (arg == "--test-modules") {
            m_config.testModules = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') m_config.testSheetPath = argv[++i];
        }
        else if (arg == "--validate" && i + 1 < argc) m_config.validatePath = argv[++i];
        else if (arg == "--render" && i + 1 < argc) m_config.renderOutPath = argv[++i];
        else if (arg == "--duration" && i + 1 < argc) { try { m_config.renderDuration = std::stod(argv[++i]); } catch (...) {} }
        else if (arg == "--fps") nextInt(m_config.renderFPS);
        else if (arg == "--frame" && i + 1 < argc) m_config.frameTimesArg = argv[++i];
        else if (arg == "--out-dir" && i + 1 < argc) m_config.frameOutDir = argv[++i];
        else if (arg == "--help" || arg == "-h") {
            std::cout <<
                "Usage: Fractal [project.fractal] [options]\n"
                "  --fullscreen                 start fullscreen\n"
                "  --width N / --height N       window size\n"
                "  --render-width N / --render-height N   module render resolution\n"
                "  --no-audio                   don't open an audio input\n"
                "  --no-vsync                   disable vsync\n"
                "  --frames N                   render N frames then exit (testing)\n"
                "  --screenshot file.png|bmp    save the last frame (with --frames)\n"
                "  --save-as file.fractal       save the project on the last frame (with --frames)\n"
                "  --validate file.fractal      validate project & shaders, exit 0/1\n"
                "  --render out.mp4             render MP4 video offline\n"
                "  --duration sec --fps N       duration and frame rate for --render\n"
                "  --frame t1,t2,... --out-dir  export PNG frames at timestamps\n"
                "  --test-modules [sheet.bmp]   build + render every module, report problems, exit\n";
            return false;
        }
        else if (endsWith(arg, ".fractal")) m_pendingProject = arg;
        else std::cerr << "[App] Unknown argument: " << arg << std::endl;
    }
    m_config.renderWidth = std::clamp(m_config.renderWidth, 16, 8192);
    m_config.renderHeight = std::clamp(m_config.renderHeight, 16, 8192);
    return true;
}

bool Application::initialize(int argc, char* argv[]) {
    std::cout << "[App] Initializing..." << std::endl;
    if (!parseArgs(argc, argv)) return false;

    m_window = std::make_unique<Window>();
    m_renderer = std::make_unique<Renderer>();
    m_uiManager = std::make_unique<UIManager>();
    m_audioCapture = std::make_unique<AudioCapture>();
    m_audioAnalyzer = std::make_unique<AudioAnalyzer>();
    m_transport = std::make_unique<Transport>();
    m_midiInput = std::make_unique<MidiInput>();
    m_midiOutput = std::make_unique<MidiOutput>();
    m_oscReceiver = std::make_unique<OscReceiver>();
    m_serialManager = std::make_unique<SerialManager>();
    m_showControl = std::make_unique<ShowControl>();
    m_presetManager = std::make_unique<PresetManager>();
    m_outputManager = std::make_unique<OutputWindowManager>();
    m_videoRecorder = std::make_unique<VideoRecorder>();
    m_undoHistory = std::make_unique<UndoHistory>();
    m_stageEngine = std::make_unique<StageEngine>();
    m_stageOverlay = std::make_unique<StageOverlay>();
    m_midiFeedback = std::make_unique<MidiFeedback>();
    m_lanBeatSync = std::make_unique<LanBeatSync>();
    m_dmxPatcher = std::make_unique<DmxPatcher>();
    m_audioTrackPlayer = std::make_unique<AudioTrackPlayer>();

    if (!m_window->create(m_config.title, m_config.windowWidth, m_config.windowHeight)) {
        std::cerr << "[App] Failed to create window" << std::endl;
        return false;
    }
    m_window->setVSync(m_config.vsync);

    if (!m_renderer->initialize()) {
        std::cerr << "[App] Failed to initialize renderer" << std::endl;
        return false;
    }

    m_window->setKeyCallback([this](int key, int action, int mods) { handleKeyInput(key, action, mods); });
    m_window->setDropCallback([this](const std::vector<std::string>& paths) {
        for (const auto& path : paths) {
            if (endsWith(path, ".fractal")) {
                loadProject(path);
                return;
            }
            if (endsWith(path, ".fs")) {
                ModuleRegistryEntry e;
                e.typeId = "ISF";
                e.path = path;
                addModule(e, m_uiManager->getSelectedModule());
            } else if (endsWith(path, ".milk") || endsWith(path, ".MILK")) {
                Module* sel = m_uiManager ? m_uiManager->getSelectedModule() : nullptr;
                Module* target = (sel && sel->getTypeName() == "MilkWarp") ? sel : nullptr;
                if (!target) {
                    ModuleRegistryEntry e;
                    e.typeId = "MilkWarp";
                    e.name = "MilkWarp";
                    target = addModule(e, sel);
                }
                if (target) {
                    if (auto* p = target->getParameter("Milk Preset")) {
                        p->stringValue = path;
                    }
                    if (auto* rel = target->getParameter("Reload")) {
                        rel->eventTriggered = true;
                    }
                }
            } else if (StreamModule::isAvailable()) {
                addStreamModule(path, nullptr);   // try it as a video file
            }
        }
    });

    if (!m_uiManager->initialize(m_window->getHandle())) {
        std::cerr << "[App] Failed to initialize UI" << std::endl;
        return false;
    }

    // Audio: optional - visuals still run without it
    if (m_config.audio && m_audioCapture->initialize()) {
        if (!m_audioCapture->startCapture(-1)) {
            // Default mic/line-in failed: try any PortAudio input
            for (const auto& dev : m_audioCapture->getDeviceList()) {
                if (m_audioCapture->startCapture(dev.index)) break;
            }
            // Fall back to Windows WASAPI system audio loopback if no mic opened
            if (!m_audioCapture->isCapturing() && AudioCapture::isSystemLoopbackSupported()) {
                m_audioCapture->startSystemLoopback("");
            }
        }
        if (!m_audioCapture->isCapturing()) std::cerr << "[App] No audio input could be opened" << std::endl;
    }
    m_audioAnalyzer->initialize(m_audioCapture.get());
    m_audioAnalyzer->setTrackPlayer(m_audioTrackPlayer.get());

    rescanModules();

    loadUserSettings();
    if (!m_config.validatePath.empty()) m_pendingProject = m_config.validatePath;
    if (m_pendingProject.empty() || !loadProject(m_pendingProject)) {
        createNewScene("Scene 0", true);
        markSaved();
        if (m_undoHistory) m_undoHistory->push("Initial Project", buildProjectJSON("").dump());
    }

    // Detect leftover autosave from an unclean shutdown (skip during headless CLI runs)
    if (m_config.exitAfterFrames == 0 && !m_config.testModules && m_config.validatePath.empty() &&
        m_config.renderOutPath.empty() && m_config.frameTimesArg.empty()) {
        fs::path ap = settingsFile().parent_path() / "autosave.fractal";
        std::error_code ec;
        if (fs::exists(ap, ec) && fs::file_size(ap, ec) > 0) {
            m_autosaveFoundPath = ap.u8string();
        }
    }

    if (m_config.fullscreen) m_window->setFullscreen(true);

    m_initialized = true;
    std::cout << "[App] Initialization complete" << std::endl;
    return true;
}

void Application::shutdown() {
    if (!m_initialized) return;
    std::cout << "[App] Shutting down..." << std::endl;

    if (m_videoRecorder) m_videoRecorder->stop();
    if (m_audioTrackPlayer) m_audioTrackPlayer->unload();
    if (m_lanBeatSync) m_lanBeatSync->stop();
    if (m_dmxPatcher) m_dmxPatcher->sendBlackoutPacket();
    if (m_stageOverlay) m_stageOverlay->shutdown();
    if (m_outputManager && m_window) m_outputManager->closeAll(m_window->getHandle());
    if (m_serialManager) m_serialManager->disconnect();
    if (m_oscReceiver) m_oscReceiver->stop();
    if (m_midiOutput) m_midiOutput->close();
    if (m_midiInput) m_midiInput->close();

    // GL resources must be released while the context is alive
    m_uiManager->clearSelection();
    m_currentScene = nullptr;
    m_scenes.clear();

    m_audioCapture->shutdown();
    m_audioAnalyzer->shutdown();
    m_uiManager->shutdown();
    TextureManager::getInstance().releaseAll();
    m_renderer->shutdown();
    m_window->destroy();

    if (m_quitConfirmed) {
        std::error_code ec;
        fs::remove(settingsFile().parent_path() / "autosave.fractal", ec);
    }

    m_initialized = false;
}

AudioFrame Application::buildLiveAudioFrame() const {
    AudioFrame frame = m_audioAnalyzer ? m_audioAnalyzer->getFrame() : AudioFrame{};
    if (m_transport) {
        frame.bpm = m_transport->getBpm();
        frame.beats = static_cast<float>(m_transport->getBeats());
        frame.beatPhase = m_transport->getBeatPhase();
        frame.barPhase = m_transport->getBarPhase();
        frame.transportTime = static_cast<float>(m_transport->getSeconds());
    }
    for (int i = 0; i < 8; i++) frame.macros[i] = m_performance.macros[i];
    for (int i = 0; i < 2; i++) {
        frame.xyPad[i][0] = m_performance.xyPad[i][0];
        frame.xyPad[i][1] = m_performance.xyPad[i][1];
    }
    frame.imageLuma = m_imageLuma;
    frame.imageMotion = m_imageMotion;
    if (m_midiInput) {
        frame.midiCC = m_midiCCSnapshot;
        frame.midiNote = m_midiInput->getLastNote();
        frame.midiVelocity = m_midiInput->getLastVelocity();
        frame.midiPitchBend = m_midiInput->getPitchBend();
        frame.midiNoteGate = m_midiInput->getNoteGate();
    }
    if (m_serialManager) {
        for (int i = 0; i < 8; i++) frame.serialIn[i] = m_serialManager->getInboundValue(i);
    }
    frame.mouseX = m_mouseX;
    frame.mouseY = m_mouseY;
    for (int i = 0; i < 6; i++) frame.gamepadAxes[i] = m_gamepadAxes[i];
    for (int i = 0; i < 4; i++) frame.funcGen[i] = m_performance.funcGens[i].output;
    if (m_oscReceiver) {
        OscReceiver* osc = m_oscReceiver.get();
        frame.oscLookup = [osc](const std::string& addr) { return osc->getValue(addr); };
    }
    return frame;
}

void Application::evaluateMathFunctionGens() {
    AudioFrame base = buildLiveAudioFrame();
    for (int i = 0; i < 4; i++) {
        auto& fg = m_performance.funcGens[i];
        ExprContext ctx;
        ctx.audio = &base;
        ctx.lo = fg.minOut;
        ctx.hi = fg.maxOut;
        ctx.current = fg.rawOutput;
        float raw = fg.rawOutput;
        std::string err;
        if (Expression::evaluate(fg.expression, ctx, raw, err)) {
            fg.error.clear();
            fg.rawOutput = raw;
            float val = raw;
            if (fg.clamp01) {
                float span = fg.maxOut - fg.minOut;
                if (std::fabs(span) > 1e-6f) {
                    val = (raw - fg.minOut) / span;
                }
                val = std::clamp(val, 0.0f, 1.0f);
            }
            fg.output = val;
        } else {
            fg.error = err;
        }
        fg.history[fg.historyHead] = fg.output;
        fg.historyHead = (fg.historyHead + 1) % MathFunctionGen::kHistorySize;
        base.funcGen[i] = fg.output;
    }
}

void Application::executeControlAction(int actionInt, const std::string& targetName, int targetIndex, bool pressed, bool isEdge) {
    auto act = static_cast<ControlBinding::Action>(actionInt);
    if (!m_showControl) return;
    auto& master = m_showControl->master();

    auto findTargetMod = [&]() -> Module* {
        if (!m_currentScene) return nullptr;
        for (const auto& mp : m_currentScene->getModuleGraph()->getModules()) {
            if (mp->getName() == targetName) return mp.get();
        }
        return nullptr;
    };

    switch (act) {
        case ControlBinding::Action::SwitchScene:
            if (pressed && isEdge) switchScene(targetIndex);
            break;
        case ControlBinding::Action::LoadPreset:
            if (pressed && isEdge) loadQuickPresetSlot(targetIndex);
            break;
        case ControlBinding::Action::ToggleModulePower:
            if (pressed && isEdge) if (Module* m = findTargetMod()) m->setPowered(!m->isPowered());
            break;
        case ControlBinding::Action::ToggleModuleBypass:
            if (pressed && isEdge) if (Module* m = findTargetMod()) m->setBypassed(!m->isBypassed());
            break;
        case ControlBinding::Action::HoldModulePower:
            if (Module* m = findTargetMod()) m->setPowered(pressed);
            break;
        case ControlBinding::Action::HoldModuleBypass:
            if (Module* m = findTargetMod()) m->setBypassed(pressed);
            break;
        case ControlBinding::Action::ToggleBlackout:
            if (pressed && isEdge) master.blackout = !master.blackout;
            break;
        case ControlBinding::Action::HoldStrobe:
            master.strobe = pressed;
            break;
        case ControlBinding::Action::ToggleFreeze:
            if (pressed && isEdge) master.freeze = !master.freeze;
            break;
        case ControlBinding::Action::TapTempo:
            if (pressed && isEdge && m_transport) m_transport->tapTempo();
            break;
        case ControlBinding::Action::NextScene:
            if (pressed && isEdge && getSceneCount() > 1) switchScene((getCurrentSceneIndex() + 1) % getSceneCount());
            break;
        case ControlBinding::Action::PrevScene:
            if (pressed && isEdge && getSceneCount() > 1) switchScene((getCurrentSceneIndex() + getSceneCount() - 1) % getSceneCount());
            break;
    }
}

void Application::processMidiAndGamepad(float dt) {
    if (m_window && m_window->getHandle()) {
        GLFWwindow* win = m_window->getHandle();
        double mx = 0.0, my = 0.0;
        int ww = 1, wh = 1;
        glfwGetCursorPos(win, &mx, &my);
        glfwGetWindowSize(win, &ww, &wh);
        if (ww > 0 && wh > 0) {
            m_mouseX = std::clamp(float(mx / ww), 0.0f, 1.0f);
            m_mouseY = std::clamp(1.0f - float(my / wh), 0.0f, 1.0f);
        }
        if (glfwJoystickIsGamepad(GLFW_JOYSTICK_1)) {
            GLFWgamepadstate gs{};
            if (glfwGetGamepadState(GLFW_JOYSTICK_1, &gs)) {
                m_gamepadAxes[0] = std::clamp(gs.axes[GLFW_GAMEPAD_AXIS_LEFT_X] * 0.5f + 0.5f, 0.0f, 1.0f);
                m_gamepadAxes[1] = std::clamp(-gs.axes[GLFW_GAMEPAD_AXIS_LEFT_Y] * 0.5f + 0.5f, 0.0f, 1.0f);
                m_gamepadAxes[2] = std::clamp(gs.axes[GLFW_GAMEPAD_AXIS_RIGHT_X] * 0.5f + 0.5f, 0.0f, 1.0f);
                m_gamepadAxes[3] = std::clamp(-gs.axes[GLFW_GAMEPAD_AXIS_RIGHT_Y] * 0.5f + 0.5f, 0.0f, 1.0f);
                m_gamepadAxes[4] = std::clamp(gs.axes[GLFW_GAMEPAD_AXIS_LEFT_TRIGGER] * 0.5f + 0.5f, 0.0f, 1.0f);
                m_gamepadAxes[5] = std::clamp(gs.axes[GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER] * 0.5f + 0.5f, 0.0f, 1.0f);
            }
        }
    }

    if (m_midiInput) {
        m_midiInput->snapshotCC(m_midiCCSnapshot);
        if (m_midiInput->isClockSync() && m_transport) {
            float clkBpm = m_midiInput->getClockBpm();
            if (clkBpm >= 20.0f) m_transport->setBpm(clkBpm);
            int ss = m_midiInput->consumeClockStartStop();
            if (ss > 0) { m_transport->rewind(); m_transport->play(); }
            else if (ss < 0) { m_transport->pause(); }
        }

        std::vector<MidiEvent> events;
        m_midiInput->pollEvents(events);
        for (const auto& ev : events) {
            if (ev.type != MidiEvent::Type::NoteOn && ev.type != MidiEvent::Type::NoteOff && ev.type != MidiEvent::Type::CC)
                continue;
            const bool isNote = (ev.type == MidiEvent::Type::NoteOn || ev.type == MidiEvent::Type::NoteOff);
            const bool pressed = (ev.type == MidiEvent::Type::NoteOn) || (ev.type == MidiEvent::Type::CC && ev.value >= 64);

            // Check custom ShowControl bindings
            if (m_showControl) {
                for (const auto& b : m_showControl->bindings()) {
                    if (b.midiType == 0 || b.midiNumber != ev.number) continue;
                    if (b.midiChannel > 0 && b.midiChannel != ev.channel) continue;
                    if ((b.midiType == 1 && isNote) || (b.midiType == 2 && ev.type == MidiEvent::Type::CC)) {
                        executeControlAction(int(b.action), b.targetName, b.targetIndex, pressed, true);
                    }
                }
            }

            // Deck Crossfader MIDI CC
            if (m_stageEngine && ev.type == MidiEvent::Type::CC) {
                int& xfCC = m_stageEngine->deck().crossfaderMidiCC;
                if (xfCC >= 0 && ev.number == xfCC && !m_stageEngine->deck().autoFading) {
                    m_stageEngine->deck().crossfader = std::clamp(float(ev.value) / 127.0f, 0.0f, 1.0f);
                }
            }

            // Check Quick Preset MIDI triggers
            if (m_presetManager && pressed) {
                for (int i = 0; i < PresetManager::kSlotCount; i++) {
                    const auto& s = m_presetManager->slot(i);
                    if (s.midiType == 0 || s.midiNumber != ev.number) continue;
                    if (s.midiChannel > 0 && s.midiChannel != ev.channel) continue;
                    if ((s.midiType == 1 && isNote) || (s.midiType == 2 && ev.type == MidiEvent::Type::CC)) {
                        if (m_stageEngine) {
                            QueuedAction qa{QueuedAction::PresetSlot, i, s.name.empty() ? ("Slot " + std::to_string(i + 1)) : s.name};
                            m_stageEngine->queueOrExecute(qa, [this](const QueuedAction& a) { loadQuickPresetSlot(a.index); });
                        } else {
                            loadQuickPresetSlot(i);
                        }
                    }
                }
            }
        }
        if (m_stageEngine) {
            int learnedCC = -1;
            if (m_midiInput->pollLearnedCC("deck_crossfader", learnedCC)) {
                m_stageEngine->deck().crossfaderMidiCC = learnedCC;
            }
        }
    }

    if (m_presetManager && m_presetManager->pollAutoReload(dt, m_projectPath)) {
        std::cout << "[Presets] Hot-reloading modified file: " << m_projectPath << std::endl;
        loadProject(m_projectPath);
    }
    if (m_outputManager) m_outputManager->updateIdentify(dt);
}

void Application::run() {
    if (m_config.testModules) {
        int problems = runModuleSelfTest(*this, m_config.testSheetPath);
        m_exitCode = problems > 0 ? 2 : 0;
        return;
    }
    if (!m_config.validatePath.empty()) {
        m_exitCode = runValidateCLI();
        return;
    }
    if (!m_config.renderOutPath.empty()) {
        m_exitCode = runOfflineRenderCLI();
        return;
    }
    if (!m_config.frameTimesArg.empty()) {
        m_exitCode = runFrameExportCLI();
        return;
    }

    m_running = true;
    int frames = 0;

    while (m_running) {
        m_window->pollEvents();
        if (m_window->shouldClose()) {
            m_window->setShouldClose(false);
            requestQuit();
        }
        if (m_quitConfirmed) break;

        m_renderer->beginFrame();
        const float rawDt = m_renderer->getDeltaTime();
        const float speedMul = m_showControl ? m_showControl->master().speed : 1.0f;
        const float dt = rawDt * speedMul;
        if (m_transport) m_transport->tick(dt);
        if (m_oscReceiver) m_oscReceiver->poll();
        processMidiAndGamepad(rawDt);
        m_audioAnalyzer->update(rawDt);
        evaluateMathFunctionGens();

        // Sync transport from LAN Beat-Link or Auto-BPM detection
        if (m_lanBeatSync && m_transport) {
            m_lanBeatSync->update(rawDt, m_transport->getBpm(), m_transport->getBeats(), m_transport->isPlaying());
            if (m_lanBeatSync->getMode() == LanSyncMode::Follower && m_lanBeatSync->hasRemoteClock()) {
                m_transport->setBpm(m_lanBeatSync->remoteBpm());
                if (m_lanBeatSync->remotePlaying() != m_transport->isPlaying()) {
                    if (m_lanBeatSync->remotePlaying()) m_transport->play();
                    else m_transport->pause();
                }
            } else if (m_audioAnalyzer && m_audioAnalyzer->isAutoBpmSync() && m_audioAnalyzer->getBpmConfidence() > 0.45f) {
                float cur = m_transport->getBpm();
                float det = m_audioAnalyzer->getDetectedBpm();
                m_transport->setBpm(cur * 0.92f + det * 0.08f);
            }
        } else if (m_audioAnalyzer && m_transport && m_audioAnalyzer->isAutoBpmSync() && m_audioAnalyzer->getBpmConfidence() > 0.45f) {
            float cur = m_transport->getBpm();
            float det = m_audioAnalyzer->getDetectedBpm();
            m_transport->setBpm(cur * 0.92f + det * 0.08f);
        }

        AudioFrame liveFrame = buildLiveAudioFrame();
        if (m_serialManager) m_serialManager->update(rawDt, liveFrame);

        if (m_stageEngine) {
            m_stageEngine->updateAutoFade(rawDt);
            int beatIdx = m_transport ? static_cast<int>(std::floor(m_transport->getBeats())) : 0;
            int barIdx = m_transport ? m_transport->getBarIndex() : 1;
            QueuedAction qa;
            if (m_stageEngine->pollQuantizedTrigger(beatIdx, barIdx, qa)) {
                if (qa.kind == QueuedAction::SceneSwitch) switchScene(qa.index);
                else if (qa.kind == QueuedAction::PresetSlot) loadQuickPresetSlot(qa.index);
                else if (qa.kind == QueuedAction::CueFire) fireCue(qa.index);
            }
            m_stageEngine->updateAutoPilot(
                rawDt, getSceneCount(), getCurrentSceneIndex(), barIdx, liveFrame.onset,
                [this](int idx) { Scene* s = getScene(idx); return s ? s->getName() : std::string(); },
                [this](int idx) {
                    if (m_stageEngine && m_stageEngine->deck().enabled) {
                        m_stageEngine->deck().deckB = idx;
                        m_stageEngine->startAutoFade(m_stageEngine->deck().crossfader > 0.5f ? 0.0f : 1.0f, m_transitionDuration);
                    } else {
                        switchScene(idx);
                    }
                });
        }

        if (m_transitionProgress < 1.0f) {
            float dur = std::max(0.01f, m_transitionDuration);
            m_transitionProgress = std::min(1.0f, m_transitionProgress + rawDt / dur);
            if (m_transitionProgress >= 1.0f) m_prevScene = nullptr;
        }

        // 1. Render current scene (plus Deck A/B or transition previous scene, and extra projector scenes)
        const bool globalPanic = m_stageEngine && m_stageEngine->isGlobalPanic();
        float masterDimmer = m_showControl ? m_showControl->master().dimmer : 1.0f;
        bool masterBlackout = (m_showControl && m_showControl->master().blackout) || globalPanic;
        bool masterStrobeFlash = false;
        if (!globalPanic && m_showControl && m_showControl->master().strobe) {
            m_strobeAccum += rawDt * std::max(1.0f, m_showControl->master().strobeHz);
            masterStrobeFlash = std::fmod(m_strobeAccum, 1.0f) < 0.5f;
        }

        if (m_currentScene) {
            RenderContext ctx;
            ctx.transportSeconds = m_transport ? static_cast<float>(m_transport->getSeconds()) : 0.0f;
            ctx.transportPlaying = m_transport ? m_transport->isPlaying() : true;
            ctx.imageLumaOut = &m_imageLuma;
            ctx.imageMotionOut = &m_imageMotion;
            ctx.findScene = [this](const std::string& n) { return findScene(n); };

            const bool deckMode = m_stageEngine && m_stageEngine->deck().enabled && getSceneCount() > 1;
            Scene* deckSceneA = deckMode ? getScene(std::clamp(m_stageEngine->deck().deckA, 0, getSceneCount() - 1)) : nullptr;
            Scene* deckSceneB = deckMode ? getScene(std::clamp(m_stageEngine->deck().deckB, 0, getSceneCount() - 1)) : nullptr;

            if (deckMode && deckSceneA && deckSceneB) {
                deckSceneA->render(m_renderer.get(), liveFrame, ctx);
                if (deckSceneB != deckSceneA) deckSceneB->render(m_renderer.get(), liveFrame, ctx);
            } else {
                if (m_prevScene && m_prevScene != m_currentScene && m_transitionProgress < 1.0f) {
                    m_prevScene->render(m_renderer.get(), liveFrame, ctx);
                }
                m_currentScene->render(m_renderer.get(), liveFrame, ctx);
            }
            if (m_outputManager) {
                for (const auto& extraName : m_outputManager->getRequiredExtraScenes(m_currentScene->getName())) {
                    Scene* ex = findScene(extraName);
                    if (ex && ex != deckSceneA && ex != deckSceneB) ex->render(m_renderer.get(), liveFrame, ctx);
                }
            }
            RenderTarget::unbind();

            // Master post-process & transitions
            bool freeze = !globalPanic && m_showControl && m_showControl->master().freeze;
            const bool needOverlay = m_stageOverlay && m_stageOverlay->config().enabled && !masterBlackout;
            if (!freeze || m_frozenOutputTex == 0 || globalPanic) {
                uint32_t currTex = 0, prevTex = 0;
                float compT = m_transitionProgress;
                if (deckMode && deckSceneA && deckSceneB) {
                    prevTex = deckSceneA->getOutputTexture();
                    currTex = deckSceneB->getOutputTexture();
                    compT = std::clamp(m_stageEngine->deck().crossfader, 0.0f, 1.0f);
                } else {
                    currTex = m_currentScene->getOutputTexture();
                    prevTex = (m_prevScene && m_transitionProgress < 1.0f) ? m_prevScene->getOutputTexture() : 0;
                }
                float effDimmer = needOverlay ? std::min(masterDimmer, 0.9995f) : masterDimmer;
                m_finalOutputTex = m_renderer->composeFinalOutput(
                    currTex, prevTex, compT, m_transitionType,
                    effDimmer, masterBlackout, masterStrobeFlash, m_config.renderWidth, m_config.renderHeight);
                if (needOverlay && m_renderer->getFinalTarget()) {
                    m_stageOverlay->renderOntoTarget(m_renderer.get(), m_renderer->getFinalTarget(), rawDt);
                }
                if (!globalPanic) m_frozenOutputTex = m_finalOutputTex;
            } else {
                m_finalOutputTex = m_frozenOutputTex;
            }

            if (m_videoRecorder && m_videoRecorder->isRecording()) {
                m_recordAccum += rawDt;
                const double step = 1.0 / double(std::max(1, m_videoRecorder->getFPS()));
                if (m_recordAccum >= step) {
                    m_recordAccum -= step;
                    m_videoRecorder->writeFrameFromTexture(
                        m_finalOutputTex ? m_finalOutputTex : m_currentScene->getOutputTexture(),
                        m_config.renderWidth, m_config.renderHeight);
                }
            }
        }

        // 2. Render secondary projector/monitor outputs (context-safe)
        if (m_outputManager && m_window) {
            m_outputManager->renderAll(m_window->getHandle(), m_finalOutputTex,
                [this](const std::string& name) -> uint32_t {
                    Scene* s = findScene(name);
                    return s ? s->getOutputTexture() : 0;
                },
                masterDimmer, masterBlackout, masterStrobeFlash, globalPanic);
        }

        // 2b. DMX512 Art-Net fixture patcher & MIDI Controller LED feedback
        if (m_dmxPatcher) {
            m_dmxPatcher->update(rawDt, liveFrame, masterDimmer, masterBlackout, masterStrobeFlash);
        }
        if (m_midiFeedback && m_midiOutput) {
            std::array<bool, 10> slotOcc{};
            if (m_presetManager) {
                for (int i = 0; i < PresetManager::kSlotCount; i++) slotOcc[i] = m_presetManager->slot(i).occupied();
            }
            m_midiFeedback->sync(
                m_midiOutput.get(),
                getCurrentSceneIndex(), getSceneCount(), slotOcc,
                m_showControl && m_showControl->master().blackout,
                m_showControl && m_showControl->master().freeze,
                m_showControl && m_showControl->master().strobe,
                globalPanic,
                m_stageEngine && m_stageEngine->autoPilot().enabled,
                m_transport && m_transport->isPlaying());
        }

        // Periodic autosave for stage crash recovery
        if (m_stageEngine && m_stageEngine->isAutosaveEnabled() && m_dirty && m_config.exitAfterFrames == 0) {
            m_autosaveTimer += rawDt;
            if (m_autosaveTimer >= m_stageEngine->getAutosaveIntervalSec()) {
                m_autosaveTimer = 0.0f;
                fs::path ap = settingsFile().parent_path() / "autosave.fractal";
                std::ofstream af(ap, std::ios::binary | std::ios::trunc);
                if (af) af << buildProjectJSON("").dump(2);
            }
        }

        // 3. Visual output fills the main window, UI is drawn on top
        drawOutputToScreen();

        if (m_uiVisible) {
            m_uiManager->beginFrame();
            m_uiManager->render(*this);
            m_uiManager->endFrame();
        }

        m_renderer->endFrame();
        frames++;
        updateDirtyState(dt);

        const bool lastTestFrame = m_config.exitAfterFrames > 0 && frames >= m_config.exitAfterFrames;
        if (lastTestFrame && !m_config.screenshotPath.empty()) {
            int w, h;
            m_window->getSize(w, h);
            if (endsWith(m_config.screenshotPath, ".png") || endsWith(m_config.screenshotPath, ".PNG")) {
                m_renderer->saveScreenshotPNG(m_config.screenshotPath, w, h);
            } else {
                m_renderer->saveScreenshot(m_config.screenshotPath, w, h);
            }
        }

        m_window->swapBuffers();

        if (lastTestFrame && !m_config.saveTestPath.empty()) {
            saveProject(m_config.saveTestPath);
        }
        if (lastTestFrame) {
            std::cout << "[App] Rendered " << frames << " frames, avg "
                      << m_renderer->getStats().fps << " FPS - exiting (--frames)" << std::endl;
            m_running = false;
        }
    }
}

void Application::requestQuit() {
    if (m_dirty && m_uiManager && m_config.exitAfterFrames == 0) {
        m_uiManager->showUnsavedChangesDialog([this]() { m_quitConfirmed = true; });
    } else {
        m_quitConfirmed = true;
    }
}

void Application::drawOutputToScreen() {
    int fbw = 0, fbh = 0;
    m_window->getSize(fbw, fbh);
    m_renderer->setViewport(0, 0, fbw, fbh);
    m_renderer->clearScreen(0.0f, 0.0f, 0.0f);
    if (fbw <= 0 || fbh <= 0 || !m_currentScene) return;

    uint32_t tex = m_finalOutputTex ? m_finalOutputTex : m_currentScene->getOutputTexture();
    if (!tex) return;

    // Letterbox to the render aspect ratio
    const float aspect = float(m_config.renderWidth) / float(m_config.renderHeight);
    int w = fbw, h = int(fbw / aspect);
    if (h > fbh) { h = fbh; w = int(fbh * aspect); }
    m_renderer->drawTexture(tex, (fbw - w) / 2, (fbh - h) / 2, w, h);
    m_renderer->setViewport(0, 0, fbw, fbh);
}

void Application::handleKeyInput(int key, int action, int mods) {
    if (action != GLFW_PRESS && action != GLFW_RELEASE) return;

    if (action == GLFW_PRESS && m_uiManager && m_uiManager->captureKeyBind(key, mods)) return;

    const bool ctrl = (mods & GLFW_MOD_CONTROL) != 0;
    const bool shift = (mods & GLFW_MOD_SHIFT) != 0;
    const bool alt = (mods & GLFW_MOD_ALT) != 0;

    if (action == GLFW_PRESS) {
        // Global shortcuts that work even while hidden UI / fullscreen
        if (key == GLFW_KEY_F11) { toggleFullscreen(); return; }
        if (key == GLFW_KEY_ESCAPE) {
            if (m_window->isFullscreen()) m_window->setFullscreen(false);
            m_uiVisible = true;
            return;
        }
    }

    if (m_uiManager->wantsKeyboard() && m_uiVisible) return;   // typing in a text field

    // Evaluate custom ShowControl keybindings (supports momentary Hold actions on release too)
    if (m_showControl) {
        for (const auto& b : m_showControl->bindings()) {
            if (b.keyCode != key) continue;
            if (action == GLFW_PRESS && b.keyMods != (mods & (GLFW_MOD_SHIFT | GLFW_MOD_CONTROL | GLFW_MOD_ALT))) continue;
            executeControlAction(int(b.action), b.targetName, b.targetIndex, action == GLFW_PRESS, true);
        }
    }

    if (action != GLFW_PRESS) return;

    // Global Panic toggle: Shift+Backspace
    if (key == GLFW_KEY_BACKSPACE && shift && !ctrl && !alt) {
        if (m_stageEngine) m_stageEngine->setGlobalPanic(!m_stageEngine->isGlobalPanic());
        return;
    }

    // Quick Preset Slots: F1..F10 load (quantized), Shift+F1..F10 save
    if (key >= GLFW_KEY_F1 && key <= GLFW_KEY_F10 && !ctrl && !alt) {
        int slotIdx = key - GLFW_KEY_F1;
        if (shift) {
            saveQuickPresetSlot(slotIdx);
        } else if (m_stageEngine) {
            std::string nm = (m_presetManager && !m_presetManager->slot(slotIdx).name.empty())
                ? m_presetManager->slot(slotIdx).name : ("F" + std::to_string(slotIdx + 1));
            m_stageEngine->queueOrExecute({QueuedAction::PresetSlot, slotIdx, nm},
                                          [this](const QueuedAction& a) { loadQuickPresetSlot(a.index); });
        } else {
            loadQuickPresetSlot(slotIdx);
        }
        return;
    }

    // Scene switching: 1..9, [ / ], PgUp / PgDn (quantized via StageEngine)
    if (key >= GLFW_KEY_1 && key <= GLFW_KEY_9 && !ctrl && !shift && !alt) {
        int idx = key - GLFW_KEY_1;
        if (idx < getSceneCount()) {
            if (m_stageEngine) {
                std::string nm = getScene(idx) ? getScene(idx)->getName() : ("Scene " + std::to_string(idx + 1));
                m_stageEngine->queueOrExecute({QueuedAction::SceneSwitch, idx, nm},
                                              [this](const QueuedAction& a) { switchScene(a.index); });
            } else {
                switchScene(idx);
            }
        }
        return;
    }
    if ((key == GLFW_KEY_LEFT_BRACKET || key == GLFW_KEY_PAGE_UP) && !ctrl && !alt && getSceneCount() > 1) {
        int idx = (getCurrentSceneIndex() + getSceneCount() - 1) % getSceneCount();
        if (m_stageEngine) {
            std::string nm = getScene(idx) ? getScene(idx)->getName() : "Prev Scene";
            m_stageEngine->queueOrExecute({QueuedAction::SceneSwitch, idx, nm},
                                          [this](const QueuedAction& a) { switchScene(a.index); });
        } else {
            switchScene(idx);
        }
        return;
    }
    if ((key == GLFW_KEY_RIGHT_BRACKET || key == GLFW_KEY_PAGE_DOWN) && !ctrl && !alt && getSceneCount() > 1) {
        int idx = (getCurrentSceneIndex() + 1) % getSceneCount();
        if (m_stageEngine) {
            std::string nm = getScene(idx) ? getScene(idx)->getName() : "Next Scene";
            m_stageEngine->queueOrExecute({QueuedAction::SceneSwitch, idx, nm},
                                          [this](const QueuedAction& a) { switchScene(a.index); });
        } else {
            switchScene(idx);
        }
        return;
    }

    switch (key) {
        case GLFW_KEY_TAB:
            m_uiVisible = !m_uiVisible;
            break;
        case GLFW_KEY_SPACE:
            if (m_transport) m_transport->togglePlay();
            break;
        case GLFW_KEY_Z:
            if (ctrl) {
                if (mods & GLFW_MOD_SHIFT) redo();
                else undo();
            }
            break;
        case GLFW_KEY_Y:
            if (ctrl) redo();
            break;
        case GLFW_KEY_E:
            if (ctrl && (mods & GLFW_MOD_SHIFT) && m_currentScene && m_renderer) {
                std::string p = Platform::saveFileDialog("Export PNG Snapshot", "PNG Image (*.png)|*.png", "png");
                if (!p.empty()) {
                    m_renderer->saveTexturePNG(m_currentScene->getOutputTexture(),
                                               m_currentScene->getOutputWidth(),
                                               m_currentScene->getOutputHeight(), p);
                }
            }
            break;
        case GLFW_KEY_O:
            if (ctrl) m_uiManager->showOpenProjectDialog();
            break;
        case GLFW_KEY_F:
            if (ctrl) m_uiManager->openSearch();
            break;
        case GLFW_KEY_N:
            if (ctrl) { createNewScene("Scene " + std::to_string(getSceneCount() + 1), true); m_uiManager->clearSelection(); }
            break;
        case GLFW_KEY_S:
            if (ctrl) m_uiManager->requestSave((mods & GLFW_MOD_SHIFT) != 0);
            break;
        default:
            break;
    }
}

void Application::toggleFullscreen() {
    m_window->setFullscreen(!m_window->isFullscreen());
}

// ---------------------------------------------------------------------------
// Scenes
// ---------------------------------------------------------------------------

int Application::getCurrentSceneIndex() const {
    for (size_t i = 0; i < m_scenes.size(); i++)
        if (m_scenes[i].get() == m_currentScene) return static_cast<int>(i);
    return -1;
}

Scene* Application::getScene(int index) const {
    if (index < 0 || index >= static_cast<int>(m_scenes.size())) return nullptr;
    return m_scenes[index].get();
}

Scene* Application::createNewScene(const std::string& name, bool withDefaultContent) {
    m_scenes.push_back(std::make_unique<Scene>(name));
    m_currentScene = m_scenes.back().get();
    m_currentScene->ensureOutputNode(m_config.renderWidth, m_config.renderHeight);
    if (withDefaultContent) populateDefaultScene(m_currentScene);
    return m_currentScene;
}

void Application::removeScene(int index) {
    if (index < 0 || index >= static_cast<int>(m_scenes.size())) return;
    if (m_uiManager) m_uiManager->clearSelection();
    if (m_currentScene == m_scenes[index].get()) m_currentScene = nullptr;
    m_scenes.erase(m_scenes.begin() + index);
    if (!m_currentScene && !m_scenes.empty()) {
        m_currentScene = m_scenes[std::min<size_t>(index, m_scenes.size() - 1)].get();
    }
}

void Application::setCurrentScene(int index) {
    if (Scene* s = getScene(index)) {
        m_currentScene = s;
        m_prevScene = nullptr;
        m_transitionProgress = 1.0f;
        if (m_uiManager) m_uiManager->clearSelection();
    }
}

void Application::switchScene(int index, bool withTransition) {
    Scene* target = getScene(index);
    if (!target || target == m_currentScene) return;
    if (withTransition && m_transitionType > 0 && m_transitionDuration > 0.01f) {
        m_prevScene = m_currentScene;
        m_transitionProgress = 0.0f;
    } else {
        m_prevScene = nullptr;
        m_transitionProgress = 1.0f;
    }
    m_currentScene = target;
    if (m_uiManager) m_uiManager->clearSelection();
}

void Application::populateDefaultScene(Scene* scene) {
    // Fractal at the back, audio spectrum on top, both into the Output node
    Scene* previous = m_currentScene;
    m_currentScene = scene;
    Module* output = scene->ensureOutputNode(m_config.renderWidth, m_config.renderHeight);

    ModuleRegistryEntry fractalE;
    fractalE.name = fractalE.typeId = "Fractal";
    ModuleRegistryEntry spectrumE;
    spectrumE.name = spectrumE.typeId = "Spectrum";
    const float p1[2] = {0.0f, 0.0f}, p2[2] = {0.0f, 260.0f};
    Module* fractal = addModule(fractalE, nullptr, p1);
    Module* spectrum = addModule(spectrumE, nullptr, p2);
    ModuleGraph* graph = scene->getModuleGraph();
    if (fractal) graph->connect(fractal, output, 0);
    if (spectrum) graph->connect(spectrum, output, 1);
    output->editorX = 420.0f;
    output->editorY = 0.0f;

    m_currentScene = previous ? previous : scene;
}

// ---------------------------------------------------------------------------
// Modules
// ---------------------------------------------------------------------------

void Application::rescanModules() {
    m_moduleRegistry = ModuleFactory::getBuiltins();
    std::vector<std::string> paths = m_config.modulePaths;
    const std::string exeDir = Platform::executableDir();
    for (const auto& p : m_config.modulePaths) paths.push_back((fs::u8path(exeDir) / fs::u8path(p)).u8string());
    auto isf = ModuleFactory::scanISFModules(paths);
    m_moduleRegistry.insert(m_moduleRegistry.end(), isf.begin(), isf.end());
    std::cout << "[App] Module registry: " << m_moduleRegistry.size() << " modules ("
              << isf.size() << " ISF)" << std::endl;
}

Module* Application::addModuleInternal(std::unique_ptr<Module> module, Module* connectFrom, const float* pos) {
    if (!module || !m_currentScene) return nullptr;
    if (!module->initialize(m_config.renderWidth, m_config.renderHeight)) {
        std::cerr << "[App] Failed to initialize module " << module->getName() << std::endl;
        module->shutdown();
        if (m_uiManager) m_uiManager->showMessage("Add Module", "Could not initialize '" + module->getName() + "'. See console.");
        return nullptr;
    }

    ModuleGraph* graph = m_currentScene->getModuleGraph();
    if (connectFrom && graph->indexOf(connectFrom) < 0) connectFrom = nullptr;

    // Place the node: where requested, right of its source, or below the existing nodes
    if (pos) {
        module->editorX = pos[0];
        module->editorY = pos[1];
    } else if (connectFrom) {
        module->editorX = connectFrom->editorX + 240.0f;
        module->editorY = connectFrom->editorY;
    } else {
        float maxY = -100.0f;
        for (const auto& m : graph->getModules()) maxY = std::max(maxY, m->editorY);
        module->editorX = 0.0f;
        module->editorY = maxY + 160.0f;
    }

    Module* added = graph->addModule(std::move(module));
    if (connectFrom && added->getInputCount() > 0 && graph->connect(connectFrom, added, 0)) {
        // If the source was the explicit output, the new module takes over
        if (graph->getExplicitOutputModule() == connectFrom) graph->setOutputModule(added);
    }
    return added;
}

Module* Application::addModule(const ModuleRegistryEntry& entry, Module* connectFrom, const float* pos) {
    auto module = ModuleFactory::create(entry);
    if (!module) {
        if (m_uiManager) m_uiManager->showMessage("Add Module", "Could not create '" + entry.name + "'. See console for shader errors.");
        return nullptr;
    }
    return addModuleInternal(std::move(module), connectFrom, pos);
}

Module* Application::addSceneModule(const std::string& sceneName, const float* pos) {
    return addModuleInternal(ModuleFactory::create("Scene", sceneName), nullptr, pos);
}

Scene* Application::findScene(const std::string& name) const {
    for (const auto& s : m_scenes)
        if (s->getName() == name) return s.get();
    return nullptr;
}

void Application::copyModule(const Module* module) {
    if (!module) return;
    json j;
    Scene::moduleToJSON(*module, j);
    m_clipboard = j.dump();
}

Module* Application::pasteModule(const float* pos) {
    if (m_clipboard.empty() || !m_currentScene) return nullptr;
    json j = json::parse(m_clipboard, nullptr, false);
    if (j.is_discarded()) return nullptr;
    auto mod = Scene::moduleFromJSON(j, m_config.renderWidth, m_config.renderHeight);
    if (!mod) return nullptr;
    if (pos) { mod->editorX = pos[0]; mod->editorY = pos[1]; }
    else { mod->editorX += 40.0f; mod->editorY += 40.0f; }
    // Let a following paste land a bit further along
    j["pos"] = json::array({mod->editorX, mod->editorY});
    m_clipboard = j.dump();
    return m_currentScene->getModuleGraph()->addModule(std::move(mod));
}

Module* Application::addStreamModule(const std::string& url, Module* connectFrom) {
    return addModuleInternal(ModuleFactory::create("Stream", url), connectFrom);
}

void Application::removeModule(Module* module) {
    if (!m_currentScene || !module || module->getTypeName() == "Output") return;
    if (m_uiManager && m_uiManager->getSelectedModule() == module) m_uiManager->clearSelection();
    m_currentScene->getModuleGraph()->removeModule(module);
}

// ---------------------------------------------------------------------------
// Projects
// ---------------------------------------------------------------------------

bool Application::canSaveProjects() const {
    return true;
}

json Application::buildProjectJSON(const std::string& baseDir) const {
    Scene::setPathBase(baseDir);
    json project;
    project["format"] = "Fractal";
    project["version"] = kProjectVersion;
    project["currentScene"] = std::max(0, getCurrentSceneIndex());

    json app;
    app["renderWidth"] = m_config.renderWidth;
    app["renderHeight"] = m_config.renderHeight;
    if (m_audioCapture && m_audioCapture->isCapturing()) app["audioDevice"] = m_audioCapture->getCurrentDeviceName();
    if (m_audioCapture) app["audioGain"] = m_audioCapture->getGain();
    if (m_audioAnalyzer) {
        app["audioSmoothing"] = m_audioAnalyzer->getSmoothing();
        app["audioRange"] = m_audioAnalyzer->getDynamicRange();
        app["autoGain"] = m_audioAnalyzer->isAutoGain();
        app["autoGainTarget"] = m_audioAnalyzer->getAutoGainTarget();
        app["autoBpmSync"] = m_audioAnalyzer->isAutoBpmSync();
        json eqArr = json::array();
        for (int b = 0; b < 8; b++) {
            const auto& eq = m_audioAnalyzer->getEqConfig(b);
            eqArr.push_back({{"gain", eq.gain}, {"thr", eq.threshold}, {"atk", eq.attack},
                             {"rel", eq.release}, {"mute", eq.mute}, {"solo", eq.solo}});
        }
        app["eq"] = eqArr;
    }
    if (m_transport) app["bpm"] = m_transport->getBpm();
    project["settings"] = app;

    json perf;
    perf["macros"] = json::array();
    for (int i = 0; i < 8; i++) {
        perf["macros"].push_back({{"name", m_performance.macroNames[i]},
                                   {"value", m_performance.macros[i]},
                                   {"cc", m_performance.macroMidiCC[i]}});
    }
    perf["xy"] = json::array({m_performance.xyPad[0][0], m_performance.xyPad[0][1],
                              m_performance.xyPad[1][0], m_performance.xyPad[1][1]});
    perf["funcGens"] = json::array();
    for (int i = 0; i < 4; i++) {
        const auto& fg = m_performance.funcGens[i];
        perf["funcGens"].push_back({
            {"name", fg.name}, {"expr", fg.expression},
            {"minOut", fg.minOut}, {"maxOut", fg.maxOut}, {"clamp01", fg.clamp01}
        });
    }
    project["performance"] = perf;
    if (m_showControl) project["showControl"] = m_showControl->toJSON();
    if (m_presetManager) project["presets"] = m_presetManager->toJSON();
    if (m_outputManager) project["outputs"] = m_outputManager->toJSON();
    if (m_stageEngine) project["stageEngine"] = m_stageEngine->toJSON();
    if (m_stageOverlay) project["stageOverlay"] = m_stageOverlay->toJSON();
    if (m_midiFeedback) project["midiFeedback"] = m_midiFeedback->toJSON();
    if (m_dmxPatcher) project["dmxPatcher"] = m_dmxPatcher->toJSON();
    project["transitionType"] = m_transitionType;
    project["transitionDuration"] = m_transitionDuration;

    json scenes = json::array();
    for (const auto& s : m_scenes) {
        json js;
        s->toJSON(js);
        scenes.push_back(js);
    }
    project["scenes"] = scenes;
    Scene::setPathBase("");
    return project;
}

static bool readProjectFile(const std::string& path, json& out, std::string& error) {
    std::ifstream file(fs::u8path(path), std::ios::binary);
    if (!file.is_open()) { error = "Cannot open file"; return false; }
    try {
        file >> out;
    } catch (const json::exception& e) {
        error = std::string("Not a valid project file: ") + e.what();
        return false;
    }
    if (!out.is_object() || !out.contains("scenes") || !out["scenes"].is_array() || out["scenes"].empty()) {
        error = "The file contains no scenes";
        return false;
    }
    if (out.value("version", 1) > Application::kProjectVersion) {
        std::cerr << "[App] Project was saved by a newer version, loading anyway" << std::endl;
    }
    return true;
}

std::vector<std::unique_ptr<Scene>> Application::scenesFromJSON(const json& project, const std::string& baseDir) {
    Scene::setPathBase(baseDir);
    std::vector<std::unique_ptr<Scene>> scenes;
    for (const auto& js : project["scenes"]) {
        auto scene = std::make_unique<Scene>();
        scene->fromJSON(js, m_config.renderWidth, m_config.renderHeight);
        scenes.push_back(std::move(scene));
    }
    Scene::setPathBase("");
    return scenes;
}

bool Application::loadProject(const std::string& path) {
    std::cout << "[App] Loading project: " << path << std::endl;
    json project;
    std::string error;
    if (!readProjectFile(path, project, error)) {
        std::cerr << "[App] " << error << ": " << path << std::endl;
        if (m_uiManager) m_uiManager->showMessage("Open Project", error + "\n" + path);
        return false;
    }

    const std::string baseDir = fs::absolute(fs::u8path(path)).parent_path().u8string();
    if (m_uiManager) m_uiManager->clearSelection();
    m_currentScene = nullptr;
    m_scenes.clear();
    m_scenes = scenesFromJSON(project, baseDir);

    int current = project.value("currentScene", 0);
    m_currentScene = m_scenes[std::clamp(current, 0, getSceneCount() - 1)].get();

    if (project.contains("settings") && project["settings"].is_object()) {
        const json& st = project["settings"];
        if (m_audioCapture && m_audioCapture->isAvailable() && st.contains("audioDevice") && st["audioDevice"].is_string()) {
            const std::string want = st["audioDevice"].get<std::string>();
            if (want != m_audioCapture->getCurrentDeviceName()) {
                for (const auto& dev : m_audioCapture->getDeviceList())
                    if (dev.name == want) { m_audioCapture->startCapture(dev.index); break; }
            }
        }
        if (m_audioCapture && st.contains("audioGain")) m_audioCapture->setGain(st.value("audioGain", 1.0f));
        if (m_audioAnalyzer && st.contains("audioSmoothing")) m_audioAnalyzer->setSmoothing(st.value("audioSmoothing", 0.6f));
        if (m_audioAnalyzer && st.contains("audioRange")) m_audioAnalyzer->setDynamicRange(st.value("audioRange", 70.0f));
        if (m_audioAnalyzer) {
            m_audioAnalyzer->setAutoGain(st.value("autoGain", false));
            m_audioAnalyzer->setAutoGainTarget(st.value("autoGainTarget", 0.55f));
            m_audioAnalyzer->setAutoBpmSync(st.value("autoBpmSync", false));
        }
        if (m_audioAnalyzer && st.contains("eq") && st["eq"].is_array()) {
            for (int b = 0; b < 8 && b < int(st["eq"].size()); b++) {
                const auto& jeq = st["eq"][b];
                auto& eq = m_audioAnalyzer->getEqConfig(b);
                eq.gain = jeq.value("gain", 1.0f);
                eq.threshold = jeq.value("thr", 0.0f);
                eq.attack = jeq.value("atk", 0.0f);
                eq.release = jeq.value("rel", 0.25f);
                eq.mute = jeq.value("mute", false);
                eq.solo = jeq.value("solo", false);
            }
        } else if (m_audioAnalyzer) {
            m_audioAnalyzer->resetEq();
        }
        if (m_transport && st.contains("bpm")) m_transport->setBpm(st.value("bpm", 120.0f));
    }
    if (project.contains("performance") && project["performance"].is_object()) {
        const json& pf = project["performance"];
        if (pf.contains("macros") && pf["macros"].is_array()) {
            for (size_t i = 0; i < 8 && i < pf["macros"].size(); i++) {
                const auto& m = pf["macros"][i];
                m_performance.macroNames[i] = m.value("name", "Macro " + std::to_string(i + 1));
                m_performance.macros[i] = m.value("value", 0.5f);
                m_performance.macroMidiCC[i] = m.value("cc", -1);
            }
        }
        if (pf.contains("xy") && pf["xy"].is_array() && pf["xy"].size() >= 4) {
            m_performance.xyPad[0][0] = pf["xy"][0].get<float>();
            m_performance.xyPad[0][1] = pf["xy"][1].get<float>();
            m_performance.xyPad[1][0] = pf["xy"][2].get<float>();
            m_performance.xyPad[1][1] = pf["xy"][3].get<float>();
        }
        if (pf.contains("funcGens") && pf["funcGens"].is_array()) {
            for (size_t i = 0; i < 4 && i < pf["funcGens"].size(); i++) {
                const auto& jfg = pf["funcGens"][i];
                auto& fg = m_performance.funcGens[i];
                fg.name = jfg.value("name", fg.name);
                fg.expression = jfg.value("expr", fg.expression);
                fg.minOut = jfg.value("minOut", 0.0f);
                fg.maxOut = jfg.value("maxOut", 1.0f);
                fg.clamp01 = jfg.value("clamp01", true);
            }
        }
    }
    if (m_showControl && project.contains("showControl")) m_showControl->fromJSON(project["showControl"]);
    if (m_presetManager && project.contains("presets")) m_presetManager->fromJSON(project["presets"]);
    if (m_outputManager && project.contains("outputs")) {
        m_outputManager->fromJSON(project["outputs"], m_window ? m_window->getHandle() : nullptr);
    }
    if (m_stageEngine && project.contains("stageEngine")) m_stageEngine->fromJSON(project["stageEngine"]);
    if (m_stageOverlay && project.contains("stageOverlay")) m_stageOverlay->fromJSON(project["stageOverlay"]);
    if (m_midiFeedback && project.contains("midiFeedback")) m_midiFeedback->fromJSON(project["midiFeedback"]);
    if (m_dmxPatcher && project.contains("dmxPatcher")) m_dmxPatcher->fromJSON(project["dmxPatcher"]);
    m_transitionType = project.value("transitionType", 1);
    m_transitionDuration = project.value("transitionDuration", 0.6f);

    m_projectPath = path;
    if (m_presetManager) m_presetManager->setActiveTimestamp(path);
    addRecentProject(path);
    markSaved();
    if (m_undoHistory) {
        m_undoHistory->clear();
        m_undoHistory->push("Open Project", buildProjectJSON("").dump());
    }
    std::cout << "[App] Project loaded: " << m_scenes.size() << " scene(s)" << std::endl;
    return true;
}

int Application::importProject(const std::string& path) {
    json project;
    std::string error;
    if (!readProjectFile(path, project, error)) {
        if (m_uiManager) m_uiManager->showMessage("Import", error + "\n" + path);
        return 0;
    }
    auto scenes = scenesFromJSON(project, fs::absolute(fs::u8path(path)).parent_path().u8string());
    int added = 0;
    for (auto& sc : scenes) {
        // Scene modules refer to scenes by name, so keep names unique
        std::string base = sc->getName(), name = base;
        for (int n = 2; findScene(name); n++) name = base + " (" + std::to_string(n) + ")";
        sc->setName(name);
        m_scenes.push_back(std::move(sc));
        added++;
    }
    std::cout << "[App] Imported " << added << " scene(s) from " << path << std::endl;
    return added;
}

bool Application::saveProject(const std::string& path) {
    if (!canSaveProjects()) {
        if (m_uiManager) m_uiManager->showMessage("Save", "Saving is disabled in this build.");
        return false;
    }

    const std::string baseDir = fs::absolute(fs::u8path(path)).parent_path().u8string();
    json project = buildProjectJSON(baseDir);

    // Write a temp file first so a crash never leaves a half-written project
    const fs::path target = fs::u8path(path);
    const fs::path tmp = fs::u8path(path + ".tmp");
    {
        std::ofstream file(tmp, std::ios::binary | std::ios::trunc);
        if (!file.is_open()) {
            if (m_uiManager) m_uiManager->showMessage("Save", "Cannot write: " + path);
            return false;
        }
        file << project.dump(2);
        if (!file.good()) return false;
    }
    std::error_code ec;
    fs::rename(tmp, target, ec);
    if (ec) {
        fs::remove(target, ec);
        fs::rename(tmp, target, ec);
        if (ec) {
            if (m_uiManager) m_uiManager->showMessage("Save", "Cannot replace: " + path);
            return false;
        }
    }

    m_projectPath = path;
    addRecentProject(path);
    markSaved();
    std::cout << "[App] Project saved: " << path << std::endl;
    return true;
}

void Application::newProject() {
    if (m_uiManager) m_uiManager->clearSelection();
    m_currentScene = nullptr;
    m_scenes.clear();
    m_projectPath.clear();
    createNewScene("Scene 0", true);
    markSaved();
    if (m_undoHistory) {
        m_undoHistory->clear();
        m_undoHistory->push("New Project", buildProjectJSON("").dump());
    }
}

void Application::pushUndo(const std::string& label) {
    if (!m_undoHistory) return;
    m_undoHistory->push(label, buildProjectJSON("").dump());
}

bool Application::applySnapshotJson(const std::string& snapshot) {
    json project = json::parse(snapshot, nullptr, false);
    if (project.is_discarded() || !project.contains("scenes")) return false;
    if (m_uiManager) m_uiManager->clearSelection();
    m_currentScene = nullptr;
    m_scenes.clear();
    m_scenes = scenesFromJSON(project, "");
    if (m_scenes.empty()) createNewScene("Scene 0", false);
    int cur = project.value("currentScene", 0);
    m_currentScene = m_scenes[std::clamp(cur, 0, getSceneCount() - 1)].get();
    return true;
}

bool Application::undo() {
    if (!m_undoHistory) return false;
    if (const UndoEntry* e = m_undoHistory->undo()) return applySnapshotJson(e->snapshotJson);
    return false;
}

bool Application::redo() {
    if (!m_undoHistory) return false;
    if (const UndoEntry* e = m_undoHistory->redo()) return applySnapshotJson(e->snapshotJson);
    return false;
}

bool Application::jumpToUndo(int index) {
    if (!m_undoHistory) return false;
    if (const UndoEntry* e = m_undoHistory->jumpTo(index)) return applySnapshotJson(e->snapshotJson);
    return false;
}

bool Application::saveQuickPresetSlot(int slotIndex) {
    if (!m_presetManager || slotIndex < 0 || slotIndex >= PresetManager::kSlotCount) return false;
    auto& s = m_presetManager->slot(slotIndex);
    if (m_currentScene) s.name = m_currentScene->getName();
    s.snapshotJson = buildProjectJSON("").dump();
    if (m_uiManager) m_uiManager->setStatusText("Saved Quick Preset F" + std::to_string(slotIndex + 1));
    return true;
}

bool Application::loadQuickPresetSlot(int slotIndex) {
    if (!m_presetManager || slotIndex < 0 || slotIndex >= PresetManager::kSlotCount) return false;
    const auto& s = m_presetManager->slot(slotIndex);
    if (!s.filePath.empty()) return hotLoadPresetFile(s.filePath);
    if (s.snapshotJson.empty()) return false;
    bool ok = applySnapshotJson(s.snapshotJson);
    if (ok && m_uiManager) m_uiManager->setStatusText("Loaded Quick Preset F" + std::to_string(slotIndex + 1));
    return ok;
}

bool Application::hotLoadPresetFile(const std::string& path) {
    json project;
    std::string error;
    if (!readProjectFile(path, project, error)) {
        if (m_uiManager) m_uiManager->setStatusText("Preset load failed: " + error);
        return false;
    }
    const std::string baseDir = fs::absolute(fs::u8path(path)).parent_path().u8string();
    if (m_uiManager) m_uiManager->clearSelection();
    m_prevScene = nullptr;
    m_transitionProgress = 1.0f;
    m_currentScene = nullptr;
    m_scenes.clear();
    m_scenes = scenesFromJSON(project, baseDir);
    if (m_scenes.empty()) createNewScene("Scene 0", false);
    int cur = project.value("currentScene", 0);
    m_currentScene = m_scenes[std::clamp(cur, 0, getSceneCount() - 1)].get();
    m_projectPath = path;
    if (m_presetManager) m_presetManager->setActiveTimestamp(path);
    if (m_uiManager) m_uiManager->setStatusText("Hot-loaded preset: " + fs::u8path(path).filename().u8string());
    return true;
}

bool Application::savePresetToDisk(const std::string& name) {
    if (!m_presetManager) return false;
    std::string outPath;
    bool ok = m_presetManager->saveDiskPreset(name, buildProjectJSON("").dump(2), outPath);
    if (ok && m_uiManager) m_uiManager->setStatusText("Saved preset: " + outPath);
    return ok;
}

bool Application::fireCue(int cueIndex) {
    if (!m_stageEngine) return false;
    auto& cues = m_stageEngine->cues();
    if (cueIndex < 0 || cueIndex >= int(cues.size())) return false;
    const CueItem& cue = cues[cueIndex];
    m_stageEngine->activeCueIndex() = cueIndex;

    if (cue.presetSlot >= 0) loadQuickPresetSlot(cue.presetSlot);
    if (!cue.sceneName.empty()) {
        for (int i = 0; i < getSceneCount(); i++) {
            if (getScene(i) && getScene(i)->getName() == cue.sceneName) {
                m_transitionType = std::clamp(cue.transitionType, 0, 4);
                m_transitionDuration = std::clamp(cue.transitionDur, 0.0f, 5.0f);
                if (m_stageEngine->deck().enabled) {
                    m_stageEngine->deck().deckB = i;
                    m_stageEngine->startAutoFade(1.0f, std::max(0.05f, cue.transitionDur));
                } else {
                    switchScene(i, cue.transitionDur > 0.01f);
                }
                break;
            }
        }
    }
    if (cue.bpmOverride >= 20.0f && m_transport) m_transport->setBpm(cue.bpmOverride);
    if (!cue.bannerText.empty() && m_stageOverlay) {
        m_stageOverlay->config().bannerTitle = cue.bannerText;
        m_stageOverlay->config().showBanner = true;
        m_stageOverlay->config().enabled = true;
    }
    if (m_uiManager) m_uiManager->setStatusText("Fired cue: " + cue.name);
    return true;
}

bool Application::fireNextCue() {
    if (!m_stageEngine || m_stageEngine->cues().empty()) return false;
    int next = (m_stageEngine->activeCueIndex() + 1) % int(m_stageEngine->cues().size());
    return fireCue(next);
}

bool Application::hasAutosaveRecovery() const {
    return !m_autosaveFoundPath.empty();
}

bool Application::recoverAutosave() {
    if (m_autosaveFoundPath.empty()) return false;
    std::string p = m_autosaveFoundPath;
    m_autosaveFoundPath.clear();
    bool ok = loadProject(p);
    m_projectPath.clear(); // recovered buffer is unsaved until user saves
    if (ok && m_uiManager) m_uiManager->setStatusText("Recovered autosave snapshot");
    return ok;
}

void Application::discardAutosave() {
    if (m_autosaveFoundPath.empty()) return;
    std::error_code ec;
    fs::remove(fs::u8path(m_autosaveFoundPath), ec);
    m_autosaveFoundPath.clear();
}

bool Application::loadTemplate(int templateIndex) {
    if (m_uiManager) m_uiManager->clearSelection();
    m_currentScene = nullptr;
    m_scenes.clear();
    m_projectPath.clear();

    Scene* sc = createNewScene("Scene 0", false);
    ModuleGraph* g = sc->getModuleGraph();
    Module* out = sc->ensureOutputNode(m_config.renderWidth, m_config.renderHeight);

    auto spawn = [&](const std::string& id, float x, float y) -> Module* {
        float pos[2] = {x, y};
        ModuleRegistryEntry e; e.name = e.typeId = id;
        return addModule(e, nullptr, pos);
    };

    if (templateIndex == 0) {
        populateDefaultScene(sc);
    } else if (templateIndex == 1) {
        Module* fl = spawn("Fluid", 0, 0);
        Module* bl = spawn("Bloom", 280, 0);
        Module* cr = spawn("ColorRamp", 560, 0);
        if (fl && bl) g->connect(fl, bl, 0);
        if (bl && cr) g->connect(bl, cr, 0);
        if (cr) g->connect(cr, out, 0);
        out->editorX = 840; out->editorY = 0;
        if (fl) if (auto* p = fl->getParameter("Splat Force")) { p->link.source = LinkSource::Bass; p->link.min = 0.6f; p->link.max = 2.8f; }
    } else if (templateIndex == 2) {
        Module* rd = spawn("ReactionDiffusion", 0, 0);
        Module* ka = spawn("Kaleidoscope", 280, 0);
        Module* hs = spawn("HueSaturation", 560, 0);
        if (rd && ka) g->connect(rd, ka, 0);
        if (ka && hs) g->connect(ka, hs, 0);
        if (hs) g->connect(hs, out, 0);
        out->editorX = 840; out->editorY = 0;
        if (hs) if (auto* p = hs->getParameter("hue")) { p->link.source = LinkSource::Time; p->link.speed = 0.1f; p->link.min = -1.0f; p->link.max = 1.0f; }
    } else if (templateIndex == 3) {
        Module* rib = spawn("AudioRibbon", 0, 0);
        Module* rot = spawn("RotateAxis", 280, 0);
        Module* bl = spawn("Bloom", 560, 0);
        if (rib && rot) g->connect(rib, rot, 0);
        if (rot && bl) g->connect(rot, bl, 0);
        if (bl) g->connect(bl, out, 0);
        out->editorX = 840; out->editorY = 0;
        if (rot) if (auto* p = rot->getParameter("Angle")) { p->link.source = LinkSource::Time; p->link.speed = 0.08f; p->link.min = 0.0f; p->link.max = 360.0f; }
    } else if (templateIndex == 4) {
        Module* mb = spawn("Metaballs", 0, 0);
        Module* fb = spawn("Feedback", 280, 0);
        Module* lut = spawn("LUT", 560, 0);
        if (mb && fb) g->connect(mb, fb, 0);
        if (fb && lut) g->connect(fb, lut, 0);
        if (lut) g->connect(lut, out, 0);
        out->editorX = 840; out->editorY = 0;
        if (lut) if (auto* p = lut->getParameter("Built-in Look")) p->intValue = 2;
    } else if (templateIndex == 5) {
        Module* pr = spawn("Primitives3D", 0, 0);
        Module* px = spawn("ProximityLines", 0, 260);
        Module* dt = spawn("DepthTest", 280, 0);
        Module* bl = spawn("Bloom", 560, 0);
        if (pr && dt) g->connect(pr, dt, 0);
        if (px && bl) g->connect(px, out, 1);
        if (dt && bl) g->connect(dt, bl, 0);
        if (bl) g->connect(bl, out, 0);
        out->editorX = 840; out->editorY = 0;
    } else {
        Module* at = spawn("AudioTexture", 0, 0);
        Module* cv = spawn("Curves", 280, 0);
        Module* pj = spawn("Projection", 560, 0);
        if (at && cv) g->connect(at, cv, 0);
        if (cv && pj) g->connect(cv, pj, 0);
        if (pj) g->connect(pj, out, 0);
        out->editorX = 840; out->editorY = 0;
    }

    if (m_undoHistory) {
        m_undoHistory->clear();
        m_undoHistory->push("Load Template", buildProjectJSON("").dump());
    }
    markSaved();
    return true;
}

bool Application::startRecording(const std::string& path, int fps) {
    if (!m_videoRecorder) return false;
    m_recordAccum = 0.0;
    return m_videoRecorder->start(path, m_config.renderWidth, m_config.renderHeight, fps);
}

void Application::stopRecording() {
    if (m_videoRecorder) m_videoRecorder->stop();
}

int Application::runValidateCLI() {
    std::cout << "[Validate] Checking: " << m_config.validatePath << std::endl;
    json project;
    std::string err;
    if (!readProjectFile(m_config.validatePath, project, err)) {
        std::cerr << "[Validate] FAIL: " << err << std::endl;
        return 1;
    }
    int issues = 0;
    for (const auto& sc : m_scenes) {
        for (const auto& m : sc->getModuleGraph()->getModules()) {
            if (dynamic_cast<MissingModule*>(m.get())) {
                std::cerr << "[Validate] Missing module in " << sc->getName() << ": " << m->getName() << std::endl;
                issues++;
            } else if (!m->isInitialized()) {
                std::cerr << "[Validate] Uninitialized module: " << m->getName() << std::endl;
                issues++;
            }
        }
    }
    std::cout << "[Validate] " << m_scenes.size() << " scene(s), " << issues << " issue(s)" << std::endl;
    return issues == 0 ? 0 : 1;
}

int Application::runOfflineRenderCLI() {
    if (!m_currentScene || !m_videoRecorder || !VideoRecorder::isAvailable()) {
        std::cerr << "[Render] VideoRecorder unavailable" << std::endl;
        return 1;
    }
    const int fps = std::clamp(m_config.renderFPS, 1, 120);
    const int totalFrames = std::max(1, int(std::round(m_config.renderDuration * fps)));
    if (!m_videoRecorder->start(m_config.renderOutPath, m_config.renderWidth, m_config.renderHeight, fps)) {
        std::cerr << "[Render] Failed: " << m_videoRecorder->getLastError() << std::endl;
        return 1;
    }
    m_transport->rewind();
    m_transport->play();
    const float dt = 1.0f / float(fps);
    for (int f = 0; f < totalFrames; f++) {
        m_renderer->beginFrame();
        m_transport->tick(dt);
        m_audioAnalyzer->update(dt);
        evaluateMathFunctionGens();
        RenderContext ctx;
        ctx.transportSeconds = static_cast<float>(m_transport->getSeconds());
        ctx.transportPlaying = true;
        ctx.imageLumaOut = &m_imageLuma;
        ctx.imageMotionOut = &m_imageMotion;
        ctx.findScene = [this](const std::string& n) { return findScene(n); };
        m_currentScene->render(m_renderer.get(), buildLiveAudioFrame(), ctx);
        RenderTarget::unbind();
        m_videoRecorder->writeFrameFromTexture(
            m_currentScene->getOutputTexture(),
            m_currentScene->getOutputWidth(),
            m_currentScene->getOutputHeight());
        m_renderer->endFrame();
    }
    m_videoRecorder->stop();
    return 0;
}

int Application::runFrameExportCLI() {
    if (!m_currentScene) return 1;
    std::error_code ec;
    fs::create_directories(fs::u8path(m_config.frameOutDir), ec);
    std::vector<double> times;
    std::stringstream ss(m_config.frameTimesArg);
    std::string tok;
    while (std::getline(ss, tok, ',')) {
        try { times.push_back(std::stod(tok)); } catch (...) {}
    }
    if (times.empty()) times.push_back(0.0);
    for (size_t i = 0; i < times.size(); i++) {
        m_transport->seekSeconds(times[i]);
        m_renderer->beginFrame();
        m_audioAnalyzer->update(1.0f / 60.0f);
        evaluateMathFunctionGens();
        RenderContext ctx;
        ctx.transportSeconds = static_cast<float>(m_transport->getSeconds());
        ctx.transportPlaying = true;
        ctx.findScene = [this](const std::string& n) { return findScene(n); };
        m_currentScene->render(m_renderer.get(), buildLiveAudioFrame(), ctx);
        RenderTarget::unbind();
        char name[64];
        std::snprintf(name, sizeof(name), "frame_%03zu.png", i);
        fs::path outP = fs::u8path(m_config.frameOutDir) / name;
        m_renderer->saveTexturePNG(m_currentScene->getOutputTexture(),
                                   m_currentScene->getOutputWidth(),
                                   m_currentScene->getOutputHeight(), outP.u8string());
        m_renderer->endFrame();
    }
    return 0;
}

size_t Application::projectHash() const {
    return std::hash<std::string>{}(buildProjectJSON("").dump());
}

void Application::markSaved() {
    m_savedHash = projectHash();
    m_dirty = false;
    m_dirtyCheckTimer = 0.0f;
    updateTitle();
}

void Application::updateDirtyState(float dt) {
    m_dirtyCheckTimer += dt;
    if (m_dirtyCheckTimer < 0.5f) return;
    m_dirtyCheckTimer = 0.0f;
    m_dirty = projectHash() != m_savedHash;
    updateTitle();
}

void Application::updateTitle() {
    if (!m_window) return;
    std::string name = m_projectPath.empty() ? "(Untitled)" : fs::u8path(m_projectPath).filename().u8string();
    std::string scene = m_currentScene ? m_currentScene->getName() : "";
    std::string title = (m_dirty ? "*" : "") + name + " - Editor - " + scene;
    if (title != m_lastTitle) {
        m_window->setTitle(title);
        m_lastTitle = title;
    }
}

static fs::path settingsFile() {
#ifdef _WIN32
    const char* appdata = std::getenv("APPDATA");
    fs::path dir = appdata ? fs::u8path(appdata) / "Fractal" : fs::path(".");
#else
    const char* home = std::getenv("HOME");
    fs::path dir = home ? fs::u8path(home) / ".config" / "Fractal" : fs::path(".");
#endif
    std::error_code ec;
    fs::create_directories(dir, ec);
    return dir / "settings.json";
}

void Application::loadUserSettings() {
    std::ifstream f(settingsFile());
    if (!f) return;
    json j = json::parse(f, nullptr, false);
    if (j.is_discarded() || !j.is_object()) return;
    m_recentProjects.clear();
    if (j.contains("recent") && j["recent"].is_array())
        for (const auto& r : j["recent"]) if (r.is_string()) m_recentProjects.push_back(r.get<std::string>());
}

void Application::saveUserSettings() const {
    json j;
    j["recent"] = m_recentProjects;
    std::ofstream f(settingsFile());
    if (f) f << j.dump(2);
}

void Application::addRecentProject(const std::string& path) {
    std::string abs = fs::absolute(fs::u8path(path)).u8string();
    m_recentProjects.erase(std::remove(m_recentProjects.begin(), m_recentProjects.end(), abs), m_recentProjects.end());
    m_recentProjects.insert(m_recentProjects.begin(), abs);
    if (m_recentProjects.size() > 8) m_recentProjects.resize(8);
    saveUserSettings();
}

// ---------------------------------------------------------------------------
// Audio
// ---------------------------------------------------------------------------

bool Application::selectAudioDevice(int deviceIndex) {
    if (!m_audioCapture || !m_audioCapture->isAvailable()) return false;
    bool ok = m_audioCapture->startCapture(deviceIndex);
    if (!ok && m_uiManager) m_uiManager->showMessage("Audio", "Could not open that audio device.");
    return ok;
}

bool Application::selectSystemAudio(const std::string& endpointId) {
    if (!m_audioCapture || !AudioCapture::isSystemLoopbackSupported()) {
        if (m_uiManager) m_uiManager->showMessage("Audio", "System audio loopback is only supported on Windows (WASAPI).");
        return false;
    }
    bool ok = m_audioCapture->startSystemLoopback(endpointId);
    if (!ok && m_uiManager) m_uiManager->showMessage("Audio", "Could not open WASAPI system loopback on that playback device.");
    return ok;
}

} // namespace Fractal
