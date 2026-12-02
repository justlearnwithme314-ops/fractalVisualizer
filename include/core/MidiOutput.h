// MidiOutput.h - Live MIDI output (CC, Note On/Off, Clock) via WinMM

#pragma once

#include "core/MidiInput.h"
#include <string>
#include <vector>

namespace Fractal {

class MidiOutput {
public:
    MidiOutput();
    ~MidiOutput();

    MidiOutput(const MidiOutput&) = delete;
    MidiOutput& operator=(const MidiOutput&) = delete;

    static bool isAvailable();
    std::vector<MidiDeviceInfo> getDevices() const;

    bool open(int deviceIndex);
    void close();
    bool isOpen() const { return m_handle != nullptr; }
    int getCurrentDevice() const { return m_deviceIndex; }
    const std::string& getCurrentDeviceName() const { return m_deviceName; }

    bool sendCC(int channel, int cc, int value);
    bool sendNoteOn(int channel, int note, int velocity);
    bool sendNoteOff(int channel, int note);
    bool sendClockPulse();
    bool sendStart();
    bool sendStop();

private:
    bool sendShort(unsigned long msg);

    void* m_handle = nullptr;
    int m_deviceIndex = -1;
    std::string m_deviceName;
};

} // namespace Fractal
