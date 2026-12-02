// NetworkModules.h - Special/OSCSender and Special/SpoutReceiver

#pragma once

#include "modules/Module.h"
#include <memory>

namespace Fractal {

// Sends up to 4 float values as one OSC message over UDP. Values are normal
// parameters, so link them to audio (chain button) to stream audio features.
// Passes its input through unchanged.
class OSCSenderModule : public Module {
public:
    OSCSenderModule();
    ~OSCSenderModule() override;
    void render(Renderer* renderer, float time) override;
    int getPassthroughInput() const override { return 0; }
    const std::string& getStatus() const { return m_status; }
private:
    bool ensureSocket();
    void closeSocket();
    std::string m_host;
    int m_port = 0;
    uintptr_t m_socket = ~uintptr_t(0);
    void* m_addr = nullptr;      // sockaddr_in
    float m_clock = 0.0f;
    float m_last[4] = {-1e30f, -1e30f, -1e30f, -1e30f};
    std::string m_status = "Idle";
};

class SpoutBridge;   // hides the Spout SDK from the rest of the code
class SpoutSenderBridge;

class SpoutReceiverModule : public Module {
public:
    SpoutReceiverModule();
    ~SpoutReceiverModule() override;
    void render(Renderer* renderer, float time) override;
    void shutdown() override;
    std::string getStatus() const;
    static bool isAvailable();
private:
    void refreshSenders();
    std::unique_ptr<SpoutBridge> m_bridge;
    float m_refreshTimer = 0.0f;
    uint32_t m_tex = 0;
    int m_texW = 0, m_texH = 0;
};

class SpoutSenderModule : public Module {
public:
    SpoutSenderModule();
    ~SpoutSenderModule() override;
    void render(Renderer* renderer, float time) override;
    int getPassthroughInput() const override { return 0; }
    std::string getStatus() const;
    static bool isAvailable();
private:
    std::unique_ptr<SpoutSenderBridge> m_bridge;
    int m_lastW = 0, m_lastH = 0;
    bool m_sending = false;
};

class MidiSenderModule : public Module {
public:
    MidiSenderModule();
    void render(Renderer* renderer, float time) override;
    int getPassthroughInput() const override { return 0; }
    const std::string& getStatus() const { return m_status; }
private:
    int m_lastSent = -1;
    bool m_noteActive = false;
    int m_activeCh = 1, m_activeNote = 60;
    std::string m_status = "Idle";
};

class SerialSenderModule : public Module {
public:
    SerialSenderModule();
    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;
    void shutdown() override;
    int getPassthroughInput() const override { return 0; }
    const std::string& getStatus() const { return m_status; }
private:
    std::unique_ptr<RenderTarget> m_tiny;
    float m_accum = 0.0f;
    std::string m_status = "Idle";
};

class ArtNetSenderModule : public Module {
public:
    ArtNetSenderModule();
    ~ArtNetSenderModule() override;
    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;
    void shutdown() override;
    int getPassthroughInput() const override { return 0; }
    const std::string& getStatus() const { return m_status; }

    static std::vector<uint8_t> buildArtNetPacket(int universe, uint8_t seq, const uint8_t dmx[512]);
private:
    bool ensureSocket();
    void closeSocket();
    std::unique_ptr<RenderTarget> m_tiny;
    std::string m_host;
    uintptr_t m_socket = ~uintptr_t(0);
    void* m_addr = nullptr;
    float m_accum = 0.0f;
    uint8_t m_seq = 0;
    std::string m_status = "Idle";
};

} // namespace Fractal
