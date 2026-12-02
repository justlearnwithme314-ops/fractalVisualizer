// SpoutBridge.h - Thin wrapper around the Spout2 SDK receiver.
// Implemented in SpoutBridge.cpp, the only file that includes Spout headers
// (Spout ships its own GL extension loader that clashes with GLEW).

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace Fractal {

class SpoutBridge {
public:
    SpoutBridge();
    ~SpoutBridge();

    static bool available();

    std::vector<std::string> senders();
    void setSender(const std::string& name);   // empty = active sender

    // Receive into `texture` (GL_TEXTURE_2D, RGBA8). Returns true if a frame was
    // received. If the sender size changed, `resized` is set and the caller must
    // reallocate the texture to width x height before the next call.
    bool receive(uint32_t texture, int& width, int& height, bool& resized);

    std::string connectedName() const;
    bool connected() const;

private:
    void* m_impl = nullptr;
};

class SpoutSenderBridge {
public:
    SpoutSenderBridge();
    ~SpoutSenderBridge();

    static bool available();
    void setSenderName(const std::string& name);
    bool send(uint32_t texture, int width, int height);
    const std::string& activeName() const { return m_active; }

private:
    void* m_impl = nullptr;
    std::string m_active;
};

} // namespace Fractal
