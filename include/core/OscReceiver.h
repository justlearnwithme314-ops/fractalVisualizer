// OscReceiver.h - Non-blocking UDP OSC 1.0 receiver

#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace Fractal {

class OscReceiver {
public:
    OscReceiver();
    ~OscReceiver();

    OscReceiver(const OscReceiver&) = delete;
    OscReceiver& operator=(const OscReceiver&) = delete;

    bool start(int port = 9000);
    void stop();
    bool isListening() const { return m_socket != ~uintptr_t(0); }
    int getPort() const { return m_port; }
    const std::string& getLastError() const { return m_error; }

    // Drain pending UDP packets (call once per frame on main thread)
    void poll();

    float getValue(const std::string& address) const;
    std::vector<std::pair<std::string, float>> getAllValues() const;
    int getMessageCount() const { return m_msgCount; }

private:
    void parsePacket(const char* data, int size);

    uintptr_t m_socket = ~uintptr_t(0);
    int m_port = 9000;
    int m_msgCount = 0;
    std::string m_error;
    std::unordered_map<std::string, float> m_values;
};

} // namespace Fractal
