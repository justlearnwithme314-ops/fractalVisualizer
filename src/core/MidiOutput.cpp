// MidiOutput.cpp - WinMM live MIDI output

#include "core/MidiOutput.h"

#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>
#endif

#include <algorithm>
#include <iostream>

namespace Fractal {

#ifdef _WIN32
static std::string narrowWinOut(const wchar_t* w) {
    if (!w || !w[0]) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), n, nullptr, nullptr);
    if (!s.empty() && s.back() == '\0') s.pop_back();
    return s;
}
#endif

MidiOutput::MidiOutput() = default;
MidiOutput::~MidiOutput() { close(); }

bool MidiOutput::isAvailable() {
#ifdef _WIN32
    return true;
#else
    return false;
#endif
}

std::vector<MidiDeviceInfo> MidiOutput::getDevices() const {
    std::vector<MidiDeviceInfo> out;
#ifdef _WIN32
    UINT n = midiOutGetNumDevs();
    for (UINT i = 0; i < n; i++) {
        MIDIOUTCAPSW caps{};
        if (midiOutGetDevCapsW(i, &caps, sizeof(caps)) == MMSYSERR_NOERROR) {
            out.push_back({static_cast<int>(i), narrowWinOut(caps.szPname)});
        }
    }
#endif
    return out;
}

bool MidiOutput::open(int deviceIndex) {
    close();
#ifdef _WIN32
    auto devs = getDevices();
    if (deviceIndex < 0 || deviceIndex >= static_cast<int>(devs.size())) return false;
    HMIDIOUT handle = nullptr;
    MMRESULT r = midiOutOpen(&handle, static_cast<UINT>(deviceIndex), 0, 0, CALLBACK_NULL);
    if (r != MMSYSERR_NOERROR || !handle) {
        std::cerr << "[MIDI Out] Failed to open device " << deviceIndex << std::endl;
        return false;
    }
    m_handle = handle;
    m_deviceIndex = deviceIndex;
    m_deviceName = devs[deviceIndex].name;
    std::cout << "[MIDI Out] Opened: " << m_deviceName << std::endl;
    return true;
#else
    (void)deviceIndex;
    return false;
#endif
}

void MidiOutput::close() {
#ifdef _WIN32
    if (m_handle) {
        HMIDIOUT h = static_cast<HMIDIOUT>(m_handle);
        midiOutReset(h);
        midiOutClose(h);
        m_handle = nullptr;
    }
#endif
    m_deviceIndex = -1;
    m_deviceName.clear();
}

bool MidiOutput::sendShort(unsigned long msg) {
#ifdef _WIN32
    if (!m_handle) return false;
    return midiOutShortMsg(static_cast<HMIDIOUT>(m_handle), msg) == MMSYSERR_NOERROR;
#else
    (void)msg;
    return false;
#endif
}

bool MidiOutput::sendCC(int channel, int cc, int value) {
    int ch = std::clamp(channel, 1, 16) - 1;
    unsigned long msg = static_cast<unsigned long>(0xB0 | ch) |
                        (static_cast<unsigned long>(std::clamp(cc, 0, 127)) << 8) |
                        (static_cast<unsigned long>(std::clamp(value, 0, 127)) << 16);
    return sendShort(msg);
}

bool MidiOutput::sendNoteOn(int channel, int note, int velocity) {
    int ch = std::clamp(channel, 1, 16) - 1;
    unsigned long msg = static_cast<unsigned long>(0x90 | ch) |
                        (static_cast<unsigned long>(std::clamp(note, 0, 127)) << 8) |
                        (static_cast<unsigned long>(std::clamp(velocity, 0, 127)) << 16);
    return sendShort(msg);
}

bool MidiOutput::sendNoteOff(int channel, int note) {
    int ch = std::clamp(channel, 1, 16) - 1;
    unsigned long msg = static_cast<unsigned long>(0x80 | ch) |
                        (static_cast<unsigned long>(std::clamp(note, 0, 127)) << 8);
    return sendShort(msg);
}

bool MidiOutput::sendClockPulse() { return sendShort(0xF8); }
bool MidiOutput::sendStart() { return sendShort(0xFA); }
bool MidiOutput::sendStop() { return sendShort(0xFC); }

} // namespace Fractal
