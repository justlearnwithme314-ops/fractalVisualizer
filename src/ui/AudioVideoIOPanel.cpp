// AudioVideoIOPanel.cpp - Unified Audio & Video Input / Output Manager

#include "ui/AudioVideoIOPanel.h"
#include "audio/AudioAnalyzer.h"
#include "audio/AudioCapture.h"
#include "core/Application.h"
#include "core/ModuleFactory.h"
#include "core/ModuleGraph.h"
#include "core/OutputWindowManager.h"
#include "core/Platform.h"
#include "core/Renderer.h"
#include "core/Scene.h"
#include "core/Window.h"
#include "modules/MediaModules.h"
#include "modules/Module.h"
#include "modules/SpoutBridge.h"
#include "ui/UIManager.h"
#include "video/VideoRecorder.h"
#include "video/YouTubeStream.h"

#include <imgui.h>
#include <algorithm>
#include <cstdio>
#include <filesystem>

namespace fs = std::filesystem;

namespace Fractal {

static const char* kVideoFileFilter =
    "Video Files (*.mp4;*.mov;*.mkv;*.avi;*.webm;*.wmv;*.m4v)|*.mp4;*.mov;*.mkv;*.avi;*.webm;*.wmv;*.m4v|All files|*.*";
static const char* kImageFileFilter =
    "Image Files (*.png;*.jpg;*.jpeg;*.bmp;*.tga;*.gif)|*.png;*.jpg;*.jpeg;*.bmp;*.tga;*.gif|All files|*.*";

static bool isMediaInputType(const std::string& t) {
    return t == "VideoFile" || t == "VideoFolder" || t == "VideoStream" ||
           t == "VideoCapture" || t == "VideoCaptureDS" ||
           t == "SpoutReceiver" || t == "ImageFile" ||
           t == "ImageFolder" || t == "JpegFolder";
}

void AudioVideoIOPanel::refreshAll(Application& app) {
    if (AudioCapture* cap = app.getAudioCapture()) {
        m_loopbackDevices = cap->getLoopbackDeviceList();
        m_captureDevices = cap->getDeviceList();
    } else {
        m_loopbackDevices.clear();
        m_captureDevices.clear();
    }

    m_videoCaptureDevices.clear();
#ifdef FRACTAL_HAS_FFMPEG
    m_videoCaptureDevices = YouTubeStream::listCaptureDevices();
#endif

    m_spoutSenders.clear();
    if (SpoutBridge::available()) {
        SpoutBridge probe;
        m_spoutSenders = probe.senders();
    }
    m_cacheInitialized = true;
}

void AudioVideoIOPanel::render(Application& app, bool& open) {
    if (!open) return;
    if (!m_cacheInitialized) refreshAll(app);

    if (!ImGui::Begin("Audio & Video I/O Manager", &open)) {
        ImGui::End();
        return;
    }

    if (ImGui::Button("Refresh All Devices")) {
        refreshAll(app);
    }
    ImGui::SameLine();
    if (AudioCapture* cap = app.getAudioCapture(); cap && cap->isCapturing()) {
        ImGui::TextColored(ImVec4(0.35f, 0.92f, 0.45f, 1.0f),
                           "Audio: %s (%d Hz)", cap->getCurrentDeviceName().c_str(), cap->getSampleRate());
    } else {
        ImGui::TextDisabled("Audio: Inactive");
    }

    ImGui::Separator();
    if (ImGui::BeginTabBar("##avIOTabs")) {
        if (ImGui::BeginTabItem("Audio Input")) {
            renderAudioTab(app);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Video Inputs")) {
            renderVideoInputTab(app);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Video Outputs & Projectors")) {
            renderVideoOutputTab(app);
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    ImGui::End();
}

void AudioVideoIOPanel::renderAudioTab(Application& app) {
    AudioCapture* cap = app.getAudioCapture();
    AudioAnalyzer* an = app.getAudioAnalyzer();

    if (!cap || !cap->isAvailable()) {
        ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "No audio backend available.");
        return;
    }

    // Quick controls + live meter
    const bool sysDefaultActive = cap->isCapturing() && cap->isLoopbackCapturing() && cap->getCurrentEndpointId().empty();
    if (sysDefaultActive) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.16f, 0.58f, 0.28f, 1.0f));
    if (AudioCapture::isSystemLoopbackSupported()) {
        if (ImGui::Button("Use System Sound (Default Output)")) {
            app.selectSystemAudio("");
        }
    } else {
        ImGui::BeginDisabled();
        ImGui::Button("Use System Sound (Windows WASAPI Only)");
        ImGui::EndDisabled();
    }
    if (sysDefaultActive) ImGui::PopStyleColor();

    ImGui::SameLine();
    if (ImGui::Button("Stop Audio")) {
        cap->stopCapture();
    }
    ImGui::SameLine();
    if (ImGui::Button("Refresh Audio")) {
        m_loopbackDevices = cap->getLoopbackDeviceList();
        m_captureDevices = cap->getDeviceList();
    }

    if (an) {
        ImGui::Spacing();
        float vol = an->getVolume();
        float peak = cap->getPeakLevel();
        ImGui::ProgressBar(std::clamp(vol, 0.0f, 1.0f), ImVec2(170, 14), "Vol");
        ImGui::SameLine();
        ImGui::ProgressBar(std::clamp(peak, 0.0f, 1.0f), ImVec2(140, 14), "Peak");
        ImGui::SameLine();
        ImGui::TextColored(an->isBeatDetected() ? ImVec4(1.0f, 0.55f, 0.15f, 1.0f) : ImVec4(0.45f, 0.45f, 0.48f, 1.0f),
                           an->isBeatDetected() ? "[BEAT]" : "[    ]");

        float bands[8];
        for (int b = 0; b < 8; b++) bands[b] = an->getBand(b);
        ImGui::PlotHistogram("##audioBands", bands, 8, 0, "8-Band Spectrum", 0.0f, 1.0f, ImVec2(-1, 50));
    }

    ImGui::Separator();
    ImGui::TextUnformatted("Signal Conditioning");
    float gain = cap->getGain();
    if (ImGui::SliderFloat("Input Gain", &gain, 0.0f, 8.0f, "%.2f")) cap->setGain(gain);
    if (an) {
        float smoothing = an->getSmoothing();
        if (ImGui::SliderFloat("FFT Smoothing", &smoothing, 0.0f, 0.98f, "%.2f")) an->setSmoothing(smoothing);
        float range = an->getDynamicRange();
        if (ImGui::SliderFloat("Dynamic Range (dB)", &range, 30.0f, 120.0f, "%.0f")) an->setDynamicRange(range);
        if (ImGui::SmallButton("Reset Conditioning")) {
            cap->setGain(1.0f);
            an->setSmoothing(0.6f);
            an->setDynamicRange(70.0f);
        }
    }

    ImGui::Separator();
    if (AudioCapture::isSystemLoopbackSupported()) {
        ImGui::TextColored(ImVec4(0.45f, 0.85f, 1.0f, 1.0f), "System Playback Outputs (WASAPI Loopback - No Virtual Cable Needed)");
        for (size_t i = 0; i < m_loopbackDevices.size(); i++) {
            const auto& dev = m_loopbackDevices[i];
            const bool active = cap->isCapturing() && cap->isLoopbackCapturing() &&
                                (dev.endpointId.empty() ? cap->getCurrentEndpointId().empty()
                                                        : dev.endpointId == cap->getCurrentEndpointId());
            ImGui::PushID(static_cast<int>(i) + 1000);
            std::string label = dev.name + (dev.isDefault && !dev.endpointId.empty() ? " [Windows Default]" : "");
            if (ImGui::Selectable(label.c_str(), active)) {
                app.selectSystemAudio(dev.endpointId);
            }
            ImGui::PopID();
        }
        ImGui::Spacing();
    }

    ImGui::TextColored(ImVec4(0.45f, 0.85f, 1.0f, 1.0f), "Hardware Microphones & Line-In Devices (PortAudio)");
    if (m_captureDevices.empty()) {
        ImGui::TextDisabled("No hardware capture devices detected (or built without PortAudio).");
    } else {
        for (size_t i = 0; i < m_captureDevices.size(); i++) {
            const auto& dev = m_captureDevices[i];
            const bool active = cap->isCapturing() && !cap->isLoopbackCapturing() && dev.index == cap->getCurrentDevice();
            ImGui::PushID(static_cast<int>(i) + 2000);
            std::string label = dev.name + "  [" + dev.hostApi + "]" + (dev.isDefault ? " (default)" : "");
            if (ImGui::Selectable(label.c_str(), active)) {
                app.selectAudioDevice(dev.index);
            }
            ImGui::PopID();
        }
    }
}

void AudioVideoIOPanel::renderVideoInputTab(Application& app) {
    UIManager* ui = app.getUIManager();
    Module* selected = ui ? ui->getSelectedModule() : nullptr;

    ImGui::TextUnformatted("Quick-Add Media & Stream Sources");
    if (ImGui::Button("+ Video File...")) {
        std::string path = Platform::openFileDialog("Open Video File", kVideoFileFilter);
        if (!path.empty()) {
            app.pushUndo("Add VideoFile");
            ModuleRegistryEntry e;
            e.name = e.typeId = "VideoFile";
            e.path = path;
            if (Module* m = app.addModule(e, selected)) {
                if (ui) ui->setSelectedModule(m);
            }
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("+ Image File...")) {
        std::string path = Platform::openFileDialog("Open Image File", kImageFileFilter);
        if (!path.empty()) {
            app.pushUndo("Add ImageFile");
            ModuleRegistryEntry e;
            e.name = e.typeId = "ImageFile";
            e.path = path;
            if (Module* m = app.addModule(e, selected)) {
                if (ui) ui->setSelectedModule(m);
            }
        }
    }

    ImGui::SetNextItemWidth(-165);
    bool enterUrl = ImGui::InputTextWithHint("##ioStreamUrl", "Video / YouTube / RTSP URL...", m_streamUrl, sizeof(m_streamUrl),
                                             ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::SameLine();
    const bool streamOk = StreamModule::isAvailable();
    if (!streamOk) ImGui::BeginDisabled();
    if ((ImGui::Button("+ Add Stream", ImVec2(155, 0)) || (enterUrl && streamOk)) && m_streamUrl[0]) {
        app.pushUndo("Add VideoStream");
        if (Module* m = app.addStreamModule(m_streamUrl, selected)) {
            if (ui) ui->setSelectedModule(m);
            m_streamUrl[0] = '\0';
        }
    }
    if (!streamOk) ImGui::EndDisabled();

    ImGui::Separator();
    ImGui::TextColored(ImVec4(0.45f, 0.85f, 1.0f, 1.0f), "Webcams & Capture Cards (DirectShow)");
    ImGui::SameLine();
    if (ImGui::SmallButton("Refresh##cams")) {
        m_videoCaptureDevices.clear();
#ifdef FRACTAL_HAS_FFMPEG
        m_videoCaptureDevices = YouTubeStream::listCaptureDevices();
#endif
    }
    if (!StreamModule::isAvailable()) {
        ImGui::TextDisabled("Built without FFmpeg - capture devices disabled.");
    } else if (m_videoCaptureDevices.empty()) {
        ImGui::TextDisabled("No DirectShow video capture devices found.");
    } else {
        for (size_t i = 0; i < m_videoCaptureDevices.size(); i++) {
            ImGui::PushID(static_cast<int>(i) + 3000);
            ImGui::BulletText("%s", m_videoCaptureDevices[i].c_str());
            ImGui::SameLine();
            if (ImGui::SmallButton("+ Add Camera")) {
                app.pushUndo("Add VideoCapture");
                ModuleRegistryEntry e;
                e.name = e.typeId = "VideoCapture";
                e.path = m_videoCaptureDevices[i];
                if (Module* m = app.addModule(e, selected)) {
                    if (ui) ui->setSelectedModule(m);
                }
            }
            ImGui::PopID();
        }
    }

    ImGui::Separator();
    ImGui::TextColored(ImVec4(0.45f, 0.85f, 1.0f, 1.0f), "Spout2 Video Senders");
    ImGui::SameLine();
    if (ImGui::SmallButton("Refresh##spout")) {
        m_spoutSenders.clear();
        if (SpoutBridge::available()) {
            SpoutBridge probe;
            m_spoutSenders = probe.senders();
        }
    }
    if (!SpoutBridge::available()) {
        ImGui::TextDisabled("Spout2 not enabled in this build.");
    } else if (m_spoutSenders.empty()) {
        ImGui::TextDisabled("No active Spout senders detected.");
        if (ImGui::SmallButton("+ Add Blank SpoutReceiver")) {
            app.pushUndo("Add SpoutReceiver");
            ModuleRegistryEntry e;
            e.name = e.typeId = "SpoutReceiver";
            if (Module* m = app.addModule(e, selected)) {
                if (ui) ui->setSelectedModule(m);
            }
        }
    } else {
        for (size_t i = 0; i < m_spoutSenders.size(); i++) {
            ImGui::PushID(static_cast<int>(i) + 4000);
            ImGui::BulletText("%s", m_spoutSenders[i].c_str());
            ImGui::SameLine();
            if (ImGui::SmallButton("+ Receive")) {
                app.pushUndo("Add SpoutReceiver");
                ModuleRegistryEntry e;
                e.name = e.typeId = "SpoutReceiver";
                if (Module* m = app.addModule(e, selected)) {
                    if (auto* sn = m->getParameter("senderName")) sn->stringValue = m_spoutSenders[i];
                    if (auto* se = m->getParameter("Sender")) {
                        for (int k = 0; k < int(se->enumLabels.size()); k++) {
                            if (se->enumLabels[k] == m_spoutSenders[i]) {
                                se->intValue = k;
                                break;
                            }
                        }
                    }
                    if (ui) ui->setSelectedModule(m);
                }
            }
            ImGui::PopID();
        }
    }

    ImGui::Separator();
    ImGui::TextUnformatted("Active Media / Video Modules in Current Scene");
    if (Scene* sc = app.getCurrentScene()) {
        if (ImGui::BeginTable("##activeMediaInputs", 5, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
            ImGui::TableSetupColumn("Module", ImGuiTableColumnFlags_WidthStretch, 0.30f);
            ImGui::TableSetupColumn("Type", ImGuiTableColumnFlags_WidthFixed, 100.0f);
            ImGui::TableSetupColumn("Source", ImGuiTableColumnFlags_WidthStretch, 0.40f);
            ImGui::TableSetupColumn("State", ImGuiTableColumnFlags_WidthFixed, 95.0f);
            ImGui::TableSetupColumn("Edit", ImGuiTableColumnFlags_WidthFixed, 55.0f);
            ImGui::TableHeadersRow();

            int row = 0;
            for (const auto& mp : sc->getModuleGraph()->getModules()) {
                if (!isMediaInputType(mp->getTypeName())) continue;
                ImGui::PushID(row++);
                ImGui::TableNextRow();
                ImGui::TableNextColumn(); ImGui::TextUnformatted(mp->getName().c_str());
                ImGui::TableNextColumn(); ImGui::TextDisabled("%s", mp->getTypeName().c_str());
                ImGui::TableNextColumn();
                std::string detail;
                for (const char* pn : {"File", "Folder", "URL", "deviceName", "senderName"}) {
                    if (auto* prm = mp->getParameter(pn); prm && !prm->stringValue.empty()) {
                        detail = fs::u8path(prm->stringValue).filename().u8string();
                        if (detail.empty()) detail = prm->stringValue;
                        break;
                    }
                }
                ImGui::TextDisabled("%s", detail.empty() ? "-" : detail.c_str());

                ImGui::TableNextColumn();
                bool pwr = mp->isPowered();
                if (ImGui::Checkbox("On", &pwr)) mp->setPowered(pwr);
                ImGui::SameLine();
                bool byp = mp->isBypassed();
                if (ImGui::Checkbox("Byp", &byp)) mp->setBypassed(byp);

                ImGui::TableNextColumn();
                if (ImGui::SmallButton("Select")) {
                    if (ui) ui->setSelectedModule(mp.get());
                }
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
    }
}

void AudioVideoIOPanel::renderVideoOutputTab(Application& app) {
    OutputWindowManager* om = app.getOutputManager();
    GLFWwindow* mainWin = app.getWindow() ? app.getWindow()->getHandle() : nullptr;
    UIManager* ui = app.getUIManager();

    if (om) {
        auto mons = om->enumerateMonitors();
        ImGui::Text("Displays / Projectors Detected: %d", static_cast<int>(mons.size()));
        if (ImGui::Button("+ Add Output")) {
            OutputScreenConfig cfg;
            cfg.name = "Projector " + std::to_string(om->getOutputCount() + 1);
            cfg.monitorIndex = mons.size() > 1 ? 1 : -1;
            om->addOutput(cfg);
        }
        ImGui::SameLine();
        if (ImGui::Button("2-Projector Span")) om->setupDualProjectorSpan(mainWin);
        ImGui::SameLine();
        if (ImGui::Button("Identify")) om->triggerIdentify(3.0f);
        ImGui::SameLine();
        if (ImGui::Button("Close All")) om->closeAll(mainWin);

        if (om->getOutputCount() > 0 &&
            ImGui::BeginTable("##ioOutputsTable", 6, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
            ImGui::TableSetupColumn("Output", ImGuiTableColumnFlags_WidthFixed, 105.0f);
            ImGui::TableSetupColumn("Display", ImGuiTableColumnFlags_WidthStretch, 0.30f);
            ImGui::TableSetupColumn("Source", ImGuiTableColumnFlags_WidthStretch, 0.30f);
            ImGui::TableSetupColumn("Bright", ImGuiTableColumnFlags_WidthFixed, 70.0f);
            ImGui::TableSetupColumn("Mute", ImGuiTableColumnFlags_WidthFixed, 45.0f);
            ImGui::TableSetupColumn("Master", ImGuiTableColumnFlags_WidthFixed, 55.0f);
            ImGui::TableHeadersRow();

            for (int i = 0; i < om->getOutputCount(); i++) {
                OutputScreenConfig& c = om->getConfig(i);
                const bool isOpen = om->isOpen(i);
                ImGui::PushID(i);
                ImGui::TableNextRow();

                ImGui::TableNextColumn();
                if (isOpen) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.58f, 0.25f, 1.0f));
                std::string btnLabel = std::string(isOpen ? "LIVE: " : "Open: ") + c.name;
                if (ImGui::Button(btnLabel.c_str(), ImVec2(-1, 0))) {
                    if (isOpen) om->closeOutput(i, mainWin);
                    else om->openOutput(i, mainWin);
                }
                if (isOpen) ImGui::PopStyleColor();

                ImGui::TableNextColumn();
                std::string monLabel = (c.monitorIndex < 0 || c.monitorIndex >= int(mons.size()))
                    ? "Windowed"
                    : ("[" + std::to_string(c.monitorIndex) + "] " + mons[c.monitorIndex].name);
                ImGui::SetNextItemWidth(-1);
                if (ImGui::BeginCombo("##mon", monLabel.c_str())) {
                    if (ImGui::Selectable("Windowed", c.monitorIndex < 0)) {
                        c.monitorIndex = -1;
                        if (isOpen) om->openOutput(i, mainWin);
                    }
                    for (const auto& m : mons) {
                        std::string ml = "[" + std::to_string(m.index) + "] " + m.name +
                                         " (" + std::to_string(m.width) + "x" + std::to_string(m.height) + ")";
                        if (ImGui::Selectable(ml.c_str(), c.monitorIndex == m.index)) {
                            c.monitorIndex = m.index;
                            if (isOpen) om->openOutput(i, mainWin);
                        }
                    }
                    ImGui::EndCombo();
                }

                ImGui::TableNextColumn();
                std::string srcLabel = c.sourceScene.empty() ? "Main Master" : ("Scene: " + c.sourceScene);
                ImGui::SetNextItemWidth(-1);
                if (ImGui::BeginCombo("##src", srcLabel.c_str())) {
                    if (ImGui::Selectable("Main Master", c.sourceScene.empty())) c.sourceScene.clear();
                    for (int s = 0; s < app.getSceneCount(); s++) {
                        const std::string& sn = app.getScene(s)->getName();
                        if (ImGui::Selectable(("Scene: " + sn).c_str(), c.sourceScene == sn)) c.sourceScene = sn;
                    }
                    ImGui::EndCombo();
                }

                ImGui::TableNextColumn();
                ImGui::SetNextItemWidth(-1);
                ImGui::DragFloat("##bri", &c.brightness, 0.01f, 0.0f, 1.5f, "%.2f");

                ImGui::TableNextColumn();
                ImGui::Checkbox("##mut", &c.muted);

                ImGui::TableNextColumn();
                ImGui::Checkbox("##flw", &c.followMaster);
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Apply Master Dimmer / Blackout / Strobe to this output");

                ImGui::PopID();
            }
            ImGui::EndTable();
        }
        ImGui::TextDisabled("For Keystone / Edge Blending / Test Grid, open Screens & Projectors (Shift+O).");
    }

    ImGui::Separator();
    ImGui::TextColored(ImVec4(0.45f, 0.85f, 1.0f, 1.0f), "Stream, Spout2 & File Outputs");
    if (!SpoutBridge::available()) ImGui::BeginDisabled();
    if (ImGui::Button("+ Add SpoutSender to Current Scene")) {
        app.pushUndo("Add SpoutSender");
        ModuleRegistryEntry e;
        e.name = e.typeId = "SpoutSender";
        Module* sel = ui ? ui->getSelectedModule() : nullptr;
        if (Module* m = app.addModule(e, sel)) {
            if (ui) ui->setSelectedModule(m);
        }
    }
    if (!SpoutBridge::available()) ImGui::EndDisabled();

    ImGui::SameLine();
    if (ImGui::Button("Export PNG Snapshot...")) {
        if (Scene* sc = app.getCurrentScene()) {
            std::string p = Platform::saveFileDialog("Export PNG Snapshot", "PNG Image (*.png)|*.png", "png");
            if (!p.empty() && app.getRenderer()->saveTexturePNG(sc->getOutputTexture(), sc->getOutputWidth(), sc->getOutputHeight(), p)) {
                if (ui) ui->setStatusText("Exported PNG: " + p);
            }
        }
    }

    if (VideoRecorder* rec = app.getVideoRecorder(); rec && VideoRecorder::isAvailable()) {
        ImGui::SetNextItemWidth(90);
        ImGui::InputInt("FPS##rec", &m_recFps);
        m_recFps = std::clamp(m_recFps, 10, 120);
        ImGui::SameLine();
        const bool isRec = rec->isRecording();
        if (isRec) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.82f, 0.16f, 0.16f, 1.0f));
        if (ImGui::Button(isRec ? "STOP REC" : "Record MP4...")) {
            if (isRec) {
                app.stopRecording();
                if (ui) ui->setStatusText("Saved video: " + rec->getOutputPath());
            } else {
                std::string p = Platform::saveFileDialog("Record MP4 Video", "MP4 Video (*.mp4)|*.mp4", "mp4");
                if (!p.empty()) app.startRecording(p, m_recFps);
            }
        }
        if (isRec) {
            ImGui::PopStyleColor();
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f), "%.1fs", rec->getDurationSeconds());
        }
    }
}

} // namespace Fractal
