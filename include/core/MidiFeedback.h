// MidiFeedback.h - MIDI controller LED feedback (Generic / Novation Launchpad / Akai APC)

#pragma once

#include <nlohmann/json_fwd.hpp>
#include <array>

namespace Fractal {

class MidiOutput;

enum class MidiLedProfile {
    Off = 0,
    Generic = 1,
    Launchpad = 2,
    AkaiAPC = 3
};

class MidiFeedback {
public:
    MidiFeedback();

    MidiLedProfile profile = MidiLedProfile::Off;
    int channel = 1;
    int sceneBaseNote = 36;
    int presetBaseNote = 48;
    int blackoutNote = 60;
    int freezeNote = 61;
    int strobeNote = 62;
    int panicNote = 63;
    int autoPilotNote = 64;
    int playNote = 65;

    void forceRefresh();

    void sync(
        MidiOutput* out,
        int activeScene,
        int sceneCount,
        const std::array<bool, 10>& presetOccupied,
        bool blackout,
        bool freeze,
        bool strobe,
        bool panic,
        bool autoPilot,
        bool playing);

    nlohmann::json toJSON() const;
    void fromJSON(const nlohmann::json& j);

private:
    std::array<int, 128> m_lastVel{};
    MidiLedProfile m_lastProfile = MidiLedProfile::Off;
    int m_lastChannel = 1;
};

} // namespace Fractal
