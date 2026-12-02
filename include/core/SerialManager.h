// SerialManager.h - Global Arduino / microcontroller signal forwarder & sensor reader

#pragma once

#include "core/SerialPort.h"
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

namespace Fractal {

struct AudioFrame;

enum class SerialProtocol {
    CSV = 0,        // "vol,bass,mid,high,beat,r,g,b\n" (0..255 ints)
    KeyValue = 1,   // "V:128,B:240,M:80,H:45,T:1,R:255,G:120,B2:40\n"
    BinaryFrame = 2,// [0xAA, 0x55, vol, bass, mid, high, beat, onset, r, g, b, xorChecksum]
    Adalight = 3    // ['A','d','a', 0, 0, 0x55, R, G, B] (FastLED/WLED compatible)
};

struct SerialLightFrame {
    float volume = 0.0f;
    float bass = 0.0f;
    float mid = 0.0f;
    float high = 0.0f;
    bool beat = false;
    float onset = 0.0f;
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
};

class SerialManager {
public:
    SerialManager();
    ~SerialManager();

    std::vector<std::string> listPorts() const { return SerialPort::listPorts(); }
    bool connect(const std::string& port, int baudRate = 115200);
    void disconnect();
    bool isConnected() const { return m_port.isOpen(); }
    const std::string& getPortName() const { return m_port.getPortName(); }
    int getBaudRate() const { return m_baudRate; }
    const std::string& getLastError() const { return m_port.getLastError(); }

    void setProtocol(SerialProtocol p) { m_protocol = p; }
    SerialProtocol getProtocol() const { return m_protocol; }
    void setBaudRate(int b) { m_baudRate = b; }
    void setSendRateHz(float hz) { m_sendRateHz = hz; }
    float getSendRateHz() const { return m_sendRateHz; }
    void setAutoForward(bool on) { m_autoForward = on; }
    bool isAutoForward() const { return m_autoForward; }

    void setColor(float r, float g, float b) { m_color[0] = r; m_color[1] = g; m_color[2] = b; }
    const float* getColor() const { return m_color; }

    // Called once per frame from Application::run()
    void update(float dt, const AudioFrame& audio);

    // Send an explicit packet right now (used by SerialSenderModule & Test button)
    bool sendFrame(SerialProtocol proto, const SerialLightFrame& frame);
    bool sendRawLine(const std::string& line);

    // Pure helpers (unit-testable without hardware)
    static std::vector<uint8_t> formatPacket(SerialProtocol proto, const SerialLightFrame& frame);
    void parseInboundText(const std::string& text);

    float getInboundValue(int index) const { return (index >= 0 && index < 8) ? m_inValues[index] : 0.0f; }
    const float* getInboundArray() const { return m_inValues; }

    int getTxCount() const { return m_txCount; }
    int getRxCount() const { return m_rxCount; }
    const std::deque<std::string>& getLog() const { return m_log; }

    static const char* protocolName(SerialProtocol p);
    static const char* arduinoExampleSketch(SerialProtocol p);

private:
    void pushLog(const std::string& entry);

    SerialPort m_port;
    SerialProtocol m_protocol = SerialProtocol::CSV;
    int m_baudRate = 115200;
    float m_sendRateHz = 30.0f;
    bool m_autoForward = false;
    float m_color[3] = {0.3f, 0.7f, 1.0f};
    float m_accum = 0.0f;

    std::string m_rxBuffer;
    float m_inValues[8] = {};
    int m_txCount = 0;
    int m_rxCount = 0;
    std::deque<std::string> m_log;
};

} // namespace Fractal
