// MidiInput.h - Live MIDI input, MIDI Learn (CC & Note), Clock Sync, & Event Queue

#pragma once

#include <array>
#include <atomic>
#include <chrono>
#include <deque>
#include <mutex>
#include <string>
#include <vector>

namespace Fractal {

struct MidiDeviceInfo {
    int index = -1;
    std::string name;
};

struct MidiEvent {
    enum class Type { CC, NoteOn, NoteOff, PitchBend };
    Type type = Type::CC;
    int channel = 1;    // 1..16
    int number = 0;     // CC# or Note#
    int value = 0;      // 0..127 (or 0..16383 for PitchBend)
};

struct MidiLearnResult {
    bool isNote = false;
    int channel = 1;
    int number = -1;
};

class MidiInput {
public:
    MidiInput();
    ~MidiInput();

    MidiInput(const MidiInput&) = delete;
    MidiInput& operator=(const MidiInput&) = delete;

    static bool isAvailable();
    std::vector<MidiDeviceInfo> getDevices() const;

    bool open(int deviceIndex);
    void close();
    bool isOpen() const { return m_handle != nullptr; }
    int getCurrentDevice() const { return m_deviceIndex; }
    const std::string& getCurrentDeviceName() const { return m_deviceName; }

    // 0 = All channels, 1..16 = specific channel
    void setChannelFilter(int ch) { m_channelFilter = (ch >= 1 && ch <= 16) ? ch : 0; }
    int getChannelFilter() const { return m_channelFilter; }

    float getCC(int cc) const;
    float getNoteVelocity(int note) const;
    float getLastNote() const { return m_lastNote.load(std::memory_order_relaxed); }
    float getLastVelocity() const { return m_lastVelocity.load(std::memory_order_relaxed); }
    float getPitchBend() const { return m_pitchBend.load(std::memory_order_relaxed); }
    float getAftertouch() const { return m_aftertouch.load(std::memory_order_relaxed); }
    float getNoteGate() const { return m_noteGate.load(std::memory_order_relaxed); }
    const std::array<std::atomic<float>, 128>& rawCC() const { return m_cc; }
    void snapshotCC(float outCC[128]) const;

    // Main-thread event queue (NoteOn, NoteOff, CC)
    void pollEvents(std::vector<MidiEvent>& out);

    // MIDI Clock sync (0xF8 = 24 PPQN, 0xFA/0xFB = Start/Continue, 0xFC = Stop)
    void setClockSync(bool enabled) { m_clockSync.store(enabled, std::memory_order_relaxed); }
    bool isClockSync() const { return m_clockSync.load(std::memory_order_relaxed); }
    float getClockBpm() const { return m_clockBpm.load(std::memory_order_relaxed); }
    int consumeClockStartStop(); // +1 = start, -1 = stop, 0 = none

    // MIDI Learn: CC-only or CC+Note
    void startLearn(const std::string& tag);
    void startLearnAny(const std::string& tag);
    void cancelLearn();
    bool isLearning(const std::string& tag) const;
    bool pollLearnedCC(const std::string& tag, int& outCC);
    bool pollLearnedAny(const std::string& tag, MidiLearnResult& out);

    // Live activity log (most recent last)
    std::vector<std::string> getRecentMessages() const;

    void onShortMessage(unsigned long msg);

private:
    void pushLog(const std::string& line);

    void* m_handle = nullptr;
    int m_deviceIndex = -1;
    std::string m_deviceName;
    int m_channelFilter = 0;

    std::array<std::atomic<float>, 128> m_cc{};
    std::array<std::atomic<float>, 128> m_notes{};
    std::atomic<int> m_heldNotes{0};
    std::atomic<float> m_lastNote{0.0f};
    std::atomic<float> m_lastVelocity{0.0f};
    std::atomic<float> m_pitchBend{0.5f};
    std::atomic<float> m_aftertouch{0.0f};
    std::atomic<float> m_noteGate{0.0f};

    std::atomic<bool> m_clockSync{false};
    std::atomic<float> m_clockBpm{0.0f};
    std::atomic<int> m_clockStartStop{0};
    std::chrono::steady_clock::time_point m_clockPulseTimes[24]{};
    int m_clockPulseCount = 0;

    mutable std::mutex m_learnMutex;
    std::string m_learnTag;
    bool m_learnAcceptNote = false;
    int m_learnedCC = -1;
    MidiLearnResult m_learnedAny{};

    mutable std::mutex m_eventMutex;
    std::vector<MidiEvent> m_eventQueue;
    std::deque<std::string> m_log;
};

} // namespace Fractal
