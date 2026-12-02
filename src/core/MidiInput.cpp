// MidiInput.cpp - WinMM live MIDI input, MIDI Learn, Clock Sync & Event Queue

#include "core/MidiInput.h"

#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>
#endif

#include <algorithm>
#include <cstdio>
#include <iostream>

namespace Fractal {

#ifdef _WIN32
static std::string narrowWin(const wchar_t* w) {
    if (!w || !w[0]) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), n, nullptr, nullptr);
    if (!s.empty() && s.back() == '\0') s.pop_back();
    return s;
}

static void CALLBACK midiInProc(HMIDIIN, UINT wMsg, DWORD_PTR dwInstance, DWORD_PTR dwParam1, DWORD_PTR) {
    if (wMsg == MIM_DATA && dwInstance) {
        reinterpret_cast<MidiInput*>(dwInstance)->onShortMessage(static_cast<unsigned long>(dwParam1));
    }
}
#endif

MidiInput::MidiInput() {
    for (auto& a : m_cc) a.store(0.0f, std::memory_order_relaxed);
    for (auto& a : m_notes) a.store(0.0f, std::memory_order_relaxed);
}

MidiInput::~MidiInput() {
    close();
}

bool MidiInput::isAvailable() {
#ifdef _WIN32
    return true;
#else
    return false;
#endif
}

std::vector<MidiDeviceInfo> MidiInput::getDevices() const {
    std::vector<MidiDeviceInfo> out;
#ifdef _WIN32
    UINT n = midiInGetNumDevs();
    for (UINT i = 0; i < n; i++) {
        MIDIINCAPSW caps{};
        if (midiInGetDevCapsW(i, &caps, sizeof(caps)) == MMSYSERR_NOERROR) {
            out.push_back({static_cast<int>(i), narrowWin(caps.szPname)});
        }
    }
#endif
    return out;
}

bool MidiInput::open(int deviceIndex) {
    close();
#ifdef _WIN32
    auto devs = getDevices();
    if (deviceIndex < 0 || deviceIndex >= static_cast<int>(devs.size())) return false;
    HMIDIIN handle = nullptr;
    MMRESULT r = midiInOpen(&handle, static_cast<UINT>(deviceIndex),
                            reinterpret_cast<DWORD_PTR>(midiInProc),
                            reinterpret_cast<DWORD_PTR>(this), CALLBACK_FUNCTION);
    if (r != MMSYSERR_NOERROR || !handle) {
        std::cerr << "[MIDI] Failed to open MIDI device " << deviceIndex << std::endl;
        return false;
    }
    midiInStart(handle);
    m_handle = handle;
    m_deviceIndex = deviceIndex;
    m_deviceName = devs[deviceIndex].name;
    m_clockPulseCount = 0;
    std::cout << "[MIDI] Opened: " << m_deviceName << std::endl;
    return true;
#else
    (void)deviceIndex;
    return false;
#endif
}

void MidiInput::close() {
#ifdef _WIN32
    if (m_handle) {
        HMIDIIN h = static_cast<HMIDIIN>(m_handle);
        midiInStop(h);
        midiInReset(h);
        midiInClose(h);
        m_handle = nullptr;
    }
#endif
    m_deviceIndex = -1;
    m_deviceName.clear();
    m_heldNotes.store(0, std::memory_order_relaxed);
    m_noteGate.store(0.0f, std::memory_order_relaxed);
}

void MidiInput::pushLog(const std::string& line) {
    if (m_log.size() >= 16) m_log.pop_front();
    m_log.push_back(line);
}

void MidiInput::onShortMessage(unsigned long msg) {
    const int status = msg & 0xFF;

    // System real-time messages (0xF8 Clock, 0xFA Start, 0xFB Continue, 0xFC Stop)
    if (status >= 0xF8) {
        if (status == 0xF8) {
            auto now = std::chrono::steady_clock::now();
            if (m_clockPulseCount < 24) {
                m_clockPulseTimes[m_clockPulseCount++] = now;
            } else {
                for (int i = 1; i < 24; i++) m_clockPulseTimes[i - 1] = m_clockPulseTimes[i];
                m_clockPulseTimes[23] = now;
            }
            if (m_clockPulseCount >= 12) {
                int spanCount = m_clockPulseCount - 1;
                double dt = std::chrono::duration<double>(m_clockPulseTimes[spanCount] - m_clockPulseTimes[0]).count();
                if (dt > 0.01) {
                    // 24 PPQN -> 1 beat = 24 pulses
                    double bpm = (double(spanCount) / 24.0) * (60.0 / dt);
                    if (bpm >= 20.0 && bpm <= 300.0) {
                        m_clockBpm.store(static_cast<float>(bpm), std::memory_order_relaxed);
                    }
                }
            }
        } else if (status == 0xFA || status == 0xFB) {
            m_clockStartStop.store(1, std::memory_order_relaxed);
        } else if (status == 0xFC) {
            m_clockStartStop.store(-1, std::memory_order_relaxed);
        }
        return;
    }

    const int type = status & 0xF0;
    const int ch = (status & 0x0F) + 1;
    if (m_channelFilter > 0 && ch != m_channelFilter) return;

    const int d1 = (msg >> 8) & 0x7F;
    const int d2 = (msg >> 16) & 0x7F;
    char logBuf[64] = {};

    if (type == 0xB0) {
        m_cc[d1].store(static_cast<float>(d2) / 127.0f, std::memory_order_relaxed);
        std::snprintf(logBuf, sizeof(logBuf), "Ch%d CC %d = %d", ch, d1, d2);
        {
            std::lock_guard<std::mutex> lock(m_learnMutex);
            if (!m_learnTag.empty()) {
                m_learnedCC = d1;
                m_learnedAny = {false, ch, d1};
            }
        }
        std::lock_guard<std::mutex> lock(m_eventMutex);
        m_eventQueue.push_back({MidiEvent::Type::CC, ch, d1, d2});
        pushLog(logBuf);
    } else if (type == 0x90 && d2 > 0) {
        float prev = m_notes[d1].exchange(static_cast<float>(d2) / 127.0f, std::memory_order_relaxed);
        if (prev <= 0.0f) m_heldNotes.fetch_add(1, std::memory_order_relaxed);
        m_noteGate.store(1.0f, std::memory_order_relaxed);
        m_lastNote.store(static_cast<float>(d1) / 127.0f, std::memory_order_relaxed);
        m_lastVelocity.store(static_cast<float>(d2) / 127.0f, std::memory_order_relaxed);
        std::snprintf(logBuf, sizeof(logBuf), "Ch%d Note %d On (%d)", ch, d1, d2);
        {
            std::lock_guard<std::mutex> lock(m_learnMutex);
            if (!m_learnTag.empty() && m_learnAcceptNote) {
                m_learnedAny = {true, ch, d1};
            }
        }
        std::lock_guard<std::mutex> lock(m_eventMutex);
        m_eventQueue.push_back({MidiEvent::Type::NoteOn, ch, d1, d2});
        pushLog(logBuf);
    } else if (type == 0x80 || (type == 0x90 && d2 == 0)) {
        float prev = m_notes[d1].exchange(0.0f, std::memory_order_relaxed);
        if (prev > 0.0f) {
            int rem = m_heldNotes.fetch_sub(1, std::memory_order_relaxed) - 1;
            if (rem <= 0) {
                m_heldNotes.store(0, std::memory_order_relaxed);
                m_noteGate.store(0.0f, std::memory_order_relaxed);
                m_lastVelocity.store(0.0f, std::memory_order_relaxed);
            }
        }
        std::snprintf(logBuf, sizeof(logBuf), "Ch%d Note %d Off", ch, d1);
        std::lock_guard<std::mutex> lock(m_eventMutex);
        m_eventQueue.push_back({MidiEvent::Type::NoteOff, ch, d1, 0});
        pushLog(logBuf);
    } else if (type == 0xE0) {
        int val14 = d1 | (d2 << 7);
        m_pitchBend.store(static_cast<float>(val14) / 16383.0f, std::memory_order_relaxed);
        std::snprintf(logBuf, sizeof(logBuf), "Ch%d PitchBend %d", ch, val14);
        std::lock_guard<std::mutex> lock(m_eventMutex);
        m_eventQueue.push_back({MidiEvent::Type::PitchBend, ch, 0, val14});
        pushLog(logBuf);
    } else if (type == 0xD0) {
        m_aftertouch.store(static_cast<float>(d1) / 127.0f, std::memory_order_relaxed);
    }
}

float MidiInput::getCC(int cc) const {
    if (cc < 0 || cc >= 128) return 0.0f;
    return m_cc[cc].load(std::memory_order_relaxed);
}

float MidiInput::getNoteVelocity(int note) const {
    if (note < 0 || note >= 128) return 0.0f;
    return m_notes[note].load(std::memory_order_relaxed);
}

void MidiInput::snapshotCC(float outCC[128]) const {
    for (int i = 0; i < 128; i++) outCC[i] = m_cc[i].load(std::memory_order_relaxed);
}

void MidiInput::pollEvents(std::vector<MidiEvent>& out) {
    out.clear();
    std::lock_guard<std::mutex> lock(m_eventMutex);
    out.swap(m_eventQueue);
}

int MidiInput::consumeClockStartStop() {
    return m_clockStartStop.exchange(0, std::memory_order_relaxed);
}

void MidiInput::startLearn(const std::string& tag) {
    std::lock_guard<std::mutex> lock(m_learnMutex);
    m_learnTag = tag;
    m_learnAcceptNote = false;
    m_learnedCC = -1;
    m_learnedAny = {};
}

void MidiInput::startLearnAny(const std::string& tag) {
    std::lock_guard<std::mutex> lock(m_learnMutex);
    m_learnTag = tag;
    m_learnAcceptNote = true;
    m_learnedCC = -1;
    m_learnedAny = {};
}

void MidiInput::cancelLearn() {
    std::lock_guard<std::mutex> lock(m_learnMutex);
    m_learnTag.clear();
    m_learnAcceptNote = false;
    m_learnedCC = -1;
    m_learnedAny = {};
}

bool MidiInput::isLearning(const std::string& tag) const {
    std::lock_guard<std::mutex> lock(m_learnMutex);
    return !m_learnTag.empty() && m_learnTag == tag;
}

bool MidiInput::pollLearnedCC(const std::string& tag, int& outCC) {
    std::lock_guard<std::mutex> lock(m_learnMutex);
    if (m_learnTag == tag && m_learnedCC >= 0) {
        outCC = m_learnedCC;
        m_learnTag.clear();
        m_learnedCC = -1;
        m_learnedAny = {};
        return true;
    }
    return false;
}

bool MidiInput::pollLearnedAny(const std::string& tag, MidiLearnResult& out) {
    std::lock_guard<std::mutex> lock(m_learnMutex);
    if (m_learnTag == tag && m_learnedAny.number >= 0) {
        out = m_learnedAny;
        m_learnTag.clear();
        m_learnAcceptNote = false;
        m_learnedCC = -1;
        m_learnedAny = {};
        return true;
    }
    return false;
}

std::vector<std::string> MidiInput::getRecentMessages() const {
    std::lock_guard<std::mutex> lock(m_eventMutex);
    return std::vector<std::string>(m_log.begin(), m_log.end());
}

} // namespace Fractal
