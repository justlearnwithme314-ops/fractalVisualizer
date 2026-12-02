// SerialPort.cpp - Win32 / POSIX non-blocking serial port implementation

#include "core/SerialPort.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#include <fcntl.h>
#include <termios.h>
#include <unistd.h>
#endif

#include <algorithm>
#include <cstring>

namespace Fractal {

#ifdef _WIN32
static std::wstring widenSer(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w.data(), n);
    if (!w.empty() && w.back() == L'\0') w.pop_back();
    return w;
}

static std::string narrowSer(const wchar_t* w) {
    if (!w || !w[0]) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), n, nullptr, nullptr);
    if (!s.empty() && s.back() == '\0') s.pop_back();
    return s;
}
#endif

SerialPort::SerialPort() = default;
SerialPort::~SerialPort() { close(); }

std::vector<std::string> SerialPort::listPorts() {
    std::vector<std::string> ports;
#ifdef _WIN32
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DEVICEMAP\\SERIALCOMM", 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        DWORD idx = 0;
        wchar_t valName[256];
        BYTE data[256];
        while (true) {
            DWORD valLen = 256, dataLen = sizeof(data), type = 0;
            LONG res = RegEnumValueW(hKey, idx++, valName, &valLen, nullptr, &type, data, &dataLen);
            if (res != ERROR_SUCCESS) break;
            if (type == REG_SZ) {
                std::string port = narrowSer(reinterpret_cast<const wchar_t*>(data));
                if (!port.empty()) ports.push_back(port);
            }
        }
        RegCloseKey(hKey);
    }
    std::sort(ports.begin(), ports.end(), [](const std::string& a, const std::string& b) {
        if (a.size() != b.size()) return a.size() < b.size();
        return a < b;
    });
#else
    if (DIR* d = opendir("/dev")) {
        while (dirent* e = readdir(d)) {
            std::string n = e->d_name;
            if (n.rfind("ttyUSB", 0) == 0 || n.rfind("ttyACM", 0) == 0 || n.rfind("cu.usb", 0) == 0) {
                ports.push_back("/dev/" + n);
            }
        }
        closedir(d);
    }
    std::sort(ports.begin(), ports.end());
#endif
    return ports;
}

bool SerialPort::open(const std::string& portName, int baudRate) {
    close();
    m_lastError.clear();
    m_portName = portName;
    m_baudRate = baudRate;

#ifdef _WIN32
    std::string devPath = (portName.rfind("\\\\.\\", 0) == 0) ? portName : ("\\\\.\\" + portName);
    HANDLE h = CreateFileW(widenSer(devPath).c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        m_lastError = "Cannot open " + portName;
        return false;
    }

    DCB dcb{};
    dcb.DCBlength = sizeof(dcb);
    if (!GetCommState(h, &dcb)) {
        CloseHandle(h);
        m_lastError = "GetCommState failed";
        return false;
    }
    dcb.BaudRate = static_cast<DWORD>(baudRate);
    dcb.ByteSize = 8;
    dcb.Parity = NOPARITY;
    dcb.StopBits = ONESTOPBIT;
    dcb.fBinary = TRUE;
    dcb.fDtrControl = DTR_CONTROL_ENABLE;
    dcb.fRtsControl = RTS_CONTROL_ENABLE;
    if (!SetCommState(h, &dcb)) {
        CloseHandle(h);
        m_lastError = "SetCommState failed";
        return false;
    }

    COMMTIMEOUTS to{};
    to.ReadIntervalTimeout = MAXDWORD;
    to.ReadTotalTimeoutMultiplier = 0;
    to.ReadTotalTimeoutConstant = 0;
    to.WriteTotalTimeoutMultiplier = 0;
    to.WriteTotalTimeoutConstant = 50;
    SetCommTimeouts(h, &to);
    PurgeComm(h, PURGE_RXCLEAR | PURGE_TXCLEAR);

    m_handle = h;
    return true;
#else
    int fd = ::open(portName.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (fd < 0) { m_lastError = "Cannot open " + portName; return false; }
    termios tty{};
    if (tcgetattr(fd, &tty) == 0) {
        cfmakeraw(&tty);
        speed_t spd = B115200;
        if (baudRate == 9600) spd = B9600;
        else if (baudRate == 38400) spd = B38400;
        else if (baudRate == 57600) spd = B57600;
        cfsetispeed(&tty, spd);
        cfsetospeed(&tty, spd);
        tty.c_cflag |= (CLOCAL | CREAD);
        tcsetattr(fd, TCSANOW, &tty);
    }
    m_fd = fd;
    return true;
#endif
}

void SerialPort::close() {
#ifdef _WIN32
    if (m_handle) {
        CloseHandle(static_cast<HANDLE>(m_handle));
        m_handle = nullptr;
    }
#else
    if (m_fd >= 0) {
        ::close(m_fd);
        m_fd = -1;
    }
#endif
}

bool SerialPort::isOpen() const {
#ifdef _WIN32
    return m_handle != nullptr;
#else
    return m_fd >= 0;
#endif
}

bool SerialPort::writeBytes(const uint8_t* data, size_t len) {
    if (!isOpen() || !data || len == 0) return false;
#ifdef _WIN32
    DWORD written = 0;
    return WriteFile(static_cast<HANDLE>(m_handle), data, static_cast<DWORD>(len), &written, nullptr) && written == len;
#else
    ssize_t n = ::write(m_fd, data, len);
    return n == static_cast<ssize_t>(len);
#endif
}

bool SerialPort::writeLine(const std::string& line) {
    std::string s = line;
    if (s.empty() || s.back() != '\n') s.push_back('\n');
    return writeBytes(reinterpret_cast<const uint8_t*>(s.data()), s.size());
}

int SerialPort::readAvailable(char* buf, int maxLen) {
    if (!isOpen() || !buf || maxLen <= 0) return 0;
#ifdef _WIN32
    DWORD readBytes = 0;
    if (!ReadFile(static_cast<HANDLE>(m_handle), buf, static_cast<DWORD>(maxLen), &readBytes, nullptr)) return 0;
    return static_cast<int>(readBytes);
#else
    ssize_t n = ::read(m_fd, buf, static_cast<size_t>(maxLen));
    return n > 0 ? static_cast<int>(n) : 0;
#endif
}

} // namespace Fractal
