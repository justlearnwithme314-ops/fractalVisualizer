// SpoutBridge.cpp - Spout2 receiver (only file that includes Spout headers)

#include "modules/SpoutBridge.h"

#ifdef FRACTAL_HAS_SPOUT
#include <SpoutReceiver.h>
#include <SpoutSender.h>
#endif

namespace Fractal {

#ifdef FRACTAL_HAS_SPOUT

struct SpoutImpl {
    SpoutReceiver receiver;
    std::string wanted;
    std::string applied = "\x01";   // force first SetReceiverName
};

SpoutBridge::SpoutBridge() : m_impl(new SpoutImpl) {}
SpoutBridge::~SpoutBridge() {
    auto* impl = static_cast<SpoutImpl*>(m_impl);
    impl->receiver.ReleaseReceiver();
    delete impl;
}

bool SpoutBridge::available() { return true; }

std::vector<std::string> SpoutBridge::senders() {
    auto* impl = static_cast<SpoutImpl*>(m_impl);
    std::vector<std::string> out;
    int n = impl->receiver.GetSenderCount();
    for (int i = 0; i < n; i++) {
        char name[256] = {};
        if (impl->receiver.GetSender(i, name, 256)) out.push_back(name);
    }
    return out;
}

void SpoutBridge::setSender(const std::string& name) {
    static_cast<SpoutImpl*>(m_impl)->wanted = name;
}

bool SpoutBridge::receive(uint32_t texture, int& width, int& height, bool& resized) {
    auto* impl = static_cast<SpoutImpl*>(m_impl);
    resized = false;
    if (impl->wanted != impl->applied) {
        impl->receiver.ReleaseReceiver();
        impl->receiver.SetReceiverName(impl->wanted.empty() ? nullptr : impl->wanted.c_str());
        impl->applied = impl->wanted;
    }
    // GL_TEXTURE_2D = 0x0DE1; invert so the result is bottom-up like other GL textures
    bool ok = impl->receiver.ReceiveTexture(texture, 0x0DE1, true);
    if (impl->receiver.IsUpdated()) {
        width = int(impl->receiver.GetSenderWidth());
        height = int(impl->receiver.GetSenderHeight());
        resized = true;
    }
    return ok && !resized;
}

std::string SpoutBridge::connectedName() const {
    auto* impl = static_cast<SpoutImpl*>(m_impl);
    const char* n = impl->receiver.GetSenderName();
    return n ? n : "";
}

bool SpoutBridge::connected() const {
    return static_cast<SpoutImpl*>(m_impl)->receiver.IsConnected();
}

struct SpoutSenderImpl {
    SpoutSender sender;
    std::string wanted = "Fractal";
    int lastW = 0, lastH = 0;
    bool initialized = false;
};

SpoutSenderBridge::SpoutSenderBridge() : m_impl(new SpoutSenderImpl) {}
SpoutSenderBridge::~SpoutSenderBridge() {
    auto* impl = static_cast<SpoutSenderImpl*>(m_impl);
    if (impl->initialized) impl->sender.ReleaseSender();
    delete impl;
}
bool SpoutSenderBridge::available() { return true; }
void SpoutSenderBridge::setSenderName(const std::string& name) {
    auto* impl = static_cast<SpoutSenderImpl*>(m_impl);
    std::string next = name.empty() ? std::string("Fractal") : name;
    if (next != impl->wanted) {
        if (impl->initialized) { impl->sender.ReleaseSender(); impl->initialized = false; }
        impl->wanted = next;
    }
}
bool SpoutSenderBridge::send(uint32_t texture, int width, int height) {
    if (!texture || width <= 0 || height <= 0) return false;
    auto* impl = static_cast<SpoutSenderImpl*>(m_impl);
    if (!impl->initialized || impl->lastW != width || impl->lastH != height) {
        if (impl->initialized) impl->sender.ReleaseSender();
        impl->sender.SetSenderName(impl->wanted.c_str());
        impl->lastW = width; impl->lastH = height;
        impl->initialized = true;
        m_active = impl->wanted;
    }
    return impl->sender.SendTexture(texture, 0x0DE1, unsigned(width), unsigned(height), true);
}

#else   // ---------------------------------------------------- no Spout

SpoutBridge::SpoutBridge() = default;
SpoutBridge::~SpoutBridge() = default;
bool SpoutBridge::available() { return false; }
std::vector<std::string> SpoutBridge::senders() { return {}; }
void SpoutBridge::setSender(const std::string&) {}
bool SpoutBridge::receive(uint32_t, int&, int&, bool& resized) { resized = false; return false; }
std::string SpoutBridge::connectedName() const { return ""; }
bool SpoutBridge::connected() const { return false; }

SpoutSenderBridge::SpoutSenderBridge() = default;
SpoutSenderBridge::~SpoutSenderBridge() = default;
bool SpoutSenderBridge::available() { return false; }
void SpoutSenderBridge::setSenderName(const std::string&) {}
bool SpoutSenderBridge::send(uint32_t, int, int) { return false; }

#endif

} // namespace Fractal
