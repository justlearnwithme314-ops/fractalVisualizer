// LanBeatSync.h - Zero-dependency UDP LAN beat/BPM clock sync (Master / Follower)

#pragma once

#include <cstdint>
#include <string>

namespace Fractal {

enum class LanSyncMode {
    Off = 0,
    Master = 1,
    Follower = 2
};

class LanBeatSync {
public:
    LanBeatSync();
    ~LanBeatSync();

    LanBeatSync(const LanBeatSync&) = delete;
    LanBeatSync& operator=(const LanBeatSync&) = delete;

    bool start(LanSyncMode mode, int port = 20808);
    void stop();

    LanSyncMode getMode() const { return m_mode; }
    int getPort() const { return m_port; }
    bool isActive() const { return m_mode != LanSyncMode::Off && m_socket != ~uintptr_t(0); }

    void update(float dt, float localBpm, double localBeats, bool localPlaying);

    bool hasRemoteClock() const { return m_hasRemote; }
    float remoteBpm() const { return m_remoteBpm; }
    double remoteBeats() const { return m_remoteBeats; }
    bool remotePlaying() const { return m_remotePlaying; }
    const std::string& peerAddress() const { return m_peerAddress; }
    int packetCount() const { return m_packetCount; }
    const std::string& getStatus() const { return m_status; }

private:
    uintptr_t m_socket = ~uintptr_t(0);
    LanSyncMode m_mode = LanSyncMode::Off;
    int m_port = 20808;

    bool m_wsaInitialized = false;
    bool m_hasRemote = false;
    float m_remoteBpm = 120.0f;
    double m_remoteBeats = 0.0;
    bool m_remotePlaying = false;
    std::string m_peerAddress;
    int m_packetCount = 0;
    std::string m_status = "Off";

    float m_txTimer = 0.0f;
    float m_rxTimeout = 0.0f;
};

} // namespace Fractal
