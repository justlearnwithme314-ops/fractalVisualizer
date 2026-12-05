// DmxPatcher.cpp - Audio-reactive DMX512 fixture patcher and Art-Net UDP transmitter

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#endif

#include "core/DmxPatcher.h"
#include "modules/Module.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#ifndef _WIN32
#include <arpa/inet.h>
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

using json = nlohmann::json;

namespace Fractal {

namespace {

uint8_t toDmxByte(float v) {
    return static_cast<uint8_t>(std::clamp(std::lround(std::clamp(v, 0.0f, 1.0f) * 255.0f), 0L, 255L));
}

void rgbToHsv(float r, float g, float b, float& h, float& s, float& v) {
    const float mx = std::max({r, g, b});
    const float mn = std::min({r, g, b});
    const float d = mx - mn;
    v = mx;
    s = (mx > 1e-6f) ? (d / mx) : 0.0f;
    if (d <= 1e-6f) {
        h = 0.0f;
    } else if (mx == r) {
        h = std::fmod((g - b) / d + 6.0f, 6.0f) / 6.0f;
    } else if (mx == g) {
        h = ((b - r) / d + 2.0f) / 6.0f;
    } else {
        h = ((r - g) / d + 4.0f) / 6.0f;
    }
}

void hsvToRgb(float h, float s, float v, float& r, float& g, float& b) {
    h = h - std::floor(h);
    const float c = v * s;
    const float x = c * (1.0f - std::fabs(std::fmod(h * 6.0f, 2.0f) - 1.0f));
    const float m = v - c;
    const int sector = int(h * 6.0f) % 6;
    float rp = 0.0f, gp = 0.0f, bp = 0.0f;
    switch (sector) {
        case 0: rp = c; gp = x; bp = 0.0f; break;
        case 1: rp = x; gp = c; bp = 0.0f; break;
        case 2: rp = 0.0f; gp = c; bp = x; break;
        case 3: rp = 0.0f; gp = x; bp = c; break;
        case 4: rp = x; gp = 0.0f; bp = c; break;
        default: rp = c; gp = 0.0f; bp = x; break;
    }
    r = rp + m;
    g = gp + m;
    b = bp + m;
}

std::vector<uint8_t> buildArtNetPacket(int universe, uint8_t seq, const uint8_t dmx[512]) {
    std::vector<uint8_t> pkt(18 + 512, 0);
    std::memcpy(pkt.data(), "Art-Net\0", 8);
    pkt[8] = 0x00; pkt[9] = 0x50;   // OpOutput (0x5000 little-endian)
    pkt[10] = 0x00; pkt[11] = 14;   // ProtVer 14 (big-endian)
    pkt[12] = seq;
    pkt[13] = 0;                    // Physical
    pkt[14] = static_cast<uint8_t>(universe & 0xFF);
    pkt[15] = static_cast<uint8_t>((universe >> 8) & 0x7F);
    pkt[16] = 0x02; pkt[17] = 0x00; // Length = 512 (big-endian)
    std::memcpy(pkt.data() + 18, dmx, 512);
    return pkt;
}

} // namespace

DmxPatcher::DmxPatcher() {
#ifdef _WIN32
    WSADATA wsa;
    m_wsaInit = (WSAStartup(MAKEWORD(2, 2), &wsa) == 0);
#endif
}

DmxPatcher::~DmxPatcher() {
    closeSocket();
    delete static_cast<sockaddr_in*>(m_addr);
    m_addr = nullptr;
#ifdef _WIN32
    if (m_wsaInit) {
        WSACleanup();
        m_wsaInit = false;
    }
#endif
}

int DmxPatcher::channelCount(DmxFixtureType t) {
    switch (t) {
        case DmxFixtureType::Dimmer1:     return 1;
        case DmxFixtureType::RGB3:        return 3;
        case DmxFixtureType::RGBW4:       return 4;
        case DmxFixtureType::Par6:        return 6;
        case DmxFixtureType::MovingHead8: return 8;
        case DmxFixtureType::StrobeBar2:  return 2;
    }
    return 3;
}

const char* DmxPatcher::typeName(DmxFixtureType t) {
    switch (t) {
        case DmxFixtureType::Dimmer1:     return "Dimmer (1ch)";
        case DmxFixtureType::RGB3:        return "RGB (3ch)";
        case DmxFixtureType::RGBW4:       return "RGBW (4ch)";
        case DmxFixtureType::Par6:        return "PAR (6ch)";
        case DmxFixtureType::MovingHead8: return "Moving Head (8ch)";
        case DmxFixtureType::StrobeBar2:  return "Strobe Bar (2ch)";
    }
    return "RGB (3ch)";
}

const char* DmxPatcher::modSourceName(int s) {
    switch (s) {
        case 0:  return "Manual";
        case 1:  return "Volume";
        case 2:  return "SubBass";
        case 3:  return "Bass";
        case 4:  return "Mid";
        case 5:  return "Treble";
        case 6:  return "Beat";
        case 7:  return "Onset";
        case 8:  return "Func1";
        case 9:  return "Func2";
        case 10: return "Func3";
        case 11: return "Func4";
    }
    return "Manual";
}

void DmxPatcher::closeSocket() {
    if (m_socket != ~uintptr_t(0)) {
#ifdef _WIN32
        closesocket(SOCKET(m_socket));
#else
        close(int(m_socket));
#endif
        m_socket = ~uintptr_t(0);
    }
}

bool DmxPatcher::ensureSocket() {
    if (host.empty()) {
        m_status = "Invalid Art-Net host";
        return false;
    }
    if (m_socket != ~uintptr_t(0) && host == m_cachedHost) {
        return true;
    }

    closeSocket();
    m_cachedHost = host;

    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    addrinfo* res = nullptr;
    if (getaddrinfo(host.c_str(), nullptr, &hints, &res) != 0 || !res) {
        m_status = "Unknown host: " + host;
        return false;
    }

    if (!m_addr) m_addr = new sockaddr_in{};
    auto* sa = static_cast<sockaddr_in*>(m_addr);
    std::memcpy(sa, res->ai_addr, sizeof(sockaddr_in));
    sa->sin_port = htons(6454);
    freeaddrinfo(res);

    auto s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
#ifdef _WIN32
    if (s == INVALID_SOCKET) {
        m_status = "UDP socket() failed";
        return false;
    }
#else
    if (s < 0) {
        m_status = "UDP socket() failed";
        return false;
    }
#endif

    int bcast = 1;
    setsockopt(s, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char*>(&bcast), sizeof(bcast));
    m_socket = uintptr_t(s);
    m_status = "Art-Net ready -> " + host + ":6454";
    return true;
}

bool DmxPatcher::sendUniversePacket(const uint8_t dmx[512]) {
    if (!ensureSocket() || !m_addr) return false;

    m_seq = (m_seq == 255) ? 1 : uint8_t(m_seq + 1);
    const auto pkt = buildArtNetPacket(std::clamp(universe, 0, 32767), m_seq, dmx);

    const int sent = sendto(
#ifdef _WIN32
        SOCKET(m_socket),
#else
        int(m_socket),
#endif
        reinterpret_cast<const char*>(pkt.data()), int(pkt.size()), 0,
        static_cast<const sockaddr*>(m_addr), sizeof(sockaddr_in));

    if (sent < 0) {
        m_status = "Art-Net sendto() failed";
        return false;
    }

    ++m_txCount;
    m_status = "Art-Net -> " + host + ":6454 (Uni " + std::to_string(universe) +
               ", " + std::to_string(m_txCount) + " pkts)";
    return true;
}

float DmxPatcher::sampleModSource(int source, const AudioFrame& audio) const {
    switch (source) {
        case 1:  return audio.volume;
        case 2:  return audio.bands[0];
        case 3:  return audio.bass;
        case 4:  return audio.mid;
        case 5:  return audio.high;
        case 6:  return std::max(audio.beat ? 1.0f : 0.0f, m_beatEnv);
        case 7:  return audio.onset;
        case 8:  return audio.funcGen[0];
        case 9:  return audio.funcGen[1];
        case 10: return audio.funcGen[2];
        case 11: return audio.funcGen[3];
        default: return 0.0f;
    }
}

void DmxPatcher::update(float dt, const AudioFrame& audio, float masterDimmer,
                        bool blackoutOrPanic, bool masterStrobe) {
    if (audio.beat) {
        m_beatEnv = 1.0f;
    } else if (dt > 0.0f) {
        m_beatEnv = std::max(0.0f, m_beatEnv - dt * 5.0f);
    }

    if (!enabled) {
        if (m_wasEnabled) {
            m_wasEnabled = false;
            sendBlackoutPacket();
        }
        m_status = "Disabled";
        return;
    }
    m_wasEnabled = true;

    std::memset(m_dmx, 0, sizeof(m_dmx));
    const float mDim = std::clamp(masterDimmer, 0.0f, 1.0f);

    auto writeCh = [&](int chIdx, uint8_t val) {
        if (chIdx >= 0 && chIdx < 512) {
            m_dmx[chIdx] = val;
        }
    };

    for (const auto& f : m_fixtures) {
        if (!f.enabled) continue;
        const int base = std::clamp(f.startChannel, 1, 512) - 1;
        const float sens = std::clamp(f.sensitivity, 0.05f, 10.0f);

        auto modVal = [&](int src) {
            return std::clamp(sampleModSource(src, audio) * sens, 0.0f, 1.0f);
        };

        float effDim = std::clamp(f.dimmer, 0.0f, 1.0f);
        if (f.dimmerSource != 0) {
            effDim = std::clamp(effDim * modVal(f.dimmerSource), 0.0f, 1.0f);
        }
        effDim = std::clamp(effDim * mDim, 0.0f, 1.0f);

        float r = std::clamp(f.color[0], 0.0f, 1.0f);
        float g = std::clamp(f.color[1], 0.0f, 1.0f);
        float b = std::clamp(f.color[2], 0.0f, 1.0f);
        if (f.hueSource != 0) {
            float bh = 0.0f, bs = 0.0f, bv = 0.0f;
            rgbToHsv(r, g, b, bh, bs, bv);
            const float hue = bh + modVal(f.hueSource);
            hsvToRgb(hue, 1.0f, bv, r, g, b);
        }

        float effPan = std::clamp(f.pan, 0.0f, 1.0f);
        if (f.panSource != 0) {
            effPan = std::clamp(effPan + (modVal(f.panSource) - 0.5f), 0.0f, 1.0f);
        }

        float effTilt = std::clamp(f.tilt, 0.0f, 1.0f);
        if (f.tiltSource != 0) {
            effTilt = std::clamp(effTilt + (modVal(f.tiltSource) - 0.5f), 0.0f, 1.0f);
        }

        float effStrobe = std::clamp(f.strobe, 0.0f, 1.0f);
        if (f.strobeSource != 0) {
            effStrobe = modVal(f.strobeSource);
        }

        if (blackoutOrPanic) {
            effDim = 0.0f;
            effStrobe = 0.0f;
            r = g = b = 0.0f;
        } else if (masterStrobe) {
            effStrobe = 1.0f;
            effDim = std::max(effDim, mDim);
            r = g = b = 1.0f;
        }

        const float w = (masterStrobe && !blackoutOrPanic)
                            ? 1.0f
                            : (std::min({r, g, b}) * 0.5f);

        switch (f.type) {
            case DmxFixtureType::Dimmer1:
                writeCh(base + 0, toDmxByte(effDim));
                break;

            case DmxFixtureType::RGB3:
                writeCh(base + 0, toDmxByte(r * effDim));
                writeCh(base + 1, toDmxByte(g * effDim));
                writeCh(base + 2, toDmxByte(b * effDim));
                break;

            case DmxFixtureType::RGBW4:
                writeCh(base + 0, toDmxByte(r * effDim));
                writeCh(base + 1, toDmxByte(g * effDim));
                writeCh(base + 2, toDmxByte(b * effDim));
                writeCh(base + 3, toDmxByte(w * effDim));
                break;

            case DmxFixtureType::Par6:
                writeCh(base + 0, toDmxByte(effDim));
                writeCh(base + 1, toDmxByte(r));
                writeCh(base + 2, toDmxByte(g));
                writeCh(base + 3, toDmxByte(b));
                writeCh(base + 4, toDmxByte(w));
                writeCh(base + 5, toDmxByte(effStrobe));
                break;

            case DmxFixtureType::MovingHead8:
                writeCh(base + 0, toDmxByte(effPan));
                writeCh(base + 1, toDmxByte(effTilt));
                writeCh(base + 2, 0);
                writeCh(base + 3, 0);
                writeCh(base + 4, toDmxByte(effDim));
                writeCh(base + 5, toDmxByte(r));
                writeCh(base + 6, toDmxByte(g));
                writeCh(base + 7, toDmxByte(b));
                break;

            case DmxFixtureType::StrobeBar2:
                writeCh(base + 0, toDmxByte(effStrobe));
                writeCh(base + 1, toDmxByte(effDim));
                break;
        }
    }

    const float clampedFps = float(std::clamp(fps, 1, 60));
    const float interval = 1.0f / clampedFps;
    m_accum += std::max(0.0f, dt);
    if (m_accum >= interval) {
        m_accum -= interval;
        if (m_accum > interval) m_accum = 0.0f;
        sendUniversePacket(m_dmx);
    }
}

void DmxPatcher::sendBlackoutPacket() {
    std::memset(m_dmx, 0, sizeof(m_dmx));
    if (sendUniversePacket(m_dmx)) {
        m_status = "Blackout sent";
    }
}

json DmxPatcher::toJSON() const {
    json arr = json::array();
    for (const auto& f : m_fixtures) {
        arr.push_back({
            {"name", f.name},
            {"type", int(f.type)},
            {"startChannel", f.startChannel},
            {"enabled", f.enabled},
            {"color", {f.color[0], f.color[1], f.color[2]}},
            {"dimmer", f.dimmer},
            {"strobe", f.strobe},
            {"pan", f.pan},
            {"tilt", f.tilt},
            {"dimmerSource", f.dimmerSource},
            {"hueSource", f.hueSource},
            {"panSource", f.panSource},
            {"tiltSource", f.tiltSource},
            {"strobeSource", f.strobeSource},
            {"sensitivity", f.sensitivity}
        });
    }
    return json{
        {"enabled", enabled},
        {"host", host},
        {"universe", universe},
        {"fps", fps},
        {"fixtures", arr}
    };
}

void DmxPatcher::fromJSON(const json& j) {
    m_fixtures.clear();
    if (!j.is_object()) return;

    enabled = j.value("enabled", false);
    host = j.value("host", std::string("255.255.255.255"));
    universe = std::clamp(j.value("universe", 0), 0, 32767);
    fps = std::clamp(j.value("fps", 30), 1, 60);

    if (j.contains("fixtures") && j["fixtures"].is_array()) {
        for (const auto& fj : j["fixtures"]) {
            if (!fj.is_object()) continue;
            DmxFixture f;
            f.name = fj.value("name", std::string("PAR 1"));
            f.type = static_cast<DmxFixtureType>(std::clamp(fj.value("type", int(DmxFixtureType::RGB3)), 0, 5));
            f.startChannel = std::clamp(fj.value("startChannel", 1), 1, 512);
            f.enabled = fj.value("enabled", true);
            if (fj.contains("color") && fj["color"].is_array() && fj["color"].size() >= 3) {
                for (int i = 0; i < 3; ++i) {
                    f.color[i] = std::clamp(fj["color"][i].get<float>(), 0.0f, 1.0f);
                }
            }
            f.dimmer = std::clamp(fj.value("dimmer", 1.0f), 0.0f, 1.0f);
            f.strobe = std::clamp(fj.value("strobe", 0.0f), 0.0f, 1.0f);
            f.pan = std::clamp(fj.value("pan", 0.5f), 0.0f, 1.0f);
            f.tilt = std::clamp(fj.value("tilt", 0.5f), 0.0f, 1.0f);
            f.dimmerSource = std::clamp(fj.value("dimmerSource", 1), 0, 11);
            f.hueSource = std::clamp(fj.value("hueSource", 0), 0, 11);
            f.panSource = std::clamp(fj.value("panSource", 0), 0, 11);
            f.tiltSource = std::clamp(fj.value("tiltSource", 0), 0, 11);
            f.strobeSource = std::clamp(fj.value("strobeSource", 0), 0, 11);
            f.sensitivity = std::clamp(fj.value("sensitivity", 1.2f), 0.05f, 10.0f);
            m_fixtures.push_back(std::move(f));
        }
    }
}

} // namespace Fractal
