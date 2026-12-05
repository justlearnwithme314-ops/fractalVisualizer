// DmxPatcher.h - Audio-reactive DMX512 fixture patcher and Art-Net UDP transmitter

#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <nlohmann/json_fwd.hpp>

namespace Fractal {

struct AudioFrame;

enum class DmxFixtureType {
    Dimmer1 = 0,
    RGB3 = 1,
    RGBW4 = 2,
    Par6 = 3,
    MovingHead8 = 4,
    StrobeBar2 = 5
};

struct DmxFixture {
    std::string name = "PAR 1";
    DmxFixtureType type = DmxFixtureType::RGB3;
    int startChannel = 1;       // 1-based 1..512
    bool enabled = true;
    float color[3] = {1.0f, 1.0f, 1.0f};
    float dimmer = 1.0f;
    float strobe = 0.0f;
    float pan = 0.5f;
    float tilt = 0.5f;
    int dimmerSource = 1;       // 0=Manual, 1=Volume, 2=SubBass, 3=Bass, 4=Mid, 5=Treble, 6=Beat, 7=Onset, 8..11=Func1..4
    int hueSource = 0;
    int panSource = 0;
    int tiltSource = 0;
    int strobeSource = 0;
    float sensitivity = 1.2f;
};

class DmxPatcher {
public:
    DmxPatcher();
    ~DmxPatcher();

    DmxPatcher(const DmxPatcher&) = delete;
    DmxPatcher& operator=(const DmxPatcher&) = delete;

    bool enabled = false;
    std::string host = "255.255.255.255";
    int universe = 0;
    int fps = 30;

    std::vector<DmxFixture>& fixtures() { return m_fixtures; }
    const std::vector<DmxFixture>& fixtures() const { return m_fixtures; }

    const uint8_t* getDmxUniverse() const { return m_dmx; }
    const std::string& getStatus() const { return m_status; }

    static int channelCount(DmxFixtureType t);
    static const char* typeName(DmxFixtureType t);
    static const char* modSourceName(int s);

    void update(float dt, const AudioFrame& audio, float masterDimmer, bool blackoutOrPanic, bool masterStrobe);
    void sendBlackoutPacket();

    nlohmann::json toJSON() const;
    void fromJSON(const nlohmann::json& j);

private:
    bool ensureSocket();
    void closeSocket();
    bool sendUniversePacket(const uint8_t dmx[512]);
    float sampleModSource(int source, const AudioFrame& audio) const;

    std::vector<DmxFixture> m_fixtures;
    uint8_t m_dmx[512] = {};
    std::string m_status = "Disabled";

    std::string m_cachedHost;
    uintptr_t m_socket = ~uintptr_t(0);
    void* m_addr = nullptr;     // sockaddr_in*
    bool m_wsaInit = false;

    float m_accum = 0.0f;
    float m_beatEnv = 0.0f;
    uint8_t m_seq = 0;
    uint64_t m_txCount = 0;
    bool m_wasEnabled = false;
};

} // namespace Fractal
