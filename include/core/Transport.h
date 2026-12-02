// Transport.h - Global BPM clock, play/pause, beat/bar phase, and tap tempo

#pragma once

#include <array>

namespace Fractal {

class Transport {
public:
    Transport();

    void tick(float deltaSeconds);

    void play() { m_playing = true; }
    void pause() { m_playing = false; }
    void togglePlay() { m_playing = !m_playing; }
    bool isPlaying() const { return m_playing; }

    void rewind();
    void seekSeconds(double seconds);

    void setBpm(float bpm);
    float getBpm() const { return m_bpm; }
    void tapTempo();

    double getSeconds() const { return m_seconds; }
    double getBeats() const { return m_beats; }
    double getFreeSeconds() const { return m_freeSeconds; }

    float getBeatPhase() const;   // 0..1 within current beat
    float getBarPhase() const;    // 0..1 within 4-beat bar
    int getBeatInBar() const;     // 1..4
    int getBarIndex() const;      // 1..N

private:
    bool m_playing = true;
    float m_bpm = 120.0f;
    double m_seconds = 0.0;
    double m_beats = 0.0;
    double m_freeSeconds = 0.0;

    std::array<double, 8> m_tapTimes{};
    int m_tapCount = 0;
    double m_lastTapTime = -100.0;
};

} // namespace Fractal
