// LanBeatSync.cpp - Zero-dependency UDP LAN beat/BPM clock sync implementation

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#endif

#include "core/LanBeatSync.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iostream>

#ifndef _WIN32
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace Fractal {

namespace {
constexpr int kPacketSize = 21;
constexpr char kPacketMagic[8] = {'F', 'R', 'A', 'C', 'S', 'Y', 'N', 'C'};
constexpr float kBroadcastIntervalSec = 0.05f; // 20 Hz
constexpr float kFollowerTimeoutSec = 2.5f;
} // namespace

LanBeatSync::LanBeatSync() {
#ifdef _WIN32
    WSADATA wsa{};
    m_wsaInitialized = (WSAStartup(MAKEWORD(2, 2), &wsa) == 0);
#endif
}

LanBeatSync::~LanBeatSync() {
    stop();
#ifdef _WIN32
    if (m_wsaInitialized) {
        WSACleanup();
        m_wsaInitialized = false;
    }
#endif
}

bool LanBeatSync::start(LanSyncMode mode, int port) {
    stop();

    if (mode == LanSyncMode::Off) {
        m_mode = LanSyncMode::Off;
        m_status = "Off";
        return true;
    }

#ifdef _WIN32
    if (!m_wsaInitialized) {
        m_status = "Winsock init failed";
        return false;
    }
#endif

    m_port = std::clamp(port, 1, 65535);

    auto s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
#ifdef _WIN32
    if (s == INVALID_SOCKET) {
        m_status = "socket() failed";
        return false;
    }
    u_long nonblock = 1;
    ioctlsocket(s, FIONBIO, &nonblock);
#else
    if (s < 0) {
        m_status = "socket() failed";
        return false;
    }
    fcntl(s, F_SETFL, O_NONBLOCK);
#endif

    int reuse = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));

    if (mode == LanSyncMode::Master) {
        int bcast = 1;
        setsockopt(s, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char*>(&bcast), sizeof(bcast));
        m_socket = static_cast<uintptr_t>(s);
        m_mode = LanSyncMode::Master;
        m_txTimer = kBroadcastIntervalSec; // Send immediately on first update
        m_packetCount = 0;
        m_status = "Broadcasting on UDP " + std::to_string(m_port);
        std::cout << "[LAN Sync] Master broadcasting on UDP port " << m_port << std::endl;
        return true;
    }

    // Follower: bind to listen on UDP port
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(static_cast<uint16_t>(m_port));

    if (bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        m_status = "Cannot bind UDP port " + std::to_string(m_port);
#ifdef _WIN32
        closesocket(s);
#else
        close(s);
#endif
        return false;
    }

    m_socket = static_cast<uintptr_t>(s);
    m_mode = LanSyncMode::Follower;
    m_hasRemote = false;
    m_rxTimeout = 0.0f;
    m_packetCount = 0;
    m_peerAddress.clear();
    m_status = "Listening on UDP " + std::to_string(m_port);
    std::cout << "[LAN Sync] Follower listening on UDP port " << m_port << std::endl;
    return true;
}

void LanBeatSync::stop() {
    if (m_socket != ~uintptr_t(0)) {
#ifdef _WIN32
        closesocket(static_cast<SOCKET>(m_socket));
#else
        close(static_cast<int>(m_socket));
#endif
        m_socket = ~uintptr_t(0);
    }
    m_mode = LanSyncMode::Off;
    m_hasRemote = false;
    m_txTimer = 0.0f;
    m_rxTimeout = 0.0f;
    m_peerAddress.clear();
    m_status = "Off";
}

void LanBeatSync::update(float dt, float localBpm, double localBeats, bool localPlaying) {
    if (!isActive()) {
        return;
    }

    const float clampedDt = std::max(0.0f, dt);

    if (m_mode == LanSyncMode::Master) {
        m_txTimer += clampedDt;
        if (m_txTimer < kBroadcastIntervalSec) {
            return;
        }
        m_txTimer = 0.0f;

        uint8_t pkt[kPacketSize]{};
        std::memcpy(pkt, kPacketMagic, 8);
        std::memcpy(pkt + 8, &localBpm, 4);
        std::memcpy(pkt + 12, &localBeats, 8);
        pkt[20] = static_cast<uint8_t>(localPlaying ? 1 : 0);

        sockaddr_in dst{};
        dst.sin_family = AF_INET;
        dst.sin_addr.s_addr = htonl(INADDR_BROADCAST);
        dst.sin_port = htons(static_cast<uint16_t>(m_port));

#ifdef _WIN32
        SOCKET sock = static_cast<SOCKET>(m_socket);
#else
        int sock = static_cast<int>(m_socket);
#endif

        int sent = static_cast<int>(sendto(
            sock,
            reinterpret_cast<const char*>(pkt),
            kPacketSize,
            0,
            reinterpret_cast<const sockaddr*>(&dst),
            sizeof(dst)));

        if (sent < 0) {
            // Fallback to loopback when no broadcast-capable interface is up
            dst.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            sent = static_cast<int>(sendto(
                sock,
                reinterpret_cast<const char*>(pkt),
                kPacketSize,
                0,
                reinterpret_cast<const sockaddr*>(&dst),
                sizeof(dst)));
        }

        if (sent == kPacketSize) {
            m_packetCount++;
        }
        return;
    }

    // Follower mode
    if (m_hasRemote) {
        m_rxTimeout += clampedDt;
        if (m_rxTimeout > kFollowerTimeoutSec) {
            m_hasRemote = false;
            m_status = "Listening on UDP " + std::to_string(m_port) + " (waiting)";
        }
    }

    char buf[256];
    for (int i = 0; i < 32; ++i) {
        sockaddr_in from{};
#ifdef _WIN32
        int fromLen = sizeof(from);
        int n = recvfrom(
            static_cast<SOCKET>(m_socket),
            buf,
            static_cast<int>(sizeof(buf)),
            0,
            reinterpret_cast<sockaddr*>(&from),
            &fromLen);
#else
        socklen_t fromLen = sizeof(from);
        int n = static_cast<int>(recvfrom(
            static_cast<int>(m_socket),
            buf,
            sizeof(buf),
            0,
            reinterpret_cast<sockaddr*>(&from),
            &fromLen));
#endif
        if (n <= 0) {
            break;
        }
        if (n != kPacketSize || std::memcmp(buf, kPacketMagic, 8) != 0) {
            continue;
        }

        float bpm = 120.0f;
        double beats = 0.0;
        std::memcpy(&bpm, buf + 8, 4);
        std::memcpy(&beats, buf + 12, 8);
        const uint8_t playing = static_cast<uint8_t>(buf[20]);

        if (!std::isfinite(bpm) || bpm <= 0.0f || bpm > 999.0f || !std::isfinite(beats)) {
            continue;
        }

        m_remoteBpm = bpm;
        m_remoteBeats = beats;
        m_remotePlaying = (playing != 0);
        m_hasRemote = true;
        m_rxTimeout = 0.0f;
        m_packetCount++;

        char ipStr[64]{};
        if (inet_ntop(AF_INET, &from.sin_addr, ipStr, sizeof(ipStr)) != nullptr) {
            m_peerAddress = ipStr;
        } else {
            m_peerAddress = "peer";
        }
        m_status = "Synced from " + m_peerAddress;
    }
}

} // namespace Fractal
