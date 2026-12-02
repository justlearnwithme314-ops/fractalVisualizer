// NetworkModules.cpp - OSCSender and SpoutReceiver

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#endif

#include "modules/NetworkModules.h"
#include "modules/SpoutBridge.h"
#include "core/Application.h"
#include "core/MidiOutput.h"
#include "core/SerialManager.h"
#include "core/GL.h"
#include "core/RenderTarget.h"
#include "core/Renderer.h"
#include "core/TextureManager.h"

#include <algorithm>
#include <cstring>
#include <cmath>
#include <iostream>
#include <vector>

#ifndef _WIN32
#include <arpa/inet.h>
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace Fractal {

// OSC encoding (OSC 1.0: padded strings, big-endian float32 args)

static void oscPadString(std::vector<char>& buf, const std::string& s) {
    buf.insert(buf.end(), s.begin(), s.end());
    buf.push_back('\0');
    while (buf.size() % 4) buf.push_back('\0');
}

static void oscFloat(std::vector<char>& buf, float f) {
    uint32_t u;
    std::memcpy(&u, &f, 4);
    buf.push_back(char((u >> 24) & 0xFF));
    buf.push_back(char((u >> 16) & 0xFF));
    buf.push_back(char((u >> 8) & 0xFF));
    buf.push_back(char(u & 0xFF));
}

OSCSenderModule::OSCSenderModule() : Module("OSCSender", ModuleCategory::Special) {
    m_description = "Send parameter values as OSC over UDP (link them to audio)";
    setInputCount(1);
    addString("IP Addr.", "127.0.0.1");
    addInt("Port", 8000, 1, 65535);
    addString("Message", "/myMessage");
    addFloat("Value", 0.0f, 0.0f, 1.0f);
#ifdef _WIN32
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
}

OSCSenderModule::~OSCSenderModule() {
    closeSocket();
    delete static_cast<sockaddr_in*>(m_addr);
#ifdef _WIN32
    WSACleanup();
#endif
}

void OSCSenderModule::closeSocket() {
    if (m_socket != ~uintptr_t(0)) {
#ifdef _WIN32
        closesocket(SOCKET(m_socket));
#else
        close(int(m_socket));
#endif
        m_socket = ~uintptr_t(0);
    }
}

bool OSCSenderModule::ensureSocket() {
    const std::string& host = getString("IP Addr.");
    const int port = getInt("Port");
    if (m_socket != ~uintptr_t(0) && host == m_host && port == m_port) return true;
    closeSocket();
    m_host = host;
    m_port = port;

    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    addrinfo* res = nullptr;
    if (getaddrinfo(host.c_str(), nullptr, &hints, &res) != 0 || !res) {
        m_status = "Unknown host " + host;
        return false;
    }
    if (!m_addr) m_addr = new sockaddr_in{};
    auto* sa = static_cast<sockaddr_in*>(m_addr);
    std::memcpy(sa, res->ai_addr, sizeof(sockaddr_in));
    sa->sin_port = htons(static_cast<uint16_t>(port));
    freeaddrinfo(res);

    auto s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
#ifdef _WIN32
    if (s == INVALID_SOCKET) { m_status = "socket() failed"; return false; }
#else
    if (s < 0) { m_status = "socket() failed"; return false; }
#endif
    m_socket = uintptr_t(s);
    m_status = "Sending to " + host + ":" + std::to_string(port);
    return true;
}

void OSCSenderModule::render(Renderer* renderer, float) {
    (void)renderer;
    const int count = 1;
    float v[4] = {getFloat("Value"), 0.0f, 0.0f, 0.0f};
    // Send when the value changes (link it to audio to stream it)
    bool send = std::fabs(v[0] - m_last[0]) > 1e-6f;
    if (!send || !ensureSocket()) return;

    std::string address = getString("Message");
    if (address.empty() || address[0] != '/') address = "/" + address;
    std::vector<char> buf;
    oscPadString(buf, address);
    oscPadString(buf, "," + std::string(size_t(count), 'f'));
    for (int i = 0; i < count; i++) oscFloat(buf, v[i]);

    sendto(
#ifdef _WIN32
        SOCKET(m_socket),
#else
        int(m_socket),
#endif
        buf.data(), int(buf.size()), 0, static_cast<sockaddr*>(m_addr), sizeof(sockaddr_in));
    for (int i = 0; i < 4; i++) m_last[i] = v[i];
}

// SpoutReceiver

SpoutReceiverModule::SpoutReceiverModule() : Module("SpoutReceiver", ModuleCategory::Special) {
    m_description = "Receive video from another app via Spout";
    m_bridge = std::make_unique<SpoutBridge>();
    addEnum("Sender", 0, {"(Not selected)"});
    addString("senderName", "").hidden = true;
    refreshSenders();
}

SpoutReceiverModule::~SpoutReceiverModule() = default;

bool SpoutReceiverModule::isAvailable() {
    return SpoutBridge::available();
}

void SpoutReceiverModule::refreshSenders() {
    ModuleParameter* p = getParameter("Sender");
    const std::string& saved = getString("senderName");
    p->enumLabels = {"(Not selected)"};
    for (const auto& s : m_bridge->senders()) p->enumLabels.push_back(s);
    p->enumValues.clear();
    for (int i = 0; i < int(p->enumLabels.size()); i++) p->enumValues.push_back(i);
    p->maxValue = float(p->enumLabels.size() - 1);
    p->intValue = 0;
    for (int i = 1; i < int(p->enumLabels.size()); i++)
        if (p->enumLabels[i] == saved) p->intValue = i;
}

std::string SpoutReceiverModule::getStatus() const {
    if (!SpoutBridge::available()) return "Spout not available on this platform";
    if (m_bridge->connected()) return "Receiving " + m_bridge->connectedName() + " (" +
                                      std::to_string(m_texW) + "x" + std::to_string(m_texH) + ")";
    return "Waiting for a Spout sender";
}

void SpoutReceiverModule::shutdown() {
    if (m_tex) TextureManager::getInstance().deleteTexture(m_tex);
    m_tex = 0;
    Module::shutdown();
}

void SpoutReceiverModule::render(Renderer* renderer, float) {
    if (!m_outputTarget) return;
    // Senders come and go: refresh the list about once a second
    m_refreshTimer += renderer->getDeltaTime();
    if (m_refreshTimer > 1.0f) { m_refreshTimer = 0.0f; refreshSenders(); }

    ModuleParameter* p = getParameter("Sender");
    int idx = std::clamp(p->intValue, 0, int(p->enumLabels.size()) - 1);
    std::string name = idx > 0 ? p->enumLabels[idx] : std::string();
    getParameter("senderName")->stringValue = name;
    m_bridge->setSender(name);

    auto& tm = TextureManager::getInstance();
    if (!m_tex) { m_tex = tm.createTexture(16, 16, nullptr, true); m_texW = m_texH = 16; }
    int w = m_texW, h = m_texH;
    bool resized = false;
    bool got = m_bridge->receive(m_tex, w, h, resized);
    if (resized && w > 0 && h > 0) {
        tm.deleteTexture(m_tex);
        m_tex = tm.createTexture(w, h, nullptr, true);
        m_texW = w; m_texH = h;
        got = m_bridge->receive(m_tex, w, h, resized);
    }

    m_outputTarget->bind();
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    if (idx > 0 && (got || m_bridge->connected())) {
        // Received flipped into GL orientation
        const int W = m_outputTarget->getWidth(), H = m_outputTarget->getHeight();
        int x = 0, y = 0, dw = W, dh = H;
        int fit = 0;
        if (fit != 2 && m_texW > 0 && m_texH > 0) {
            float ta = float(m_texW) / m_texH, oa = float(W) / H;
            bool wb = fit == 0 ? ta > oa : ta < oa;
            if (wb) { dw = W; dh = int(W / ta); } else { dh = H; dw = int(H * ta); }
            x = (W - dw) / 2; y = (H - dh) / 2;
        }
        renderer->drawTexture(m_tex, x, y, dw, dh, false, true);   // received with invert=true
    }
    RenderTarget::unbind();
}

// SpoutSender

SpoutSenderModule::SpoutSenderModule() : Module("SpoutSender", ModuleCategory::Special) {
    m_description = "Publish input video to other apps via Spout (passes input through)";
    setInputCount(1);
    m_inputNames = {"Video"};
    m_bridge = std::make_unique<SpoutSenderBridge>();
    addString("Sender Name", "Fractal");
}

SpoutSenderModule::~SpoutSenderModule() = default;

bool SpoutSenderModule::isAvailable() {
    return SpoutSenderBridge::available();
}

std::string SpoutSenderModule::getStatus() const {
    if (!SpoutSenderBridge::available()) return "Spout not available on this platform";
    if (m_sending) return "Sending '" + m_bridge->activeName() + "' (" +
                          std::to_string(m_lastW) + "x" + std::to_string(m_lastH) + ")";
    return "Waiting for input";
}

void SpoutSenderModule::render(Renderer*, float) {
    uint32_t tex = getInputTexture(0);
    int w = getInputWidth(0), h = getInputHeight(0);
    if (!tex || w <= 0 || h <= 0) { m_sending = false; return; }
    m_bridge->setSenderName(getString("Sender Name"));
    m_lastW = w; m_lastH = h;
    m_sending = m_bridge->send(tex, w, h);
}

// MidiSender

MidiSenderModule::MidiSenderModule() : Module("MidiSender", ModuleCategory::Special) {
    m_description = "Send MIDI CC or Note triggers from linked audio / LFO parameters";
    setInputCount(1);
    addEnum("Mode", 0, {"CC", "Note Gate"});
    addInt("Channel", 1, 1, 16);
    addInt("Number", 1, 0, 127);
    addFloat("Value", 0.0f, 0.0f, 1.0f);
    addFloat("Threshold", 0.5f, 0.05f, 0.95f);
}

void MidiSenderModule::render(Renderer*, float) {
    MidiOutput* out = Application::getInstance().getMidiOutput();
    if (!out || !out->isOpen()) {
        m_status = "No MIDI Out device open (Show Control -> MIDI)";
        return;
    }
    const int mode = getInt("Mode");
    const int ch = std::clamp(getInt("Channel"), 1, 16);
    const int num = std::clamp(getInt("Number"), 0, 127);
    const float val = std::clamp(getFloat("Value"), 0.0f, 1.0f);

    if (mode == 0) {
        if (m_noteActive) { out->sendNoteOff(m_activeCh, m_activeNote); m_noteActive = false; }
        int iv = int(std::lround(val * 127.0f));
        if (iv != m_lastSent) {
            out->sendCC(ch, num, iv);
            m_lastSent = iv;
            m_status = "Sent CC " + std::to_string(num) + " = " + std::to_string(iv);
        }
    } else {
        bool on = val >= getFloat("Threshold");
        if (on && !m_noteActive) {
            int vel = std::max(1, int(std::lround(val * 127.0f)));
            out->sendNoteOn(ch, num, vel);
            m_noteActive = true; m_activeCh = ch; m_activeNote = num;
            m_status = "Note " + std::to_string(num) + " ON";
        } else if (!on && m_noteActive) {
            out->sendNoteOff(m_activeCh, m_activeNote);
            m_noteActive = false;
            m_status = "Note " + std::to_string(m_activeNote) + " OFF";
        }
    }
}

// Helper: sample average RGB from input texture into 4x4 tiny FBO
static void sampleAverageRGB(RenderTarget* tiny, Renderer* renderer, uint32_t tex, float outRgb[3]) {
    if (!tiny || !renderer || !tex) return;
    tiny->bind();
    renderer->drawTexture(tex, 0, 0, 4, 4, false, true);
    uint8_t px[4 * 4 * 4] = {};
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, 4, 4, GL_RGBA, GL_UNSIGNED_BYTE, px);
    RenderTarget::unbind();
    float r = 0, g = 0, b = 0;
    for (int i = 0; i < 16; i++) {
        r += px[i * 4 + 0];
        g += px[i * 4 + 1];
        b += px[i * 4 + 2];
    }
    outRgb[0] = r / (16.0f * 255.0f);
    outRgb[1] = g / (16.0f * 255.0f);
    outRgb[2] = b / (16.0f * 255.0f);
}

// SerialSender

SerialSenderModule::SerialSenderModule() : Module("SerialSender", ModuleCategory::Special) {
    m_description = "Forward audio, color, and parameter signals to Arduino / microcontroller via Serial";
    setInputCount(1);
    addEnum("Protocol", 0, {"CSV", "Key:Val", "Binary Frame", "Adalight"});
    addFloat("Rate (Hz)", 30.0f, 1.0f, 120.0f);
    addBool("Sample Input RGB", true);
    addColor("Color", 0.3f, 0.7f, 1.0f, 1.0f);
    addFloat("Ch 1 (Vol)", 0.0f, 0.0f, 1.0f);
    addFloat("Ch 2 (Bass)", 0.0f, 0.0f, 1.0f);
    addFloat("Ch 3 (Mid)", 0.0f, 0.0f, 1.0f);
    addFloat("Ch 4 (High)", 0.0f, 0.0f, 1.0f);
}

bool SerialSenderModule::initialize(int width, int height) {
    if (!Module::initialize(width, height)) return false;
    m_tiny = std::make_unique<RenderTarget>();
    m_tiny->create(4, 4);
    return true;
}

void SerialSenderModule::shutdown() {
    m_tiny.reset();
    Module::shutdown();
}

void SerialSenderModule::render(Renderer* renderer, float) {
    SerialManager* sm = Application::getInstance().getSerialManager();
    if (!sm || !sm->isConnected()) {
        m_status = "No Serial port connected (Show Control -> Serial)";
        return;
    }
    float dt = renderer ? renderer->getDeltaTime() : (1.0f / 60.0f);
    float interval = 1.0f / std::clamp(getFloat("Rate (Hz)"), 1.0f, 120.0f);
    m_accum += dt;
    if (m_accum < interval) return;
    m_accum -= interval;
    if (m_accum > interval) m_accum = 0.0f;

    SerialLightFrame f;
    float ch1 = getFloat("Ch 1 (Vol)"), ch2 = getFloat("Ch 2 (Bass)"), ch3 = getFloat("Ch 3 (Mid)"), ch4 = getFloat("Ch 4 (High)");
    f.volume = ch1 > 0.001f ? ch1 : m_audio.volume;
    f.bass   = ch2 > 0.001f ? ch2 : m_audio.bass;
    f.mid    = ch3 > 0.001f ? ch3 : m_audio.mid;
    f.high   = ch4 > 0.001f ? ch4 : m_audio.high;
    f.beat   = m_audio.beat;
    f.onset  = m_audio.onset;

    float rgb[3] = {1.0f, 1.0f, 1.0f};
    if (auto* cp = getParameter("Color")) {
        rgb[0] = cp->colorValue[0]; rgb[1] = cp->colorValue[1]; rgb[2] = cp->colorValue[2];
    }
    uint32_t inTex = getInputTexture(0);
    if (getBool("Sample Input RGB") && inTex) {
        sampleAverageRGB(m_tiny.get(), renderer, inTex, rgb);
    }
    f.r = rgb[0]; f.g = rgb[1]; f.b = rgb[2];

    SerialProtocol proto = static_cast<SerialProtocol>(std::clamp(getInt("Protocol"), 0, 3));
    if (sm->sendFrame(proto, f)) {
        m_status = "Sending " + sm->getPortName() + " (" + std::to_string(sm->getTxCount()) + " pkts)";
    }
}

// ArtNetSender

ArtNetSenderModule::ArtNetSenderModule() : Module("ArtNetSender", ModuleCategory::Special) {
    m_description = "Send Art-Net 4 DMX512 over UDP (port 6454) to stage lights / WLED / DMX nodes";
    setInputCount(1);
    addString("IP Addr.", "127.0.0.1");
    addInt("Universe", 0, 0, 15);
    addInt("Start Ch", 1, 1, 505);
    addFloat("Rate (Hz)", 30.0f, 1.0f, 60.0f);
    addBool("Sample Input RGB", true);
    addFloat("Ch 1 (R)", 0.0f, 0.0f, 1.0f);
    addFloat("Ch 2 (G)", 0.0f, 0.0f, 1.0f);
    addFloat("Ch 3 (B)", 0.0f, 0.0f, 1.0f);
    addFloat("Ch 4 (Dimmer)", 1.0f, 0.0f, 1.0f);
    addFloat("Ch 5", 0.0f, 0.0f, 1.0f);
    addFloat("Ch 6", 0.0f, 0.0f, 1.0f);
    addFloat("Ch 7", 0.0f, 0.0f, 1.0f);
    addFloat("Ch 8", 0.0f, 0.0f, 1.0f);
#ifdef _WIN32
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
}

ArtNetSenderModule::~ArtNetSenderModule() {
    closeSocket();
    delete static_cast<sockaddr_in*>(m_addr);
#ifdef _WIN32
    WSACleanup();
#endif
}

bool ArtNetSenderModule::initialize(int width, int height) {
    if (!Module::initialize(width, height)) return false;
    m_tiny = std::make_unique<RenderTarget>();
    m_tiny->create(4, 4);
    return true;
}

void ArtNetSenderModule::shutdown() {
    m_tiny.reset();
    Module::shutdown();
}

void ArtNetSenderModule::closeSocket() {
    if (m_socket != ~uintptr_t(0)) {
#ifdef _WIN32
        closesocket(SOCKET(m_socket));
#else
        close(int(m_socket));
#endif
        m_socket = ~uintptr_t(0);
    }
}

bool ArtNetSenderModule::ensureSocket() {
    const std::string& host = getString("IP Addr.");
    if (m_socket != ~uintptr_t(0) && host == m_host) return true;
    closeSocket();
    m_host = host;

    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    addrinfo* res = nullptr;
    if (getaddrinfo(host.c_str(), nullptr, &hints, &res) != 0 || !res) {
        m_status = "Unknown host " + host;
        return false;
    }
    if (!m_addr) m_addr = new sockaddr_in{};
    auto* sa = static_cast<sockaddr_in*>(m_addr);
    std::memcpy(sa, res->ai_addr, sizeof(sockaddr_in));
    sa->sin_port = htons(6454);
    freeaddrinfo(res);

    auto s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
#ifdef _WIN32
    if (s == INVALID_SOCKET) { m_status = "socket() failed"; return false; }
#else
    if (s < 0) { m_status = "socket() failed"; return false; }
#endif
    int bcast = 1;
    setsockopt(s, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char*>(&bcast), sizeof(bcast));
    m_socket = uintptr_t(s);
    m_status = "Art-Net -> " + host + ":6454";
    return true;
}

std::vector<uint8_t> ArtNetSenderModule::buildArtNetPacket(int universe, uint8_t seq, const uint8_t dmx[512]) {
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

void ArtNetSenderModule::render(Renderer* renderer, float) {
    float dt = renderer ? renderer->getDeltaTime() : (1.0f / 60.0f);
    float interval = 1.0f / std::clamp(getFloat("Rate (Hz)"), 1.0f, 60.0f);
    m_accum += dt;
    if (m_accum < interval) return;
    m_accum -= interval;
    if (m_accum > interval) m_accum = 0.0f;

    if (!ensureSocket()) return;

    uint8_t dmx[512] = {};
    int base = std::clamp(getInt("Start Ch"), 1, 505) - 1;
    float chVals[8] = {
        getFloat("Ch 1 (R)"), getFloat("Ch 2 (G)"), getFloat("Ch 3 (B)"), getFloat("Ch 4 (Dimmer)"),
        getFloat("Ch 5"), getFloat("Ch 6"), getFloat("Ch 7"), getFloat("Ch 8")
    };
    uint32_t inTex = getInputTexture(0);
    if (getBool("Sample Input RGB") && inTex) {
        sampleAverageRGB(m_tiny.get(), renderer, inTex, chVals);
    }
    for (int i = 0; i < 8; i++) {
        dmx[base + i] = static_cast<uint8_t>(std::clamp(std::lround(chVals[i] * 255.0f), 0L, 255L));
    }

    m_seq = (m_seq == 255) ? 1 : uint8_t(m_seq + 1);
    auto pkt = buildArtNetPacket(getInt("Universe"), m_seq, dmx);
    sendto(
#ifdef _WIN32
        SOCKET(m_socket),
#else
        int(m_socket),
#endif
        reinterpret_cast<const char*>(pkt.data()), int(pkt.size()), 0,
        static_cast<sockaddr*>(m_addr), sizeof(sockaddr_in));
}

} // namespace Fractal
