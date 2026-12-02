// OscReceiver.cpp - Non-blocking UDP OSC 1.0 receiver

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#endif

#include "core/OscReceiver.h"

#include <algorithm>
#include <cstring>
#include <iostream>

#ifndef _WIN32
#include <arpa/inet.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace Fractal {

OscReceiver::OscReceiver() {
#ifdef _WIN32
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
}

OscReceiver::~OscReceiver() {
    stop();
#ifdef _WIN32
    WSACleanup();
#endif
}

bool OscReceiver::start(int port) {
    stop();
    m_port = std::clamp(port, 1, 65535);

    auto s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
#ifdef _WIN32
    if (s == INVALID_SOCKET) { m_error = "socket() failed"; return false; }
    u_long nonblock = 1;
    ioctlsocket(s, FIONBIO, &nonblock);
#else
    if (s < 0) { m_error = "socket() failed"; return false; }
    fcntl(s, F_SETFL, O_NONBLOCK);
#endif

    int reuse = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(static_cast<uint16_t>(m_port));

    if (bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        m_error = "Cannot bind UDP port " + std::to_string(m_port);
#ifdef _WIN32
        closesocket(s);
#else
        close(s);
#endif
        return false;
    }

    m_socket = static_cast<uintptr_t>(s);
    m_error.clear();
    std::cout << "[OSC] Listening on UDP port " << m_port << std::endl;
    return true;
}

void OscReceiver::stop() {
    if (m_socket != ~uintptr_t(0)) {
#ifdef _WIN32
        closesocket(static_cast<SOCKET>(m_socket));
#else
        close(static_cast<int>(m_socket));
#endif
        m_socket = ~uintptr_t(0);
    }
}

void OscReceiver::poll() {
    if (m_socket == ~uintptr_t(0)) return;
    char buf[2048];
    for (int i = 0; i < 64; i++) {
        int n = recvfrom(
#ifdef _WIN32
            static_cast<SOCKET>(m_socket),
#else
            static_cast<int>(m_socket),
#endif
            buf, sizeof(buf), 0, nullptr, nullptr);
        if (n <= 0) break;
        parsePacket(buf, n);
    }
}

static bool readOscString(const char* data, int size, int& offset, std::string& out) {
    int start = offset;
    while (offset < size && data[offset] != '\0') offset++;
    if (offset >= size) return false;
    out.assign(data + start, static_cast<size_t>(offset - start));
    offset = (offset + 4) & ~3;
    return offset <= size;
}

static float readBEFloat(const char* p) {
    uint32_t u = (uint32_t(uint8_t(p[0])) << 24) |
                 (uint32_t(uint8_t(p[1])) << 16) |
                 (uint32_t(uint8_t(p[2])) << 8) |
                  uint32_t(uint8_t(p[3]));
    float f = 0.0f;
    std::memcpy(&f, &u, 4);
    return f;
}

static int32_t readBEInt(const char* p) {
    uint32_t u = (uint32_t(uint8_t(p[0])) << 24) |
                 (uint32_t(uint8_t(p[1])) << 16) |
                 (uint32_t(uint8_t(p[2])) << 8) |
                  uint32_t(uint8_t(p[3]));
    return static_cast<int32_t>(u);
}

void OscReceiver::parsePacket(const char* data, int size) {
    if (size >= 8 && std::memcmp(data, "#bundle\0", 8) == 0) {
        int off = 16;
        while (off + 4 <= size) {
            int32_t elemSize = readBEInt(data + off);
            off += 4;
            if (elemSize <= 0 || off + elemSize > size) break;
            parsePacket(data + off, elemSize);
            off += elemSize;
        }
        return;
    }

    int off = 0;
    std::string addr, tags;
    if (!readOscString(data, size, off, addr) || addr.empty() || addr[0] != '/') return;
    if (!readOscString(data, size, off, tags)) return;
    if (tags.empty() || tags[0] != ',') return;

    for (size_t i = 1; i < tags.size(); i++) {
        char t = tags[i];
        std::string key = (i == 1) ? addr : (addr + "/" + std::to_string(i - 1));
        if (t == 'f' && off + 4 <= size) {
            m_values[key] = readBEFloat(data + off);
            off += 4;
            m_msgCount++;
        } else if (t == 'i' && off + 4 <= size) {
            m_values[key] = static_cast<float>(readBEInt(data + off));
            off += 4;
            m_msgCount++;
        } else if (t == 'T') {
            m_values[key] = 1.0f;
            m_msgCount++;
        } else if (t == 'F') {
            m_values[key] = 0.0f;
            m_msgCount++;
        } else if (t == 's') {
            std::string dummy;
            if (!readOscString(data, size, off, dummy)) break;
        } else {
            break;
        }
    }
}

float OscReceiver::getValue(const std::string& address) const {
    auto it = m_values.find(address);
    return it != m_values.end() ? it->second : 0.0f;
}

std::vector<std::pair<std::string, float>> OscReceiver::getAllValues() const {
    std::vector<std::pair<std::string, float>> out(m_values.begin(), m_values.end());
    std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    return out;
}

} // namespace Fractal
