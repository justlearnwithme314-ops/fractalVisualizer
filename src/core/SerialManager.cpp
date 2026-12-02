// SerialManager.cpp - Arduino / microcontroller signal forwarding & sensor parsing

#include "core/SerialManager.h"
#include "modules/Module.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>

namespace Fractal {

SerialManager::SerialManager() = default;
SerialManager::~SerialManager() { disconnect(); }

bool SerialManager::connect(const std::string& port, int baudRate) {
    m_baudRate = baudRate;
    bool ok = m_port.open(port, baudRate);
    if (ok) pushLog("Connected " + port + " @ " + std::to_string(baudRate));
    else pushLog("Error: " + m_port.getLastError());
    return ok;
}

void SerialManager::disconnect() {
    if (m_port.isOpen()) {
        pushLog("Disconnected " + m_port.getPortName());
        m_port.close();
    }
}

void SerialManager::pushLog(const std::string& entry) {
    if (m_log.size() >= 16) m_log.pop_front();
    m_log.push_back(entry);
}

static uint8_t toU8(float v) {
    return static_cast<uint8_t>(std::clamp(std::lround(v * 255.0f), 0L, 255L));
}

std::vector<uint8_t> SerialManager::formatPacket(SerialProtocol proto, const SerialLightFrame& f) {
    uint8_t vol = toU8(f.volume);
    uint8_t bass = toU8(f.bass);
    uint8_t mid = toU8(f.mid);
    uint8_t high = toU8(f.high);
    uint8_t beat = f.beat ? 255 : 0;
    uint8_t onset = toU8(f.onset);
    uint8_t r = toU8(f.r);
    uint8_t g = toU8(f.g);
    uint8_t b = toU8(f.b);

    if (proto == SerialProtocol::CSV) {
        char buf[96];
        int n = std::snprintf(buf, sizeof(buf), "%u,%u,%u,%u,%d,%u,%u,%u\n",
                              vol, bass, mid, high, f.beat ? 1 : 0, r, g, b);
        return std::vector<uint8_t>(buf, buf + std::max(0, n));
    }
    if (proto == SerialProtocol::KeyValue) {
        char buf[128];
        int n = std::snprintf(buf, sizeof(buf), "V:%u,B:%u,M:%u,H:%u,T:%d,R:%u,G:%u,BL:%u\n",
                              vol, bass, mid, high, f.beat ? 1 : 0, r, g, b);
        return std::vector<uint8_t>(buf, buf + std::max(0, n));
    }
    if (proto == SerialProtocol::BinaryFrame) {
        std::vector<uint8_t> pkt = {0xAA, 0x55, vol, bass, mid, high, beat, onset, r, g, b, 0};
        uint8_t x = 0;
        for (size_t i = 2; i < 11; i++) x ^= pkt[i];
        pkt[11] = x;
        return pkt;
    }
    // Adalight (FastLED / WLED): 1 RGB zone ('Ada', hi=0, lo=0, chk=0x55, R, G, B)
    return {'A', 'd', 'a', 0x00, 0x00, 0x55, r, g, b};
}

bool SerialManager::sendFrame(SerialProtocol proto, const SerialLightFrame& frame) {
    if (!m_port.isOpen()) return false;
    auto pkt = formatPacket(proto, frame);
    if (pkt.empty()) return false;
    if (m_port.writeBytes(pkt.data(), pkt.size())) {
        m_txCount++;
        if (proto == SerialProtocol::CSV || proto == SerialProtocol::KeyValue) {
            std::string s(pkt.begin(), pkt.end());
            while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
            if (m_txCount % 15 == 1) pushLog("TX: " + s);
        } else if (m_txCount % 15 == 1) {
            pushLog("TX: [" + std::to_string(pkt.size()) + " bytes]");
        }
        return true;
    }
    return false;
}

bool SerialManager::sendRawLine(const std::string& line) {
    if (!m_port.isOpen()) return false;
    if (m_port.writeLine(line)) {
        m_txCount++;
        pushLog("TX: " + line);
        return true;
    }
    return false;
}

void SerialManager::parseInboundText(const std::string& text) {
    m_rxBuffer += text;
    size_t pos = 0;
    while ((pos = m_rxBuffer.find('\n')) != std::string::npos) {
        std::string line = m_rxBuffer.substr(0, pos);
        m_rxBuffer.erase(0, pos + 1);
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (line.empty()) continue;

        m_rxCount++;
        pushLog("RX: " + line);

        // Support tokens like "S0:0.75", "A0=512", "0:1023" or comma-separated values
        std::stringstream ss(line);
        std::string tok;
        int sequentialIdx = 0;
        while (std::getline(ss, tok, ',')) {
            size_t sep = tok.find(':');
            if (sep == std::string::npos) sep = tok.find('=');
            int ch = -1;
            float val = 0.0f;
            try {
                if (sep != std::string::npos) {
                    std::string key = tok.substr(0, sep);
                    std::string vstr = tok.substr(sep + 1);
                    while (!key.empty() && (key[0] == 'S' || key[0] == 's' || key[0] == 'A' || key[0] == 'a' || key[0] == ' '))
                        key.erase(key.begin());
                    ch = std::stoi(key);
                    val = std::stof(vstr);
                } else {
                    ch = sequentialIdx++;
                    val = std::stof(tok);
                }
            } catch (...) {
                continue;
            }
            if (ch >= 0 && ch < 8) {
                if (val > 1.0f) val = val / 1023.0f; // Auto-normalize 10-bit Arduino ADC
                m_inValues[ch] = std::clamp(val, 0.0f, 1.0f);
            }
        }
    }
    if (m_rxBuffer.size() > 1024) m_rxBuffer.clear();
}

void SerialManager::update(float dt, const AudioFrame& audio) {
    if (!m_port.isOpen()) return;

    char buf[256];
    int n = m_port.readAvailable(buf, sizeof(buf));
    if (n > 0) parseInboundText(std::string(buf, static_cast<size_t>(n)));

    if (!m_autoForward) return;
    float interval = 1.0f / std::clamp(m_sendRateHz, 1.0f, 120.0f);
    m_accum += dt;
    if (m_accum >= interval) {
        m_accum -= interval;
        if (m_accum > interval) m_accum = 0.0f;
        SerialLightFrame f;
        f.volume = audio.volume;
        f.bass = audio.bass;
        f.mid = audio.mid;
        f.high = audio.high;
        f.beat = audio.beat;
        f.onset = audio.onset;
        f.r = m_color[0];
        f.g = m_color[1];
        f.b = m_color[2];
        sendFrame(m_protocol, f);
    }
}

const char* SerialManager::protocolName(SerialProtocol p) {
    switch (p) {
        case SerialProtocol::CSV:         return "CSV (vol,bass,mid,high,beat,r,g,b)";
        case SerialProtocol::KeyValue:    return "Key:Val (V:..,B:..,R:..)";
        case SerialProtocol::BinaryFrame: return "Binary Frame (12B 0xAA 0x55)";
        case SerialProtocol::Adalight:    return "Adalight (FastLED / WLED)";
    }
    return "?";
}

const char* SerialManager::arduinoExampleSketch(SerialProtocol p) {
    if (p == SerialProtocol::BinaryFrame) {
        return
R"(// Fractal Binary Frame Arduino Receiver (115200 baud)
// Packet: [0xAA, 0x55, vol, bass, mid, high, beat, onset, r, g, b, xor]
void setup() { Serial.begin(115200); pinMode(9, OUTPUT); pinMode(10, OUTPUT); pinMode(11, OUTPUT); }
void loop() {
  if (Serial.available() >= 12) {
    if (Serial.read() == 0xAA && Serial.read() == 0x55) {
      uint8_t d[10];
      Serial.readBytes(d, 10);
      uint8_t x = 0; for (int i = 0; i < 9; i++) x ^= d[i];
      if (x == d[9]) {
        analogWrite(9,  (d[6] * d[1]) / 255); // R * bass
        analogWrite(10, (d[7] * d[2]) / 255); // G * mid
        analogWrite(11, (d[8] * d[3]) / 255); // B * high
      }
    }
  }
  // Optional: send potentiometer on A0 back as Serial1 link source
  // Serial.print("S0:"); Serial.println(analogRead(A0));
}
)";
    }
    return
R"(// Fractal CSV Light Controller for Arduino (115200 baud)
// Format: vol,bass,mid,high,beat,r,g,b\n
const int PIN_R = 9, PIN_G = 10, PIN_B = 11, PIN_BEAT = 13;
void setup() {
  Serial.begin(115200);
  pinMode(PIN_R, OUTPUT); pinMode(PIN_G, OUTPUT); pinMode(PIN_B, OUTPUT); pinMode(PIN_BEAT, OUTPUT);
}
void loop() {
  if (Serial.available()) {
    int vol  = Serial.parseInt();
    int bass = Serial.parseInt();
    int mid  = Serial.parseInt();
    int high = Serial.parseInt();
    int beat = Serial.parseInt();
    int r    = Serial.parseInt();
    int g    = Serial.parseInt();
    int b    = Serial.parseInt();
    if (Serial.read() == '\n') {
      float scale = vol / 255.0f;
      analogWrite(PIN_R, constrain((int)(r * scale), 0, 255));
      analogWrite(PIN_G, constrain((int)(g * scale), 0, 255));
      analogWrite(PIN_B, constrain((int)(b * scale), 0, 255));
      digitalWrite(PIN_BEAT, beat ? HIGH : LOW);
    }
  }
}
)";
}

} // namespace Fractal
