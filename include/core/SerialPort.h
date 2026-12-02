// SerialPort.h - Cross-platform non-blocking serial port I/O (COM / ttyUSB / cu.usb)

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace Fractal {

class SerialPort {
public:
    SerialPort();
    ~SerialPort();

    SerialPort(const SerialPort&) = delete;
    SerialPort& operator=(const SerialPort&) = delete;

    static std::vector<std::string> listPorts();

    bool open(const std::string& portName, int baudRate = 115200);
    void close();
    bool isOpen() const;

    const std::string& getPortName() const { return m_portName; }
    int getBaudRate() const { return m_baudRate; }
    const std::string& getLastError() const { return m_lastError; }

    bool writeBytes(const uint8_t* data, size_t len);
    bool writeLine(const std::string& line);
    int readAvailable(char* buf, int maxLen);

private:
    void* m_handle = nullptr;
    int m_fd = -1;
    std::string m_portName;
    int m_baudRate = 115200;
    std::string m_lastError;
};

} // namespace Fractal
