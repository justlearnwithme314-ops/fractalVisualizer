// StageEngine.h - Live stage automation: AutoPilot, Cue List, Beat Quantization, Dual-Deck Crossfade & Safety

#pragma once

#include <nlohmann/json_fwd.hpp>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace Fractal {

struct AutoPilotConfig {
    bool enabled = false;
    int mode = 0;               // 0 = Sequential, 1 = Shuffle, 2 = PingPong
    int trigger = 0;            // 0 = Timer (intervalSec), 1 = Bars (intervalBars), 2 = Drop (onset >= dropThreshold)
    float intervalSec = 16.0f;
    int intervalBars = 8;
    float dropThreshold = 0.72f;
    float minCooldownSec = 4.0f;
    std::vector<std::string> excludedScenes;

    bool isExcluded(const std::string& sceneName) const;
    void setExcluded(const std::string& sceneName, bool ex);
};

struct CueItem {
    std::string name = "Cue";
    std::string sceneName;
    int transitionType = 1;
    float transitionDur = 0.8f;
    int presetSlot = -1;
    float bpmOverride = 0.0f;
    std::string bannerText;
};

enum class QuantizeMode {
    Immediate = 0,
    NextBeat = 1,
    NextBar = 2
};

struct QueuedAction {
    enum Kind {
        None = 0,
        SceneSwitch = 1,
        PresetSlot = 2,
        CueFire = 3
    };

    Kind kind = None;
    int index = -1;
    std::string label;
};

struct DeckState {
    bool enabled = false;
    int deckA = 0;
    int deckB = 1;
    float crossfader = 0.0f;
    int crossfaderMidiCC = -1;
    bool autoFading = false;
    float autoFadeTarget = 1.0f;
    float autoFadeSpeed = 1.2f;
};

class StageEngine {
public:
    StageEngine();

    AutoPilotConfig& autoPilot() { return m_autoPilot; }
    const AutoPilotConfig& autoPilot() const { return m_autoPilot; }

    std::vector<CueItem>& cues() { return m_cues; }
    const std::vector<CueItem>& cues() const { return m_cues; }

    int& activeCueIndex() { return m_activeCueIndex; }
    int activeCueIndex() const { return m_activeCueIndex; }

    QuantizeMode getQuantizeMode() const { return m_quantizeMode; }
    void setQuantizeMode(QuantizeMode m) { m_quantizeMode = m; }

    const QueuedAction& getQueuedAction() const { return m_queued; }
    void clearQueuedAction();

    DeckState& deck() { return m_deck; }
    const DeckState& deck() const { return m_deck; }

    bool isStageLocked() const { return m_stageLocked; }
    void setStageLocked(bool v) { m_stageLocked = v; }

    bool isGlobalPanic() const { return m_globalPanic; }
    void setGlobalPanic(bool v) { m_globalPanic = v; }

    bool isAutosaveEnabled() const { return m_autosaveEnabled; }
    void setAutosaveEnabled(bool v) { m_autosaveEnabled = v; }

    float getAutosaveIntervalSec() const { return m_autosaveIntervalSec; }
    void setAutosaveIntervalSec(float s);

    void updateAutoPilot(
        float dt,
        int sceneCount,
        int curSceneIdx,
        int barIndex,
        float onset,
        const std::function<std::string(int)>& sceneNameAt,
        const std::function<void(int)>& onTriggerScene);

    bool queueOrExecute(const QueuedAction& action, std::function<void(const QueuedAction&)> execNow);
    bool pollQuantizedTrigger(int beatIndex, int barIndex, QueuedAction& outAction);

    void startAutoFade(float target, float durationSec = 0.8f);
    void updateAutoFade(float dt);

    nlohmann::json toJSON() const;
    void fromJSON(const nlohmann::json& j);

private:
    int selectNextAutoPilotScene(
        int sceneCount,
        int curSceneIdx,
        const std::function<std::string(int)>& sceneNameAt);

    AutoPilotConfig m_autoPilot;
    std::vector<CueItem> m_cues;
    int m_activeCueIndex = -1;

    QuantizeMode m_quantizeMode = QuantizeMode::Immediate;
    QueuedAction m_queued;
    int m_lastBeatTriggered = -1;
    int m_lastBarTriggered = -1;
    bool m_hasClockBaseline = false;
    bool m_quantizeNeedsBaseline = false;

    DeckState m_deck;
    bool m_stageLocked = false;
    bool m_globalPanic = false;
    bool m_autosaveEnabled = true;
    float m_autosaveIntervalSec = 120.0f;

    // AutoPilot runtime state
    float m_autoPilotTimer = 0.0f;
    float m_autoPilotCooldown = 0.0f;
    int m_lastAutoPilotBar = -1;
    int m_autoPilotDir = 1;
    uint32_t m_rngState = 0x13579BDFu;
};

} // namespace Fractal
