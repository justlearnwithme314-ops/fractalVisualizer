// Transport.cpp - Global BPM transport clock implementation

#include "core/Transport.h"

#include <algorithm>
#include <cmath>

namespace Fractal {

Transport::Transport() = default;

void Transport::tick(float deltaSeconds) {
    if (deltaSeconds <= 0.0f) return;
    const double dt = static_cast<double>(deltaSeconds);
    m_freeSeconds += dt;
    if (m_playing) {
        m_seconds += dt;
        m_beats += dt * (static_cast<double>(m_bpm) / 60.0);
    }
}

void Transport::rewind() {
    m_seconds = 0.0;
    m_beats = 0.0;
}

void Transport::seekSeconds(double seconds) {
    m_seconds = std::max(0.0, seconds);
    m_beats = m_seconds * (static_cast<double>(m_bpm) / 60.0);
}

void Transport::setBpm(float bpm) {
    m_bpm = std::clamp(bpm, 20.0f, 300.0f);
}

void Transport::tapTempo() {
    const double now = m_freeSeconds;
    if (now - m_lastTapTime > 2.5) {
        m_tapCount = 0;
    }
    m_lastTapTime = now;
    if (m_tapCount < static_cast<int>(m_tapTimes.size())) {
        m_tapTimes[m_tapCount++] = now;
    } else {
        for (size_t i = 1; i < m_tapTimes.size(); i++) m_tapTimes[i - 1] = m_tapTimes[i];
        m_tapTimes.back() = now;
    }
    if (m_tapCount >= 2) {
        double span = m_tapTimes[m_tapCount - 1] - m_tapTimes[0];
        double avgInterval = span / static_cast<double>(m_tapCount - 1);
        if (avgInterval > 0.05) {
            setBpm(static_cast<float>(60.0 / avgInterval));
        }
    }
}

float Transport::getBeatPhase() const {
    double f = std::fmod(m_beats, 1.0);
    if (f < 0.0) f += 1.0;
    return static_cast<float>(f);
}

float Transport::getBarPhase() const {
    double f = std::fmod(m_beats * 0.25, 1.0);
    if (f < 0.0) f += 1.0;
    return static_cast<float>(f);
}

int Transport::getBeatInBar() const {
    int b = static_cast<int>(std::floor(m_beats)) % 4;
    if (b < 0) b += 4;
    return b + 1;
}

int Transport::getBarIndex() const {
    return std::max(1, static_cast<int>(std::floor(m_beats * 0.25)) + 1);
}

} // namespace Fractal
