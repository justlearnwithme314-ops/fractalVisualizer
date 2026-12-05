// StageEngine.cpp - Live stage automation, cue list, beat quantization, dual-deck crossfade

#include "core/StageEngine.h"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <cstdint>

using json = nlohmann::json;

namespace Fractal {

bool AutoPilotConfig::isExcluded(const std::string& sceneName) const {
    return std::find(excludedScenes.begin(), excludedScenes.end(), sceneName) != excludedScenes.end();
}

void AutoPilotConfig::setExcluded(const std::string& sceneName, bool ex) {
    auto it = std::find(excludedScenes.begin(), excludedScenes.end(), sceneName);
    if (ex) {
        if (it == excludedScenes.end() && !sceneName.empty()) {
            excludedScenes.push_back(sceneName);
        }
    } else {
        if (it != excludedScenes.end()) {
            excludedScenes.erase(it);
        }
    }
}

StageEngine::StageEngine() = default;

void StageEngine::clearQueuedAction() {
    m_queued = QueuedAction{};
    m_quantizeNeedsBaseline = false;
}

void StageEngine::setAutosaveIntervalSec(float s) {
    m_autosaveIntervalSec = std::clamp(s, 10.0f, 3600.0f);
}

int StageEngine::selectNextAutoPilotScene(
    int sceneCount,
    int curSceneIdx,
    const std::function<std::string(int)>& sceneNameAt) {
    if (sceneCount <= 0) return -1;

    std::vector<int> eligible;
    eligible.reserve(static_cast<size_t>(sceneCount));
    for (int i = 0; i < sceneCount; ++i) {
        if (sceneNameAt) {
            const std::string name = sceneNameAt(i);
            if (!name.empty() && m_autoPilot.isExcluded(name)) {
                continue;
            }
        }
        eligible.push_back(i);
    }

    if (eligible.empty()) return -1;
    if (eligible.size() == 1) {
        return (eligible[0] != curSceneIdx) ? eligible[0] : -1;
    }

    const int mode = std::clamp(m_autoPilot.mode, 0, 2);

    if (mode == 1) {
        // Shuffle: pick uniformly among eligible scenes other than curSceneIdx
        std::vector<int> choices;
        choices.reserve(eligible.size());
        for (int idx : eligible) {
            if (idx != curSceneIdx) choices.push_back(idx);
        }
        if (choices.empty()) return -1;
        // Xorshift32 PRNG
        uint32_t x = m_rngState ? m_rngState : 0x2468ACE1u;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        m_rngState = x;
        return choices[static_cast<size_t>(x % static_cast<uint32_t>(choices.size()))];
    }

    if (mode == 2) {
        // PingPong: walk forward/backward through eligible list
        int pos = -1;
        for (int i = 0; i < static_cast<int>(eligible.size()); ++i) {
            if (eligible[i] == curSceneIdx) {
                pos = i;
                break;
            }
        }
        if (pos < 0) {
            return eligible.front();
        }
        if (m_autoPilotDir >= 0) {
            if (pos + 1 < static_cast<int>(eligible.size())) {
                return eligible[pos + 1];
            }
            m_autoPilotDir = -1;
            return eligible[pos - 1];
        } else {
            if (pos - 1 >= 0) {
                return eligible[pos - 1];
            }
            m_autoPilotDir = 1;
            return eligible[pos + 1];
        }
    }

    // Sequential (mode == 0)
    for (int idx : eligible) {
        if (idx > curSceneIdx) return idx;
    }
    return eligible.front();
}

void StageEngine::updateAutoPilot(
    float dt,
    int sceneCount,
    int curSceneIdx,
    int barIndex,
    float onset,
    const std::function<std::string(int)>& sceneNameAt,
    const std::function<void(int)>& onTriggerScene) {
    if (!m_autoPilot.enabled || sceneCount <= 1 || !onTriggerScene) {
        m_autoPilotTimer = 0.0f;
        m_autoPilotCooldown = 0.0f;
        m_lastAutoPilotBar = barIndex;
        return;
    }

    const float clampedDt = std::max(0.0f, dt);
    m_autoPilotTimer += clampedDt;
    m_autoPilotCooldown = std::max(0.0f, m_autoPilotCooldown - clampedDt);

    if (m_lastAutoPilotBar < 0 || barIndex < m_lastAutoPilotBar) {
        m_lastAutoPilotBar = barIndex;
    }

    if (m_autoPilotCooldown > 0.0f) {
        return;
    }

    bool shouldTrigger = false;
    const int trig = std::clamp(m_autoPilot.trigger, 0, 2);
    if (trig == 0) {
        const float interval = std::max(0.5f, m_autoPilot.intervalSec);
        if (m_autoPilotTimer >= interval) {
            shouldTrigger = true;
        }
    } else if (trig == 1) {
        const int bars = std::max(1, m_autoPilot.intervalBars);
        if (barIndex - m_lastAutoPilotBar >= bars) {
            shouldTrigger = true;
        }
    } else {
        if (onset >= m_autoPilot.dropThreshold) {
            shouldTrigger = true;
        }
    }

    if (!shouldTrigger) {
        return;
    }

    const int nextIdx = selectNextAutoPilotScene(sceneCount, curSceneIdx, sceneNameAt);
    if (nextIdx >= 0 && nextIdx != curSceneIdx) {
        m_autoPilotTimer = 0.0f;
        m_lastAutoPilotBar = barIndex;
        m_autoPilotCooldown = std::max(0.0f, m_autoPilot.minCooldownSec);
        onTriggerScene(nextIdx);
    }
}

bool StageEngine::queueOrExecute(const QueuedAction& action, std::function<void(const QueuedAction&)> execNow) {
    if (action.kind == QueuedAction::None) {
        return false;
    }
    if (m_quantizeMode == QuantizeMode::Immediate) {
        m_queued = QueuedAction{};
        m_quantizeNeedsBaseline = false;
        if (execNow) {
            execNow(action);
        }
        return true;
    }
    m_queued = action;
    if (!m_hasClockBaseline) {
        m_quantizeNeedsBaseline = true;
    }
    return false;
}

bool StageEngine::pollQuantizedTrigger(int beatIndex, int barIndex, QueuedAction& outAction) {
    if (m_queued.kind == QueuedAction::None) {
        m_lastBeatTriggered = beatIndex;
        m_lastBarTriggered = barIndex;
        m_hasClockBaseline = true;
        m_quantizeNeedsBaseline = false;
        return false;
    }

    if (m_quantizeNeedsBaseline || !m_hasClockBaseline) {
        m_lastBeatTriggered = beatIndex;
        m_lastBarTriggered = barIndex;
        m_hasClockBaseline = true;
        m_quantizeNeedsBaseline = false;
        return false;
    }

    bool fire = false;
    if (m_quantizeMode == QuantizeMode::NextBeat) {
        fire = (beatIndex != m_lastBeatTriggered);
    } else if (m_quantizeMode == QuantizeMode::NextBar) {
        fire = (barIndex != m_lastBarTriggered);
    } else {
        fire = true;
    }

    if (!fire) {
        return false;
    }

    outAction = m_queued;
    m_queued = QueuedAction{};
    m_lastBeatTriggered = beatIndex;
    m_lastBarTriggered = barIndex;
    return true;
}

void StageEngine::startAutoFade(float target, float durationSec) {
    m_deck.autoFadeTarget = std::clamp(target, 0.0f, 1.0f);
    const float dist = std::abs(m_deck.autoFadeTarget - m_deck.crossfader);
    if (dist <= 1e-4f) {
        m_deck.crossfader = m_deck.autoFadeTarget;
        m_deck.autoFading = false;
        return;
    }
    const float dur = std::max(0.01f, durationSec);
    m_deck.autoFadeSpeed = dist / dur;
    m_deck.autoFading = true;
}

void StageEngine::updateAutoFade(float dt) {
    if (!m_deck.autoFading || dt <= 0.0f) {
        return;
    }
    const float step = std::max(0.01f, m_deck.autoFadeSpeed) * dt;
    const float diff = m_deck.autoFadeTarget - m_deck.crossfader;
    if (std::abs(diff) <= step) {
        m_deck.crossfader = std::clamp(m_deck.autoFadeTarget, 0.0f, 1.0f);
        m_deck.autoFading = false;
    } else {
        m_deck.crossfader = std::clamp(m_deck.crossfader + (diff > 0.0f ? step : -step), 0.0f, 1.0f);
    }
}

json StageEngine::toJSON() const {
    json j;

    j["autoPilot"] = {
        {"enabled", m_autoPilot.enabled},
        {"mode", m_autoPilot.mode},
        {"trigger", m_autoPilot.trigger},
        {"intervalSec", m_autoPilot.intervalSec},
        {"intervalBars", m_autoPilot.intervalBars},
        {"dropThreshold", m_autoPilot.dropThreshold},
        {"minCooldownSec", m_autoPilot.minCooldownSec},
        {"excludedScenes", m_autoPilot.excludedScenes}
    };

    json cuesArr = json::array();
    for (const auto& c : m_cues) {
        cuesArr.push_back({
            {"name", c.name},
            {"sceneName", c.sceneName},
            {"transitionType", c.transitionType},
            {"transitionDur", c.transitionDur},
            {"presetSlot", c.presetSlot},
            {"bpmOverride", c.bpmOverride},
            {"bannerText", c.bannerText}
        });
    }
    j["cues"] = cuesArr;
    j["activeCueIndex"] = m_activeCueIndex;
    j["quantizeMode"] = static_cast<int>(m_quantizeMode);

    j["deck"] = {
        {"enabled", m_deck.enabled},
        {"deckA", m_deck.deckA},
        {"deckB", m_deck.deckB},
        {"crossfader", m_deck.crossfader},
        {"crossfaderMidiCC", m_deck.crossfaderMidiCC},
        {"autoFadeSpeed", m_deck.autoFadeSpeed}
    };

    j["stageLocked"] = m_stageLocked;
    j["autosaveEnabled"] = m_autosaveEnabled;
    j["autosaveIntervalSec"] = m_autosaveIntervalSec;

    return j;
}

void StageEngine::fromJSON(const json& j) {
    m_cues.clear();
    m_queued = QueuedAction{};
    m_quantizeNeedsBaseline = false;
    m_globalPanic = false;

    if (!j.is_object()) return;

    if (j.contains("autoPilot") && j["autoPilot"].is_object()) {
        const auto& ap = j["autoPilot"];
        m_autoPilot.enabled = ap.value("enabled", false);
        m_autoPilot.mode = std::clamp(ap.value("mode", 0), 0, 2);
        m_autoPilot.trigger = std::clamp(ap.value("trigger", 0), 0, 2);
        m_autoPilot.intervalSec = std::clamp(ap.value("intervalSec", 16.0f), 0.5f, 3600.0f);
        m_autoPilot.intervalBars = std::clamp(ap.value("intervalBars", 8), 1, 512);
        m_autoPilot.dropThreshold = std::clamp(ap.value("dropThreshold", 0.72f), 0.05f, 1.0f);
        m_autoPilot.minCooldownSec = std::clamp(ap.value("minCooldownSec", 4.0f), 0.0f, 300.0f);
        m_autoPilot.excludedScenes.clear();
        if (ap.contains("excludedScenes") && ap["excludedScenes"].is_array()) {
            for (const auto& s : ap["excludedScenes"]) {
                if (s.is_string()) {
                    m_autoPilot.excludedScenes.push_back(s.get<std::string>());
                }
            }
        }
    }

    if (j.contains("cues") && j["cues"].is_array()) {
        for (const auto& jc : j["cues"]) {
            if (!jc.is_object()) continue;
            CueItem c;
            c.name = jc.value("name", "Cue");
            c.sceneName = jc.value("sceneName", "");
            c.transitionType = std::clamp(jc.value("transitionType", 1), 0, 10);
            c.transitionDur = std::clamp(jc.value("transitionDur", 0.8f), 0.0f, 30.0f);
            c.presetSlot = std::clamp(jc.value("presetSlot", -1), -1, 9);
            c.bpmOverride = std::clamp(jc.value("bpmOverride", 0.0f), 0.0f, 300.0f);
            c.bannerText = jc.value("bannerText", "");
            m_cues.push_back(std::move(c));
        }
    }

    m_activeCueIndex = j.value("activeCueIndex", -1);
    if (m_activeCueIndex >= static_cast<int>(m_cues.size())) {
        m_activeCueIndex = -1;
    }

    m_quantizeMode = static_cast<QuantizeMode>(std::clamp(j.value("quantizeMode", 0), 0, 2));

    if (j.contains("deck") && j["deck"].is_object()) {
        const auto& jd = j["deck"];
        m_deck.enabled = jd.value("enabled", false);
        m_deck.deckA = std::max(0, jd.value("deckA", 0));
        m_deck.deckB = std::max(0, jd.value("deckB", 1));
        m_deck.crossfader = std::clamp(jd.value("crossfader", 0.0f), 0.0f, 1.0f);
        m_deck.crossfaderMidiCC = std::clamp(jd.value("crossfaderMidiCC", -1), -1, 127);
        m_deck.autoFadeSpeed = std::clamp(jd.value("autoFadeSpeed", 1.2f), 0.05f, 100.0f);
        m_deck.autoFading = false;
    }

    m_stageLocked = j.value("stageLocked", false);
    m_autosaveEnabled = j.value("autosaveEnabled", true);
    setAutosaveIntervalSec(j.value("autosaveIntervalSec", 120.0f));
}

} // namespace Fractal
