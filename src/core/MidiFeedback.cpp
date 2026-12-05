// MidiFeedback.cpp - MIDI controller LED feedback implementation

#include "core/MidiFeedback.h"
#include "core/MidiOutput.h"

#include <nlohmann/json.hpp>
#include <algorithm>

using json = nlohmann::json;

namespace Fractal {

MidiFeedback::MidiFeedback() {
    forceRefresh();
}

void MidiFeedback::forceRefresh() {
    m_lastVel.fill(-1);
}

void MidiFeedback::sync(
    MidiOutput* out,
    int activeScene,
    int sceneCount,
    const std::array<bool, 10>& presetOccupied,
    bool blackout,
    bool freeze,
    bool strobe,
    bool panic,
    bool autoPilot,
    bool playing) {
    if (profile == MidiLedProfile::Off || !out || !out->isOpen()) {
        return;
    }

    const int ch = std::clamp(channel, 1, 16);
    if (profile != m_lastProfile || ch != m_lastChannel) {
        forceRefresh();
        m_lastProfile = profile;
        m_lastChannel = ch;
    }

    int velOff = 0;
    int velDim = 32;
    int velActive = 127;
    int velWarn = 127;

    switch (profile) {
        case MidiLedProfile::Generic:
            velOff = 0;
            velDim = 32;
            velActive = 127;
            velWarn = 127;
            break;
        case MidiLedProfile::Launchpad:
            velOff = 0;
            velDim = 13;    // Amber
            velActive = 21; // Green
            velWarn = 5;    // Red
            break;
        case MidiLedProfile::AkaiAPC:
            velOff = 0;
            velDim = 3;
            velActive = 1;
            velWarn = 5;
            break;
        case MidiLedProfile::Off:
            return;
    }

    std::array<int, 128> desired;
    desired.fill(-1);

    auto setNote = [&](int note, int vel) {
        if (note >= 0 && note < 128) {
            desired[static_cast<size_t>(note)] = vel;
        }
    };

    // Scene pads (up to 12 slots: default notes 36..47)
    if (sceneBaseNote >= 0) {
        for (int i = 0; i < 12; ++i) {
            const int vel = (i < sceneCount) ? ((i == activeScene) ? velActive : velDim) : velOff;
            setNote(sceneBaseNote + i, vel);
        }
    }

    // Preset pads (10 slots: default notes 48..57)
    if (presetBaseNote >= 0) {
        for (int i = 0; i < 10; ++i) {
            setNote(presetBaseNote + i, presetOccupied[static_cast<size_t>(i)] ? velDim : velOff);
        }
    }

    // Master / transport status LEDs
    setNote(blackoutNote, blackout ? velWarn : velOff);
    setNote(freezeNote, freeze ? velActive : velOff);
    setNote(strobeNote, strobe ? velWarn : velOff);
    setNote(panicNote, panic ? velWarn : velOff);
    setNote(autoPilotNote, autoPilot ? velActive : velOff);
    setNote(playNote, playing ? velActive : velOff);

    for (int note = 0; note < 128; ++note) {
        const int vel = desired[static_cast<size_t>(note)];
        if (vel >= 0 && vel != m_lastVel[static_cast<size_t>(note)]) {
            if (out->sendNoteOn(ch, note, vel)) {
                m_lastVel[static_cast<size_t>(note)] = vel;
            }
        }
    }
}

json MidiFeedback::toJSON() const {
    return {
        {"profile", static_cast<int>(profile)},
        {"channel", channel},
        {"sceneBaseNote", sceneBaseNote},
        {"presetBaseNote", presetBaseNote},
        {"blackoutNote", blackoutNote},
        {"freezeNote", freezeNote},
        {"strobeNote", strobeNote},
        {"panicNote", panicNote},
        {"autoPilotNote", autoPilotNote},
        {"playNote", playNote}
    };
}

void MidiFeedback::fromJSON(const json& j) {
    if (!j.is_object()) return;
    profile = static_cast<MidiLedProfile>(std::clamp(j.value("profile", 0), 0, 3));
    channel = std::clamp(j.value("channel", 1), 1, 16);
    sceneBaseNote = std::clamp(j.value("sceneBaseNote", 36), -1, 127);
    presetBaseNote = std::clamp(j.value("presetBaseNote", 48), -1, 127);
    blackoutNote = std::clamp(j.value("blackoutNote", 60), -1, 127);
    freezeNote = std::clamp(j.value("freezeNote", 61), -1, 127);
    strobeNote = std::clamp(j.value("strobeNote", 62), -1, 127);
    panicNote = std::clamp(j.value("panicNote", 63), -1, 127);
    autoPilotNote = std::clamp(j.value("autoPilotNote", 64), -1, 127);
    playNote = std::clamp(j.value("playNote", 65), -1, 127);
    forceRefresh();
}

} // namespace Fractal
