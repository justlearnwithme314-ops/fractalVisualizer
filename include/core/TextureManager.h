// TextureManager.h - Texture creation, upload and caching

#pragma once

#include <string>
#include <unordered_map>
#include <cstdint>
#include <vector>

namespace Fractal {

class TextureManager {
public:
    static TextureManager& getInstance();

    // Load an image file (png/jpg/bmp/tga/gif/psd/hdr) as a GL texture, cached by path.
    // Stored bottom-up like every other GL texture in the app. Returns 0 on failure.
    uint32_t loadTexture(const std::string& path, int* width = nullptr, int* height = nullptr);
    // Drop a cached texture so the next loadTexture() re-reads the file
    void unloadTexture(const std::string& path);
    // Load an image to RGBA8 memory (bottom-up). Returns false on failure.
    static bool loadImageRGBA(const std::string& path, std::vector<uint8_t>& out, int& width, int& height);

    // 8-bit RGB/RGBA texture. data may be null (allocates only).
    uint32_t createTexture(int width, int height, const uint8_t* data, bool rgba);
    void updateTexture(uint32_t textureID, int width, int height, const uint8_t* data, bool rgba);

    // width x 1 single-channel float texture (ISF audio / audioFFT inputs)
    uint32_t createAudioTexture(int width);
    void updateAudioTexture(uint32_t textureID, int width, const float* data);

    void deleteTexture(uint32_t textureID);

    // Release every texture the manager created (call before the GL context dies)
    void releaseAll();

private:
    TextureManager() = default;
    ~TextureManager() = default;

    struct Cached { uint32_t id; int w; int h; };
    std::unordered_map<std::string, Cached> m_textureCache;
    std::unordered_map<uint32_t, bool> m_ownedTextures;
};

} // namespace Fractal
