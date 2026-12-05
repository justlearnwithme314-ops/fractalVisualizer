// ShowControlPanel.cpp - Master VJ controls, Effect Bindings, MIDI I/O & Serial/Arduino forwarder

#include "ui/ShowControlPanel.h"
#include "core/Application.h"
#include "core/MidiInput.h"
#include "core/MidiOutput.h"
#include "core/ModuleGraph.h"
#include "core/Scene.h"
#include "core/SerialManager.h"
#include "core/ShowControl.h"
#include "core/Transport.h"
#include "modules/Module.h"

#include <imgui.h>
#include <algorithm>
#include <cstdio>
#include <string>

namespace Fractal {

bool ShowControlPanel::handleKeyCapture(int key, int mods) {
    if (m_waitingKeyIndex < 0) return false;
    ShowControl* sc = Application::getInstance().getShowControl();
    if (sc && m_waitingKeyIndex < static_cast<int>(sc->bindings().size())) {
        if (key == 256) { // Escape clears binding
            sc->bindings()[m_waitingKeyIndex].keyCode = 0;
            sc->bindings()[m_waitingKeyIndex].keyMods = 0;
        } else {
            sc->bindings()[m_waitingKeyIndex].keyCode = key;
            sc->bindings()[m_waitingKeyIndex].keyMods = mods;
        }
    }
    m_waitingKeyIndex = -1;
    return true;
}

void ShowControlPanel::render(Application& app, bool& open) {
    if (!open) return;
    if (!ImGui::Begin("Show Control", &open)) {
        ImGui::End();
        return;
    }

    if (ImGui::BeginTabBar("##ShowTabs")) {
        // ===================================================================
        // TAB 1: Master Overrides & Key/MIDI Effect Bindings
        // ===================================================================
        if (ImGui::BeginTabItem("Master & Bindings")) {
            ShowControl* sc = app.getShowControl();
            if (sc) {
                auto& m = sc->master();
                ImGui::SliderFloat("Master Dimmer", &m.dimmer, 0.0f, 1.0f, "%.2f");
                ImGui::SliderFloat("Master Speed", &m.speed, 0.0f, 4.0f, "%.2fx");

                if (m.blackout) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.85f, 0.15f, 0.15f, 1.0f));
                if (ImGui::Button(m.blackout ? "BLACKOUT ON" : "BLACKOUT", ImVec2(115, 30))) m.blackout = !m.blackout;
                if (m.blackout) ImGui::PopStyleColor();

                ImGui::SameLine();
                if (m.freeze) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.6f, 0.9f, 1.0f));
                if (ImGui::Button(m.freeze ? "FROZEN" : "FREEZE", ImVec2(95, 30))) m.freeze = !m.freeze;
                if (m.freeze) ImGui::PopStyleColor();

                ImGui::SameLine();
                ImGui::Button("HOLD STROBE", ImVec2(110, 30));
                static bool s_uiStrobeHeld = false;
                bool activeNow = ImGui::IsItemActive();
                if (activeNow != s_uiStrobeHeld) {
                    s_uiStrobeHeld = activeNow;
                    m.strobe = activeNow;
                }
                ImGui::SameLine();
                ImGui::SetNextItemWidth(90);
                ImGui::SliderFloat("Hz##strobe", &m.strobeHz, 1.0f, 30.0f, "%.0f Hz");

                ImGui::SeparatorText("Custom Key & MIDI Effect Bindings");
                if (ImGui::Button("+ Add Binding")) {
                    ControlBinding b;
                    b.name = "Bind " + std::to_string(sc->bindings().size() + 1);
                    b.action = ControlBinding::Action::ToggleModuleBypass;
                    if (Scene* cur = app.getCurrentScene()) {
                        for (const auto& mp : cur->getModuleGraph()->getModules()) {
                            if (mp->getTypeName() != "Output") { b.targetName = mp->getName(); break; }
                        }
                    }
                    sc->bindings().push_back(std::move(b));
                }
                ImGui::SameLine();
                ImGui::TextDisabled("Keys also trigger effects/scenes while UI is open (unless typing)");

                if (ImGui::BeginTable("##BindTable", 6, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY, ImVec2(0, 220))) {
                    ImGui::TableSetupColumn("Action", ImGuiTableColumnFlags_WidthFixed, 130);
                    ImGui::TableSetupColumn("Target", ImGuiTableColumnFlags_WidthStretch, 1.0f);
                    ImGui::TableSetupColumn("Keybind", ImGuiTableColumnFlags_WidthFixed, 95);
                    ImGui::TableSetupColumn("MIDI", ImGuiTableColumnFlags_WidthFixed, 110);
                    ImGui::TableSetupColumn("Test", ImGuiTableColumnFlags_WidthFixed, 45);
                    ImGui::TableSetupColumn("##Del", ImGuiTableColumnFlags_WidthFixed, 32);
                    ImGui::TableHeadersRow();

                    MidiInput* midi = app.getMidiInput();
                    int deleteIdx = -1;
                    for (int i = 0; i < static_cast<int>(sc->bindings().size()); i++) {
                        auto& b = sc->bindings()[i];
                        ImGui::PushID(i);
                        ImGui::TableNextRow();

                        // Action
                        ImGui::TableNextColumn();
                        ImGui::SetNextItemWidth(-1);
                        if (ImGui::BeginCombo("##act", ShowControl::actionName(b.action))) {
                            for (int a = 0; a <= int(ControlBinding::Action::PrevScene); a++) {
                                auto act = static_cast<ControlBinding::Action>(a);
                                if (ImGui::Selectable(ShowControl::actionName(act), b.action == act)) b.action = act;
                            }
                            ImGui::EndCombo();
                        }

                        // Target
                        ImGui::TableNextColumn();
                        ImGui::SetNextItemWidth(-1);
                        if (b.action == ControlBinding::Action::SwitchScene) {
                            int cnt = app.getSceneCount();
                            if (cnt > 0) {
                                b.targetIndex = std::clamp(b.targetIndex, 0, cnt - 1);
                                if (ImGui::BeginCombo("##sc", app.getScene(b.targetIndex)->getName().c_str())) {
                                    for (int s = 0; s < cnt; s++) {
                                        if (ImGui::Selectable(app.getScene(s)->getName().c_str(), s == b.targetIndex)) b.targetIndex = s;
                                    }
                                    ImGui::EndCombo();
                                }
                            }
                        } else if (b.action == ControlBinding::Action::LoadPreset) {
                            ImGui::SliderInt("##slot", &b.targetIndex, 0, 9, "Slot %d");
                        } else if (b.action == ControlBinding::Action::ToggleModulePower ||
                                   b.action == ControlBinding::Action::ToggleModuleBypass ||
                                   b.action == ControlBinding::Action::HoldModulePower ||
                                   b.action == ControlBinding::Action::HoldModuleBypass) {
                            if (Scene* cur = app.getCurrentScene()) {
                                if (ImGui::BeginCombo("##mod", b.targetName.empty() ? "(select)" : b.targetName.c_str())) {
                                    for (const auto& mp : cur->getModuleGraph()->getModules()) {
                                        if (ImGui::Selectable(mp->getName().c_str(), b.targetName == mp->getName())) {
                                            b.targetName = mp->getName();
                                        }
                                    }
                                    ImGui::EndCombo();
                                }
                            }
                        } else {
                            ImGui::TextDisabled("Global");
                        }

                        // Keybind
                        ImGui::TableNextColumn();
                        bool waitingKey = (m_waitingKeyIndex == i);
                        if (waitingKey) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.85f, 0.45f, 0.1f, 1.0f));
                        std::string kLabel = waitingKey ? "Press key..." : ShowControl::formatKeybind(b.keyCode, b.keyMods);
                        if (ImGui::Button(kLabel.c_str(), ImVec2(-1, 0))) {
                            m_waitingKeyIndex = waitingKey ? -1 : i;
                        }
                        if (waitingKey) ImGui::PopStyleColor();

                        // MIDI Learn Any
                        ImGui::TableNextColumn();
                        std::string mTag = "bind_" + std::to_string(i);
                        if (midi) {
                            MidiLearnResult lr;
                            if (midi->pollLearnedAny(mTag, lr)) {
                                b.midiType = lr.isNote ? 1 : 2;
                                b.midiChannel = lr.channel;
                                b.midiNumber = lr.number;
                            }
                            bool learning = midi->isLearning(mTag);
                            char mBuf[32];
                            if (learning) std::snprintf(mBuf, sizeof(mBuf), "Hit pad...");
                            else if (b.midiType == 1) std::snprintf(mBuf, sizeof(mBuf), "N%d Ch%d", b.midiNumber, b.midiChannel);
                            else if (b.midiType == 2) std::snprintf(mBuf, sizeof(mBuf), "CC%d Ch%d", b.midiNumber, b.midiChannel);
                            else std::snprintf(mBuf, sizeof(mBuf), "Learn MIDI");
                            if (learning) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.85f, 0.35f, 0.1f, 1.0f));
                            if (ImGui::Button(mBuf, ImVec2(-1, 0))) {
                                if (learning) midi->cancelLearn();
                                else midi->startLearnAny(mTag);
                            }
                            if (learning) ImGui::PopStyleColor();
                            if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) { b.midiType = 0; b.midiNumber = -1; }
                        }

                        // Test trigger
                        ImGui::TableNextColumn();
                        if (ImGui::Button("Go")) {
                            if (b.action == ControlBinding::Action::SwitchScene) app.switchScene(b.targetIndex);
                            else if (b.action == ControlBinding::Action::LoadPreset) app.loadQuickPresetSlot(b.targetIndex);
                            else if (b.action == ControlBinding::Action::ToggleBlackout) m.blackout = !m.blackout;
                            else if (b.action == ControlBinding::Action::ToggleFreeze) m.freeze = !m.freeze;
                            else if (b.action == ControlBinding::Action::TapTempo && app.getTransport()) app.getTransport()->tapTempo();
                            else if (Scene* cur = app.getCurrentScene()) {
                                for (const auto& mp : cur->getModuleGraph()->getModules()) {
                                    if (mp->getName() == b.targetName) {
                                        if (b.action == ControlBinding::Action::ToggleModulePower || b.action == ControlBinding::Action::HoldModulePower)
                                            mp->setPowered(!mp->isPowered());
                                        else
                                            mp->setBypassed(!mp->isBypassed());
                                    }
                                }
                            }
                        }

                        ImGui::TableNextColumn();
                        if (ImGui::Button("X")) deleteIdx = i;

                        ImGui::PopID();
                    }
                    if (deleteIdx >= 0) sc->bindings().erase(sc->bindings().begin() + deleteIdx);
                    ImGui::EndTable();
                }
            }
            ImGui::EndTabItem();
        }

        // ===================================================================
        // TAB 2: MIDI Input / Output / Clock Sync / Activity Monitor
        // ===================================================================
        if (ImGui::BeginTabItem("MIDI")) {
            MidiInput* in = app.getMidiInput();
            MidiOutput* out = app.getMidiOutput();
            if (in) {
                ImGui::SeparatorText("MIDI Input");
                auto inDevs = in->getDevices();
                std::string curIn = in->isOpen() ? in->getCurrentDeviceName() : "(None)";
                if (ImGui::BeginCombo("Input Device", curIn.c_str())) {
                    if (ImGui::Selectable("(None)", !in->isOpen())) in->close();
                    for (const auto& d : inDevs) {
                        if (ImGui::Selectable(d.name.c_str(), d.index == in->getCurrentDevice())) in->open(d.index);
                    }
                    ImGui::EndCombo();
                }

                int chFilter = in->getChannelFilter();
                if (ImGui::SliderInt("Channel Filter", &chFilter, 0, 16, chFilter == 0 ? "All" : "Ch %d")) {
                    in->setChannelFilter(chFilter);
                }
                bool syncClk = in->isClockSync();
                if (ImGui::Checkbox("Sync Transport BPM to MIDI Clock", &syncClk)) in->setClockSync(syncClk);
                ImGui::SameLine();
                ImGui::TextDisabled("Clock BPM: %.1f  |  PitchBend: %.2f  Gate: %.0f",
                                    in->getClockBpm(), in->getPitchBend(), in->getNoteGate());
            }

            if (out) {
                ImGui::SeparatorText("MIDI Output");
                auto outDevs = out->getDevices();
                std::string curOut = out->isOpen() ? out->getCurrentDeviceName() : "(None)";
                if (ImGui::BeginCombo("Output Device", curOut.c_str())) {
                    if (ImGui::Selectable("(None)", !out->isOpen())) out->close();
                    for (const auto& d : outDevs) {
                        if (ImGui::Selectable(d.name.c_str(), d.index == out->getCurrentDevice())) out->open(d.index);
                    }
                    ImGui::EndCombo();
                }
                ImGui::BeginDisabled(!out->isOpen());
                if (ImGui::Button("Send Test Note (C4)")) {
                    out->sendNoteOn(1, 60, 110);
                    out->sendNoteOff(1, 60);
                }
                ImGui::SameLine();
                if (ImGui::Button("Send Test CC 1 = 127")) out->sendCC(1, 1, 127);
                ImGui::EndDisabled();
            }

            if (in) {
                ImGui::SeparatorText("Live MIDI Monitor");
                ImGui::BeginChild("##midiLog", ImVec2(0, 140), ImGuiChildFlags_Borders);
                auto msgs = in->getRecentMessages();
                if (msgs.empty()) ImGui::TextDisabled("Waiting for MIDI messages...");
                for (int i = int(msgs.size()) - 1; i >= 0; i--) ImGui::TextUnformatted(msgs[i].c_str());
                ImGui::EndChild();
            }
            ImGui::EndTabItem();
        }

        // ===================================================================
        // TAB 3: Serial Port Signal Forwarder (Arduino / ESP32 / Microcontrollers)
        // ===================================================================
        if (ImGui::BeginTabItem("Serial / Arduino")) {
            SerialManager* sm = app.getSerialManager();
            if (sm) {
                static std::vector<std::string> s_ports;
                static int s_selectedPort = 0;
                static int s_baudIdx = 4; // 115200
                static const int kBauds[] = {9600, 19200, 38400, 57600, 115200, 250000, 500000};
                if (s_ports.empty()) s_ports = sm->listPorts();

                if (ImGui::Button("Refresh Ports")) s_ports = sm->listPorts();
                ImGui::SameLine();
                std::string curPort = s_ports.empty() ? "(No COM ports)" : s_ports[std::clamp(s_selectedPort, 0, int(s_ports.size()) - 1)];
                ImGui::SetNextItemWidth(130);
                if (ImGui::BeginCombo("Port", curPort.c_str())) {
                    for (int i = 0; i < int(s_ports.size()); i++) {
                        if (ImGui::Selectable(s_ports[i].c_str(), i == s_selectedPort)) s_selectedPort = i;
                    }
                    ImGui::EndCombo();
                }
                ImGui::SameLine();
                ImGui::SetNextItemWidth(100);
                if (ImGui::BeginCombo("Baud", std::to_string(kBauds[s_baudIdx]).c_str())) {
                    for (int i = 0; i < 7; i++) {
                        if (ImGui::Selectable(std::to_string(kBauds[i]).c_str(), i == s_baudIdx)) s_baudIdx = i;
                    }
                    ImGui::EndCombo();
                }
                ImGui::SameLine();
                if (sm->isConnected()) {
                    if (ImGui::Button("Disconnect")) sm->disconnect();
                } else {
                    ImGui::BeginDisabled(s_ports.empty());
                    if (ImGui::Button("Connect")) sm->connect(curPort, kBauds[s_baudIdx]);
                    ImGui::EndDisabled();
                }

                if (sm->isConnected()) {
                    ImGui::TextColored(ImVec4(0.3f, 0.95f, 0.45f, 1.0f),
                                       "Connected: %s @ %d  |  TX: %d  RX: %d",
                                       sm->getPortName().c_str(), sm->getBaudRate(),
                                       sm->getTxCount(), sm->getRxCount());
                } else {
                    ImGui::TextDisabled("Disconnected%s", sm->getLastError().empty() ? "" : (" - " + sm->getLastError()).c_str());
                }

                ImGui::SeparatorText("Signal Forwarder");
                bool autoFwd = sm->isAutoForward();
                if (ImGui::Checkbox("Auto-Forward Audio & Light Signals", &autoFwd)) sm->setAutoForward(autoFwd);

                int pIdx = int(sm->getProtocol());
                if (ImGui::BeginCombo("Protocol", SerialManager::protocolName(sm->getProtocol()))) {
                    for (int i = 0; i < 4; i++) {
                        auto pr = static_cast<SerialProtocol>(i);
                        if (ImGui::Selectable(SerialManager::protocolName(pr), i == pIdx)) sm->setProtocol(pr);
                    }
                    ImGui::EndCombo();
                }
                float hz = sm->getSendRateHz();
                if (ImGui::SliderFloat("Send Rate (Hz)", &hz, 5.0f, 120.0f, "%.0f Hz")) sm->setSendRateHz(hz);
                float col[3] = {sm->getColor()[0], sm->getColor()[1], sm->getColor()[2]};
                if (ImGui::ColorEdit3("Light Color", col)) sm->setColor(col[0], col[1], col[2]);

                if (ImGui::Button("Send Test Frame")) {
                    SerialLightFrame tf{0.8f, 0.9f, 0.5f, 0.3f, true, 1.0f, col[0], col[1], col[2]};
                    sm->sendFrame(sm->getProtocol(), tf);
                }
                ImGui::SameLine();
                if (ImGui::Button("Copy Arduino Sketch")) {
                    ImGui::SetClipboardText(SerialManager::arduinoExampleSketch(sm->getProtocol()));
                }

                ImGui::SeparatorText("Inbound Microcontroller Sensors (LinkSource::Serial1..4)");
                for (int i = 0; i < 4; i++) {
                    if (i > 0) ImGui::SameLine();
                    char lbl[16]; std::snprintf(lbl, sizeof(lbl), "S%d %.2f", i + 1, sm->getInboundValue(i));
                    ImGui::ProgressBar(sm->getInboundValue(i), ImVec2(80, 14), lbl);
                }

                ImGui::SeparatorText("Serial Log");
                ImGui::BeginChild("##serLog", ImVec2(0, 100), ImGuiChildFlags_Borders);
                const auto& log = sm->getLog();
                for (int i = int(log.size()) - 1; i >= 0; i--) ImGui::TextUnformatted(log[i].c_str());
                ImGui::EndChild();
            }
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }

    ImGui::End();
}

} // namespace Fractal
