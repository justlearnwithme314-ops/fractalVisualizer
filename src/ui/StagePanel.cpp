// StagePanel.cpp - Live Stage Control Deck UI

#include "ui/StagePanel.h"
#include "ui/UIManager.h"
#include "audio/AudioAnalyzer.h"
#include "audio/AudioTrackPlayer.h"
#include "core/Application.h"
#include "core/LanBeatSync.h"
#include "core/MidiFeedback.h"
#include "core/MidiInput.h"
#include "core/ModuleGraph.h"
#include "core/Platform.h"
#include "core/PresetManager.h"
#include "core/Renderer.h"
#include "core/Scene.h"
#include "core/ShowControl.h"
#include "core/StageEngine.h"
#include "core/StageOverlay.h"
#include "core/Transport.h"
#include "modules/Module.h"

#include <imgui.h>
#include <algorithm>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace Fractal {

void StagePanel::render(Application& app, bool& open) {
    if (!open) return;
    if (!ImGui::Begin("Stage Control Deck", &open)) {
        ImGui::End();
        return;
    }

    StageEngine* se = app.getStageEngine();
    ShowControl* sc = app.getShowControl();
    MidiInput* midi = app.getMidiInput();
    PresetManager* pm = app.getPresetManager();
    StageOverlay* overlay = app.getStageOverlay();
    AudioTrackPlayer* player = app.getAudioTrackPlayer();
    AudioAnalyzer* analyzer = app.getAudioAnalyzer();
    LanBeatSync* lan = app.getLanBeatSync();
    MidiFeedback* midiFb = app.getMidiFeedback();
    Renderer* renderer = app.getRenderer();

    // =======================================================================
    // Top Control & Safety Bar
    // =======================================================================
    if (se) {
        const bool panic = se->isGlobalPanic();
        if (panic) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.95f, 0.08f, 0.08f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(1.00f, 0.20f, 0.20f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.75f, 0.05f, 0.05f, 1.0f));
        } else {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.72f, 0.12f, 0.12f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.88f, 0.16f, 0.16f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.58f, 0.08f, 0.08f, 1.0f));
        }
        if (ImGui::Button(panic ? "GLOBAL PANIC [ON]" : "GLOBAL PANIC", ImVec2(155, 34))) {
            se->setGlobalPanic(!panic);
        }
        ImGui::PopStyleColor(3);
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Emergency kill switch: blanks all projectors and zeroes DMX outputs");
        }

        ImGui::SameLine();
        const bool locked = se->isStageLocked();
        if (locked) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.82f, 0.48f, 0.10f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.92f, 0.56f, 0.14f, 1.0f));
        }
        if (ImGui::Button(locked ? "STAGE LOCKED" : "STAGE LOCK", ImVec2(118, 34))) {
            se->setStageLocked(!locked);
        }
        if (locked) ImGui::PopStyleColor(2);
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Locks node graph edits during live show");
        }
    }

    if (sc) {
        auto& master = sc->master();
        if (se) ImGui::SameLine();
        if (master.blackout) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.85f, 0.15f, 0.15f, 1.0f));
        }
        if (ImGui::Button(master.blackout ? "BLACKOUT ON" : "BLACKOUT", ImVec2(110, 34))) {
            master.blackout = !master.blackout;
        }
        if (master.blackout) ImGui::PopStyleColor();

        ImGui::SameLine();
        if (master.freeze) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.58f, 0.90f, 1.0f));
        }
        if (ImGui::Button(master.freeze ? "FROZEN" : "FREEZE", ImVec2(95, 34))) {
            master.freeze = !master.freeze;
        }
        if (master.freeze) ImGui::PopStyleColor();
    }

    if (se) {
        ImGui::SameLine();
        static const char* kQuantizeNames[] = {"Immediate", "Next Beat", "Next Bar"};
        int qMode = std::clamp(static_cast<int>(se->getQuantizeMode()), 0, 2);
        ImGui::SetNextItemWidth(120);
        if (ImGui::Combo("Quantize", &qMode, kQuantizeNames, 3)) {
            se->setQuantizeMode(static_cast<QuantizeMode>(qMode));
        }

        const auto& qa = se->getQueuedAction();
        if (qa.kind != QueuedAction::None) {
            ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.20f, 1.0f), "Queued: %s", qa.label.c_str());
            ImGui::SameLine();
            if (ImGui::SmallButton("Cancel##cancelQueuedAction")) {
                se->clearQueuedAction();
            }
        }
    }

    ImGui::Separator();

    // =======================================================================
    // 5 Main Tabs
    // =======================================================================
    if (ImGui::BeginTabBar("##stageTabs")) {
        // -------------------------------------------------------------------
        // TAB 1: Live Deck & Pads
        // -------------------------------------------------------------------
        if (ImGui::BeginTabItem("Live Deck & Pads")) {
            const int sceneCount = app.getSceneCount();
            const int curSceneIdx = app.getCurrentSceneIndex();

            // A/B Deck Crossfader
            ImGui::SeparatorText("A/B Deck Crossfader");
            if (se) {
                DeckState& deck = se->deck();
                ImGui::Checkbox("Enable A/B Deck Crossfader", &deck.enabled);

                const float comboW = std::max(140.0f, (ImGui::GetContentRegionAvail().x - 140.0f) * 0.5f);
                ImGui::SetNextItemWidth(comboW);
                const char* deckALabel = "(None)";
                if (sceneCount > 0) {
                    deck.deckA = std::clamp(deck.deckA, 0, sceneCount - 1);
                    if (Scene* sa = app.getScene(deck.deckA)) deckALabel = sa->getName().c_str();
                }
                if (ImGui::BeginCombo("Deck A", deckALabel)) {
                    for (int i = 0; i < sceneCount; ++i) {
                        if (Scene* s = app.getScene(i)) {
                            ImGui::PushID(i);
                            if (ImGui::Selectable(s->getName().c_str(), i == deck.deckA)) {
                                deck.deckA = i;
                            }
                            ImGui::PopID();
                        }
                    }
                    ImGui::EndCombo();
                }

                ImGui::SameLine();
                ImGui::SetNextItemWidth(comboW);
                const char* deckBLabel = "(None)";
                if (sceneCount > 0) {
                    deck.deckB = std::clamp(deck.deckB, 0, sceneCount - 1);
                    if (Scene* sb = app.getScene(deck.deckB)) deckBLabel = sb->getName().c_str();
                }
                if (ImGui::BeginCombo("Deck B", deckBLabel)) {
                    for (int i = 0; i < sceneCount; ++i) {
                        if (Scene* s = app.getScene(i)) {
                            ImGui::PushID(i);
                            if (ImGui::Selectable(s->getName().c_str(), i == deck.deckB)) {
                                deck.deckB = i;
                            }
                            ImGui::PopID();
                        }
                    }
                    ImGui::EndCombo();
                }

                ImGui::SetNextItemWidth(std::max(160.0f, ImGui::GetContentRegionAvail().x - 90.0f));
                if (ImGui::SliderFloat("Crossfader", &deck.crossfader, 0.0f, 1.0f, "A  %.2f  B")) {
                    deck.crossfader = std::clamp(deck.crossfader, 0.0f, 1.0f);
                    deck.autoFading = false;
                }

                if (ImGui::Button("Fade -> A", ImVec2(115, 28))) {
                    se->startAutoFade(0.0f, app.getTransitionDuration());
                }
                ImGui::SameLine();
                if (ImGui::Button("Fade -> B", ImVec2(115, 28))) {
                    se->startAutoFade(1.0f, app.getTransitionDuration());
                }
                if (midi) {
                    ImGui::SameLine();
                    midi->pollLearnedCC("deck_crossfader", deck.crossfaderMidiCC);
                    const bool learning = midi->isLearning("deck_crossfader");
                    char learnBuf[48];
                    if (learning) {
                        std::snprintf(learnBuf, sizeof(learnBuf), "Move MIDI CC...");
                    } else if (deck.crossfaderMidiCC >= 0) {
                        std::snprintf(learnBuf, sizeof(learnBuf), "MIDI CC %d", deck.crossfaderMidiCC);
                    } else {
                        std::snprintf(learnBuf, sizeof(learnBuf), "MIDI Learn");
                    }
                    if (learning) {
                        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.85f, 0.38f, 0.10f, 1.0f));
                    }
                    if (ImGui::Button(learnBuf, ImVec2(130, 28))) {
                        if (learning) midi->cancelLearn();
                        else midi->startLearn("deck_crossfader");
                    }
                    if (learning) ImGui::PopStyleColor();
                    if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
                        deck.crossfaderMidiCC = -1;
                    }
                    if (ImGui::IsItemHovered()) {
                        ImGui::SetTooltip("Click to MIDI Learn Crossfader CC (Right-click to clear)");
                    }
                }
            }

            // Scene Cue Pads
            ImGui::SeparatorText("Scene Cue Pads");
            ImGui::Text("Pad Click:");
            ImGui::SameLine();
            ImGui::RadioButton("Switch Live", &m_scenePadMode, 0);
            ImGui::SameLine();
            ImGui::RadioButton("Set Deck A", &m_scenePadMode, 1);
            ImGui::SameLine();
            ImGui::RadioButton("Set Deck B", &m_scenePadMode, 2);

            if (sceneCount <= 0) {
                ImGui::TextDisabled("No scenes in project.");
            } else {
                const float availW = ImGui::GetContentRegionAvail().x;
                const float spacing = ImGui::GetStyle().ItemSpacing.x;
                const int cols = std::max(1, std::min(4, int((availW + spacing) / 145.0f)));
                const float padW = std::max(110.0f, (availW - spacing * float(cols - 1)) / float(cols));

                for (int i = 0; i < sceneCount; ++i) {
                    Scene* scenePtr = app.getScene(i);
                    if (!scenePtr) continue;
                    if ((i % cols) != 0) ImGui::SameLine();

                    const bool isLive = (i == curSceneIdx);
                    const bool isQueued = se &&
                        se->getQueuedAction().kind == QueuedAction::SceneSwitch &&
                        se->getQueuedAction().index == i;
                    const bool isDeckA = se && se->deck().enabled && se->deck().deckA == i;
                    const bool isDeckB = se && se->deck().enabled && se->deck().deckB == i;

                    int colorPushes = 0;
                    if (isQueued) {
                        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.82f, 0.65f, 0.12f, 1.0f));
                        colorPushes = 1;
                    } else if (isLive) {
                        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.52f, 0.85f, 1.0f));
                        colorPushes = 1;
                    } else if (isDeckA || isDeckB) {
                        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.24f, 0.44f, 0.34f, 1.0f));
                        colorPushes = 1;
                    }

                    std::string tag;
                    if (isDeckA && isDeckB) tag = " [A+B]";
                    else if (isDeckA) tag = " [A]";
                    else if (isDeckB) tag = " [B]";

                    char padLabel[160];
                    if (i < 9) {
                        std::snprintf(padLabel, sizeof(padLabel), "[%d] %s%s",
                                      i + 1, scenePtr->getName().c_str(), tag.c_str());
                    } else {
                        std::snprintf(padLabel, sizeof(padLabel), "%s%s",
                                      scenePtr->getName().c_str(), tag.c_str());
                    }

                    ImGui::PushID(i);
                    if (ImGui::Button(padLabel, ImVec2(padW, 46))) {
                        if (m_scenePadMode == 1 && se) {
                            se->deck().deckA = i;
                        } else if (m_scenePadMode == 2 && se) {
                            se->deck().deckB = i;
                        } else if (se) {
                            se->queueOrExecute(
                                {QueuedAction::SceneSwitch, i, scenePtr->getName()},
                                [&](const QueuedAction& a) { app.switchScene(a.index); });
                        } else {
                            app.switchScene(i);
                        }
                    }
                    ImGui::PopID();

                    if (colorPushes > 0) ImGui::PopStyleColor(colorPushes);
                }
            }

            // Quick Preset Pads (F1..F10)
            ImGui::SeparatorText("Quick Preset Pads (F1..F10)");
            if (pm) {
                const float availW = ImGui::GetContentRegionAvail().x;
                const float spacing = ImGui::GetStyle().ItemSpacing.x;
                const int cols = std::max(1, std::min(5, int((availW + spacing) / 120.0f)));
                const float padW = std::max(96.0f, (availW - spacing * float(cols - 1)) / float(cols));

                for (int i = 0; i < PresetManager::kSlotCount; ++i) {
                    const auto& slot = pm->slot(i);
                    if ((i % cols) != 0) ImGui::SameLine();

                    const bool occupied = slot.occupied();
                    const bool isQueued = se &&
                        se->getQueuedAction().kind == QueuedAction::PresetSlot &&
                        se->getQueuedAction().index == i;

                    int colorPushes = 0;
                    if (isQueued) {
                        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.82f, 0.65f, 0.12f, 1.0f));
                        colorPushes = 1;
                    } else if (occupied) {
                        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.24f, 0.36f, 0.52f, 1.0f));
                        colorPushes = 1;
                    }

                    char pLabel[128];
                    std::snprintf(pLabel, sizeof(pLabel), "F%d\n%s",
                                  i + 1, occupied ? (slot.name.empty() ? "Saved" : slot.name.c_str()) : "(empty)");

                    ImGui::PushID(i);
                    ImGui::BeginDisabled(!occupied);
                    if (ImGui::Button(pLabel, ImVec2(padW, 44))) {
                        const std::string qLabel = slot.name.empty()
                            ? ("Preset F" + std::to_string(i + 1))
                            : slot.name;
                        if (se) {
                            se->queueOrExecute(
                                {QueuedAction::PresetSlot, i, qLabel},
                                [&](const QueuedAction& a) {
                                    app.loadQuickPresetSlot(a.index);
                                    if (auto* ui = app.getUIManager()) ui->clearSelection();
                                });
                        } else {
                            app.loadQuickPresetSlot(i);
                            if (auto* ui = app.getUIManager()) ui->clearSelection();
                        }
                    }
                    ImGui::EndDisabled();
                    ImGui::PopID();

                    if (colorPushes > 0) ImGui::PopStyleColor(colorPushes);
                }
            }

            ImGui::EndTabItem();
        }

        // -------------------------------------------------------------------
        // TAB 2: Auto-Pilot & Cue List
        // -------------------------------------------------------------------
        if (ImGui::BeginTabItem("Auto-Pilot & Cue List")) {
            if (se) {
                AutoPilotConfig& ap = se->autoPilot();
                ImGui::SeparatorText("Auto-Pilot");
                ImGui::Checkbox("Enable Auto-Pilot", &ap.enabled);

                static const char* kApModes[] = {"Sequential", "Shuffle", "PingPong"};
                ap.mode = std::clamp(ap.mode, 0, 2);
                ImGui::SetNextItemWidth(170);
                ImGui::Combo("Mode##apMode", &ap.mode, kApModes, 3);

                ImGui::SameLine();
                static const char* kApTriggers[] = {"Seconds", "Bars", "Audio Drop"};
                ap.trigger = std::clamp(ap.trigger, 0, 2);
                ImGui::SetNextItemWidth(170);
                ImGui::Combo("Trigger##apTrigger", &ap.trigger, kApTriggers, 3);

                if (ImGui::SliderFloat("Interval (s)", &ap.intervalSec, 1.0f, 120.0f, "%.1f s")) {
                    ap.intervalSec = std::clamp(ap.intervalSec, 0.5f, 3600.0f);
                }
                if (ImGui::SliderInt("Bars", &ap.intervalBars, 1, 64)) {
                    ap.intervalBars = std::clamp(ap.intervalBars, 1, 512);
                }
                if (ImGui::SliderFloat("Drop Threshold", &ap.dropThreshold, 0.05f, 1.0f, "%.2f")) {
                    ap.dropThreshold = std::clamp(ap.dropThreshold, 0.05f, 1.0f);
                }
                if (ImGui::SliderFloat("Cooldown (s)", &ap.minCooldownSec, 0.0f, 60.0f, "%.1f s")) {
                    ap.minCooldownSec = std::clamp(ap.minCooldownSec, 0.0f, 300.0f);
                }

                ImGui::Text("Include in AutoPilot:");
                const int scCount = app.getSceneCount();
                if (scCount <= 0) {
                    ImGui::TextDisabled("No scenes available.");
                } else {
                    for (int i = 0; i < scCount; ++i) {
                        Scene* scenePtr = app.getScene(i);
                        if (!scenePtr) continue;
                        const std::string& sn = scenePtr->getName();
                        bool included = !ap.isExcluded(sn);
                        if ((i % 3) != 0) ImGui::SameLine();
                        ImGui::PushID(i);
                        if (ImGui::Checkbox(sn.c_str(), &included)) {
                            ap.setExcluded(sn, !included);
                        }
                        ImGui::PopID();
                    }
                }

                // Song Cue List
                ImGui::SeparatorText("Song Cue List");
                auto& cues = se->cues();
                const int cueCount = static_cast<int>(cues.size());
                if (m_selectedCue >= cueCount) m_selectedCue = cueCount - 1;

                if (ImGui::Button("+ Add Current Scene as Cue")) {
                    CueItem c;
                    Scene* cur = app.getCurrentScene();
                    if (cur) {
                        c.sceneName = cur->getName();
                    } else if (scCount > 0 && app.getScene(0)) {
                        c.sceneName = app.getScene(0)->getName();
                    }
                    c.name = "Cue " + std::to_string(cues.size() + 1);
                    c.transitionType = std::clamp(app.getTransitionType(), 0, 4);
                    c.transitionDur = app.getTransitionDuration();
                    cues.push_back(std::move(c));
                    m_selectedCue = static_cast<int>(cues.size()) - 1;
                }

                ImGui::SameLine();
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.62f, 0.30f, 1.0f));
                ImGui::BeginDisabled(cues.empty());
                if (ImGui::Button("FIRE NEXT CUE", ImVec2(140, 0))) {
                    app.fireNextCue();
                }
                ImGui::EndDisabled();
                ImGui::PopStyleColor();

                ImGui::SameLine();
                ImGui::BeginDisabled(m_selectedCue <= 0 || m_selectedCue >= cueCount);
                if (ImGui::Button("Move Up")) {
                    std::swap(cues[m_selectedCue], cues[m_selectedCue - 1]);
                    if (se->activeCueIndex() == m_selectedCue) se->activeCueIndex() = m_selectedCue - 1;
                    else if (se->activeCueIndex() == m_selectedCue - 1) se->activeCueIndex() = m_selectedCue;
                    --m_selectedCue;
                }
                ImGui::EndDisabled();

                ImGui::SameLine();
                ImGui::BeginDisabled(m_selectedCue < 0 || m_selectedCue + 1 >= cueCount);
                if (ImGui::Button("Move Down")) {
                    std::swap(cues[m_selectedCue], cues[m_selectedCue + 1]);
                    if (se->activeCueIndex() == m_selectedCue) se->activeCueIndex() = m_selectedCue + 1;
                    else if (se->activeCueIndex() == m_selectedCue + 1) se->activeCueIndex() = m_selectedCue;
                    ++m_selectedCue;
                }
                ImGui::EndDisabled();

                static const char* kTransNames[] = {"Cut", "Crossfade", "Additive", "Wipe Left", "Zoom Dissolve"};
                if (ImGui::BeginTable("##CueListTable", 8,
                                      ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
                                      ImGuiTableFlags_ScrollY | ImGuiTableFlags_Resizable,
                                      ImVec2(0, 220))) {
                    ImGui::TableSetupColumn("#", ImGuiTableColumnFlags_WidthFixed, 38);
                    ImGui::TableSetupColumn("Cue Name", ImGuiTableColumnFlags_WidthStretch, 1.0f);
                    ImGui::TableSetupColumn("Scene", ImGuiTableColumnFlags_WidthStretch, 1.0f);
                    ImGui::TableSetupColumn("Trans Type", ImGuiTableColumnFlags_WidthFixed, 105);
                    ImGui::TableSetupColumn("Dur", ImGuiTableColumnFlags_WidthFixed, 64);
                    ImGui::TableSetupColumn("Overlay Banner Text", ImGuiTableColumnFlags_WidthStretch, 1.1f);
                    ImGui::TableSetupColumn("FIRE", ImGuiTableColumnFlags_WidthFixed, 54);
                    ImGui::TableSetupColumn("Del", ImGuiTableColumnFlags_WidthFixed, 38);
                    ImGui::TableHeadersRow();

                    int deleteIdx = -1;
                    for (int i = 0; i < cueCount; ++i) {
                        CueItem& cue = cues[i];
                        ImGui::PushID(i);
                        ImGui::TableNextRow();
                        if (i == se->activeCueIndex()) {
                            ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, IM_COL32(36, 92, 64, 140));
                        }

                        // #
                        ImGui::TableNextColumn();
                        char idxBuf[24];
                        std::snprintf(idxBuf, sizeof(idxBuf), "%s%d",
                                      (i == se->activeCueIndex()) ? ">" : "", i + 1);
                        if (ImGui::Selectable(idxBuf, m_selectedCue == i)) {
                            m_selectedCue = i;
                        }

                        // Cue Name
                        ImGui::TableNextColumn();
                        ImGui::SetNextItemWidth(-1);
                        char nameBuf[128];
                        std::snprintf(nameBuf, sizeof(nameBuf), "%s", cue.name.c_str());
                        if (ImGui::InputText("##cueName", nameBuf, sizeof(nameBuf))) {
                            cue.name = nameBuf;
                        }

                        // Scene
                        ImGui::TableNextColumn();
                        ImGui::SetNextItemWidth(-1);
                        const char* scPreview = cue.sceneName.empty() ? "(None)" : cue.sceneName.c_str();
                        if (ImGui::BeginCombo("##cueScene", scPreview)) {
                            for (int s = 0; s < scCount; ++s) {
                                if (Scene* sp = app.getScene(s)) {
                                    const std::string& sn = sp->getName();
                                    if (ImGui::Selectable(sn.c_str(), cue.sceneName == sn)) {
                                        cue.sceneName = sn;
                                    }
                                }
                            }
                            ImGui::EndCombo();
                        }

                        // Trans Type
                        ImGui::TableNextColumn();
                        ImGui::SetNextItemWidth(-1);
                        int tt = std::clamp(cue.transitionType, 0, 4);
                        if (ImGui::Combo("##cueTrans", &tt, kTransNames, 5)) {
                            cue.transitionType = tt;
                        }

                        // Dur
                        ImGui::TableNextColumn();
                        ImGui::SetNextItemWidth(-1);
                        if (ImGui::DragFloat("##cueDur", &cue.transitionDur, 0.05f, 0.0f, 15.0f, "%.2fs")) {
                            cue.transitionDur = std::clamp(cue.transitionDur, 0.0f, 30.0f);
                        }

                        // Overlay Banner Text
                        ImGui::TableNextColumn();
                        ImGui::SetNextItemWidth(-1);
                        char banBuf[256];
                        std::snprintf(banBuf, sizeof(banBuf), "%s", cue.bannerText.c_str());
                        if (ImGui::InputText("##cueBanner", banBuf, sizeof(banBuf))) {
                            cue.bannerText = banBuf;
                        }

                        // FIRE
                        ImGui::TableNextColumn();
                        if (ImGui::Button("FIRE", ImVec2(-1, 0))) {
                            m_selectedCue = i;
                            app.fireCue(i);
                        }

                        // Del
                        ImGui::TableNextColumn();
                        if (ImGui::Button("X", ImVec2(-1, 0))) {
                            deleteIdx = i;
                        }

                        ImGui::PopID();
                    }

                    if (deleteIdx >= 0) {
                        cues.erase(cues.begin() + deleteIdx);
                        if (se->activeCueIndex() == deleteIdx) {
                            se->activeCueIndex() = -1;
                        } else if (se->activeCueIndex() > deleteIdx) {
                            se->activeCueIndex() -= 1;
                        }
                        if (m_selectedCue == deleteIdx) {
                            m_selectedCue = std::min(deleteIdx, static_cast<int>(cues.size()) - 1);
                        } else if (m_selectedCue > deleteIdx) {
                            m_selectedCue -= 1;
                        }
                    }

                    ImGui::EndTable();
                }
            }

            ImGui::EndTabItem();
        }

        // -------------------------------------------------------------------
        // TAB 3: Overlay (Logo & Banner)
        // -------------------------------------------------------------------
        if (ImGui::BeginTabItem("Overlay (Logo & Banner)")) {
            if (overlay) {
                StageOverlayConfig& cfg = overlay->config();

                ImGui::Checkbox("Enable Overlay", &cfg.enabled);
                ImGui::SliderFloat("Master Opacity", &cfg.masterOpacity, 0.0f, 1.0f, "%.2f");

                ImGui::SeparatorText("PNG Logo Overlay");
                char logoBuf[1024];
                std::snprintf(logoBuf, sizeof(logoBuf), "%s", cfg.logoPath.c_str());
                ImGui::SetNextItemWidth(std::max(120.0f, ImGui::GetContentRegionAvail().x - 180.0f));
                if (ImGui::InputText("##logoPath", logoBuf, sizeof(logoBuf))) {
                    cfg.logoPath = logoBuf;
                }
                ImGui::SameLine();
                if (ImGui::Button("Browse Logo...")) {
                    std::string p = Platform::openFileDialog(
                        "Choose PNG Logo",
                        "Images (*.png;*.jpg;*.bmp)|*.png;*.jpg;*.bmp|All files|*.*");
                    if (!p.empty()) cfg.logoPath = p;
                }
                ImGui::SameLine();
                if (ImGui::Button("Clear##clearLogo")) {
                    cfg.logoPath.clear();
                }

                static const char* kCorners[] = {"Top-Left", "Top-Right", "Bottom-Left", "Bottom-Right", "Center"};
                cfg.logoCorner = std::clamp(cfg.logoCorner, 0, 4);
                ImGui::Combo("Logo Corner", &cfg.logoCorner, kCorners, 5);
                ImGui::SliderFloat("Logo Scale", &cfg.logoScale, 0.02f, 0.80f, "%.2f");
                ImGui::SliderFloat("Logo Opacity", &cfg.logoOpacity, 0.0f, 1.0f, "%.2f");
                ImGui::SliderFloat("Margin (px)", &cfg.marginPx, 0.0f, 200.0f, "%.0f px");

                ImGui::SeparatorText("Banner Overlay");
                ImGui::Checkbox("Show Banner", &cfg.showBanner);

                char titleBuf[256];
                std::snprintf(titleBuf, sizeof(titleBuf), "%s", cfg.bannerTitle.c_str());
                if (ImGui::InputText("Title", titleBuf, sizeof(titleBuf))) {
                    cfg.bannerTitle = titleBuf;
                }

                char subBuf[256];
                std::snprintf(subBuf, sizeof(subBuf), "%s", cfg.bannerSubtitle.c_str());
                if (ImGui::InputText("Subtitle", subBuf, sizeof(subBuf))) {
                    cfg.bannerSubtitle = subBuf;
                }

                static const char* kBannerPos[] = {"Bottom", "Top", "Center"};
                cfg.bannerPosition = std::clamp(cfg.bannerPosition, 0, 2);
                ImGui::Combo("Position", &cfg.bannerPosition, kBannerPos, 3);
                ImGui::SliderFloat("Font Size", &cfg.bannerFontSize, 12.0f, 160.0f, "%.0f px");
                ImGui::SliderFloat("Text Opacity", &cfg.bannerOpacity, 0.0f, 1.0f, "%.2f");
                ImGui::SliderFloat("Backdrop Alpha", &cfg.bannerBgAlpha, 0.0f, 1.0f, "%.2f");
                ImGui::ColorEdit4("Banner Color", cfg.bannerColor);
            }

            ImGui::EndTabItem();
        }

        // -------------------------------------------------------------------
        // TAB 4: Track Player & Sync
        // -------------------------------------------------------------------
        if (ImGui::BeginTabItem("Track Player & Sync")) {
            // 1. WAV Track Player
            ImGui::SeparatorText("WAV Track Player");
            if (player) {
                if (ImGui::Button("Load WAV...")) {
                    std::string p = Platform::openFileDialog(
                        "Load WAV Track",
                        "WAV Audio (*.wav)|*.wav|All files|*.*");
                    if (!p.empty()) player->loadFile(p);
                }

                const bool loaded = player->isLoaded();
                const bool playing = player->isPlaying();

                ImGui::SameLine();
                ImGui::BeginDisabled(!loaded);
                if (ImGui::Button(playing ? "Pause" : "Play", ImVec2(70, 0))) {
                    if (playing) player->pause();
                    else player->play();
                }
                ImGui::SameLine();
                if (ImGui::Button("Stop", ImVec2(60, 0))) {
                    player->stop();
                }
                ImGui::EndDisabled();

                ImGui::SameLine();
                bool loop = player->isLooping();
                if (ImGui::Checkbox("Loop", &loop)) {
                    player->setLoop(loop);
                }

                const std::string trackName = player->getTrackName();
                ImGui::Text("Active Track: %s", trackName.empty() ? "(None)" : trackName.c_str());
                if (!player->getLastError().empty()) {
                    ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f),
                                       "Error: %s", player->getLastError().c_str());
                }

                const double dur = player->getDuration();
                float pos = static_cast<float>(player->getPosition());
                const float maxDur = static_cast<float>(std::max(0.0, dur));
                const int posSec = std::max(0, static_cast<int>(pos));
                const int durSec = std::max(0, static_cast<int>(maxDur));
                char timeFmt[48];
                std::snprintf(timeFmt, sizeof(timeFmt), "%02d:%02d / %02d:%02d",
                              posSec / 60, posSec % 60, durSec / 60, durSec % 60);

                ImGui::BeginDisabled(!loaded || maxDur <= 0.0f);
                if (ImGui::SliderFloat("Seek", &pos, 0.0f, maxDur > 0.0f ? maxDur : 1.0f, timeFmt)) {
                    player->seek(static_cast<double>(pos));
                }
                ImGui::EndDisabled();

                float vol = player->getVolume();
                if (ImGui::SliderFloat("Volume", &vol, 0.0f, 1.5f, "%.2f")) {
                    player->setVolume(vol);
                }
            }

            // 2. Audio Auto-Gain (AGC) & Auto-BPM
            ImGui::SeparatorText("Audio Auto-Gain (AGC) & Auto-BPM");
            if (analyzer) {
                bool agc = analyzer->isAutoGain();
                if (ImGui::Checkbox("Auto-Gain (AGC)", &agc)) {
                    analyzer->setAutoGain(agc);
                }
                float agcTarget = analyzer->getAutoGainTarget();
                if (ImGui::SliderFloat("AGC Target", &agcTarget, 0.10f, 0.95f, "%.2f")) {
                    analyzer->setAutoGainTarget(agcTarget);
                }
                ImGui::Text("Current Gain: %.2fx", analyzer->getCurrentAgcGain());

                ImGui::Text("Detected: %.1f BPM (Conf %.0f%%)",
                            analyzer->getDetectedBpm(),
                            analyzer->getBpmConfidence() * 100.0f);
                ImGui::SameLine();
                bool autoBpmSync = analyzer->isAutoBpmSync();
                if (ImGui::Checkbox("Auto-Sync Transport BPM", &autoBpmSync)) {
                    analyzer->setAutoBpmSync(autoBpmSync);
                }
            }

            // 3. LAN Beat-Link
            ImGui::SeparatorText("LAN Beat-Link");
            if (lan) {
                if (!m_lanUiInit) {
                    m_lanMode = static_cast<int>(lan->getMode());
                    m_lanPort = lan->getPort();
                    m_lanUiInit = true;
                }

                static const char* kLanModes[] = {"Off", "Master", "Follower"};
                m_lanMode = std::clamp(m_lanMode, 0, 2);
                ImGui::SetNextItemWidth(130);
                ImGui::Combo("Mode##lanMode", &m_lanMode, kLanModes, 3);

                ImGui::SameLine();
                ImGui::SetNextItemWidth(110);
                if (ImGui::InputInt("Port##lanPort", &m_lanPort)) {
                    m_lanPort = std::clamp(m_lanPort, 1024, 65535);
                }

                ImGui::SameLine();
                if (ImGui::Button("Apply / Start")) {
                    const auto mode = static_cast<LanSyncMode>(m_lanMode);
                    if (mode == LanSyncMode::Off) lan->stop();
                    else lan->start(mode, m_lanPort);
                }
                ImGui::SameLine();
                if (ImGui::Button("Stop##lanStop")) {
                    lan->stop();
                    m_lanMode = 0;
                }

                ImGui::Text("Status: %s  |  Peer: %s  |  Packets: %d",
                            lan->getStatus().c_str(),
                            lan->peerAddress().empty() ? "(none)" : lan->peerAddress().c_str(),
                            lan->packetCount());
                if (lan->hasRemoteClock()) {
                    ImGui::TextDisabled("Remote Clock: %.1f BPM  |  Beats: %.2f  |  %s",
                                        lan->remoteBpm(),
                                        lan->remoteBeats(),
                                        lan->remotePlaying() ? "Playing" : "Paused");
                }
            }

            // 4. MIDI LED Feedback
            ImGui::SeparatorText("MIDI LED Feedback");
            if (midiFb) {
                static const char* kProfiles[] = {"Off", "Generic Note", "Novation Launchpad", "Akai APC"};
                int prof = std::clamp(static_cast<int>(midiFb->profile), 0, 3);
                if (ImGui::Combo("Profile", &prof, kProfiles, 4)) {
                    midiFb->profile = static_cast<MidiLedProfile>(prof);
                }

                int ch = std::clamp(midiFb->channel, 1, 16);
                if (ImGui::SliderInt("Channel", &ch, 1, 16, "Ch %d")) {
                    midiFb->channel = ch;
                }

                const float noteW = 105.0f;
                ImGui::SetNextItemWidth(noteW);
                if (ImGui::InputInt("Scene Base Note", &midiFb->sceneBaseNote)) {
                    midiFb->sceneBaseNote = std::clamp(midiFb->sceneBaseNote, -1, 127);
                }
                ImGui::SameLine();
                ImGui::SetNextItemWidth(noteW);
                if (ImGui::InputInt("Preset Base Note", &midiFb->presetBaseNote)) {
                    midiFb->presetBaseNote = std::clamp(midiFb->presetBaseNote, -1, 127);
                }

                ImGui::SetNextItemWidth(noteW);
                if (ImGui::InputInt("Blackout Note", &midiFb->blackoutNote)) {
                    midiFb->blackoutNote = std::clamp(midiFb->blackoutNote, -1, 127);
                }
                ImGui::SameLine();
                ImGui::SetNextItemWidth(noteW);
                if (ImGui::InputInt("Freeze Note", &midiFb->freezeNote)) {
                    midiFb->freezeNote = std::clamp(midiFb->freezeNote, -1, 127);
                }

                ImGui::SetNextItemWidth(noteW);
                if (ImGui::InputInt("Strobe Note", &midiFb->strobeNote)) {
                    midiFb->strobeNote = std::clamp(midiFb->strobeNote, -1, 127);
                }
                ImGui::SameLine();
                ImGui::SetNextItemWidth(noteW);
                if (ImGui::InputInt("Panic Note", &midiFb->panicNote)) {
                    midiFb->panicNote = std::clamp(midiFb->panicNote, -1, 127);
                }

                ImGui::SetNextItemWidth(noteW);
                if (ImGui::InputInt("AutoPilot Note", &midiFb->autoPilotNote)) {
                    midiFb->autoPilotNote = std::clamp(midiFb->autoPilotNote, -1, 127);
                }
                ImGui::SameLine();
                ImGui::SetNextItemWidth(noteW);
                if (ImGui::InputInt("Play Note", &midiFb->playNote)) {
                    midiFb->playNote = std::clamp(midiFb->playNote, -1, 127);
                }

                if (ImGui::Button("Force Refresh LEDs")) {
                    midiFb->forceRefresh();
                }
            }

            // 5. Autosave
            ImGui::SeparatorText("Autosave");
            if (se) {
                bool autoSave = se->isAutosaveEnabled();
                if (ImGui::Checkbox("Enable Autosave", &autoSave)) {
                    se->setAutosaveEnabled(autoSave);
                }
                float interval = se->getAutosaveIntervalSec();
                ImGui::BeginDisabled(!autoSave);
                if (ImGui::SliderFloat("Autosave Interval (s)", &interval, 10.0f, 600.0f, "%.0f s")) {
                    se->setAutosaveIntervalSec(interval);
                }
                ImGui::EndDisabled();
            }

            ImGui::EndTabItem();
        }

        // -------------------------------------------------------------------
        // TAB 5: Module Profiler
        // -------------------------------------------------------------------
        if (ImGui::BeginTabItem("Module Profiler")) {
            Scene* curScene = app.getCurrentScene();
            const float fps = renderer ? renderer->getStats().fps : 0.0f;
            const float frameMs = renderer ? renderer->getStats().frameTimeMs : 0.0f;

            if (!curScene || !curScene->getModuleGraph()) {
                ImGui::TextDisabled("No active scene.");
                ImGui::Text("Live FPS: %.1f (%.2f ms/frame)", fps, frameMs);
            } else {
                std::vector<Module*> mods;
                const auto& graphMods = curScene->getModuleGraph()->getModules();
                mods.reserve(graphMods.size());
                float totalMs = 0.0f;
                for (const auto& mp : graphMods) {
                    if (!mp) continue;
                    mods.push_back(mp.get());
                    totalMs += mp->getLastRenderMs();
                }
                std::sort(mods.begin(), mods.end(), [](const Module* a, const Module* b) {
                    return a->getLastRenderMs() > b->getLastRenderMs();
                });

                ImGui::Text("Scene: %s  |  Modules: %d  |  Total Module Time: %.2f ms  |  Live FPS: %.1f (%.2f ms)",
                            curScene->getName().c_str(),
                            static_cast<int>(mods.size()),
                            totalMs,
                            fps,
                            frameMs);

                if (ImGui::BeginTable("##ModuleProfilerTable", 6,
                                      ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
                                      ImGuiTableFlags_ScrollY | ImGuiTableFlags_Resizable,
                                      ImVec2(0, 0))) {
                    ImGui::TableSetupColumn("Module", ImGuiTableColumnFlags_WidthStretch, 1.2f);
                    ImGui::TableSetupColumn("Type", ImGuiTableColumnFlags_WidthFixed, 110);
                    ImGui::TableSetupColumn("ms", ImGuiTableColumnFlags_WidthFixed, 72);
                    ImGui::TableSetupColumn("Load", ImGuiTableColumnFlags_WidthStretch, 1.3f);
                    ImGui::TableSetupColumn("On", ImGuiTableColumnFlags_WidthFixed, 38);
                    ImGui::TableSetupColumn("Bypass", ImGuiTableColumnFlags_WidthFixed, 56);
                    ImGui::TableHeadersRow();

                    for (int i = 0; i < static_cast<int>(mods.size()); ++i) {
                        Module* m = mods[i];
                        const float ms = m->getLastRenderMs();
                        ImGui::PushID(i);
                        ImGui::TableNextRow();

                        ImGui::TableNextColumn();
                        ImGui::TextUnformatted(m->getName().c_str());

                        ImGui::TableNextColumn();
                        ImGui::TextDisabled("%s", m->getTypeName().c_str());

                        ImGui::TableNextColumn();
                        ImGui::Text("%.2f ms", ms);

                        ImGui::TableNextColumn();
                        ImVec4 barCol;
                        if (ms < 2.0f) {
                            barCol = ImVec4(0.20f, 0.78f, 0.35f, 1.0f);
                        } else if (ms <= 6.0f) {
                            barCol = ImVec4(0.92f, 0.75f, 0.15f, 1.0f);
                        } else {
                            barCol = ImVec4(0.90f, 0.22f, 0.22f, 1.0f);
                        }
                        const float frac = std::clamp(ms / 16.67f, 0.0f, 1.0f);
                        char msOverlay[32];
                        std::snprintf(msOverlay, sizeof(msOverlay), "%.2f ms", ms);
                        ImGui::PushStyleColor(ImGuiCol_PlotHistogram, barCol);
                        ImGui::ProgressBar(frac, ImVec2(-1.0f, 0.0f), msOverlay);
                        ImGui::PopStyleColor();

                        ImGui::TableNextColumn();
                        bool powered = m->isPowered();
                        if (ImGui::Checkbox("##on", &powered)) {
                            m->setPowered(powered);
                        }

                        ImGui::TableNextColumn();
                        bool bypassed = m->isBypassed();
                        if (ImGui::Checkbox("##bypass", &bypassed)) {
                            m->setBypassed(bypassed);
                        }

                        ImGui::PopID();
                    }

                    ImGui::EndTable();
                }
            }

            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }

    ImGui::End();
}

} // namespace Fractal
