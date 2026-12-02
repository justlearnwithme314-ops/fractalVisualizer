// TextureManager.cpp - Texture creation, upload and caching

#include "core/TextureManager.h"
#include "core/GL.h"
#include "core/Platform.h"

#include <stb_image.h>
#include <filesystem>
#include <cstdio>

#include <iostream>
#include <vector>

namespace Fractal {

TextureManager& TextureManager::getInstance() {
    static TextureManager instance;
    return instance;
}

bool TextureManager::loadImageRGBA(const std::string& path, std::vector<uint8_t>& out, int& width, int& height) {
    std::string resolved = Platform::resolvePath(path);
    FILE* f = nullptr;
#ifdef _WIN32
    std::wstring w = std::filesystem::u8path(resolved).wstring();
    _wfopen_s(&f, w.c_str(), L"rb");
#else
    f = fopen(resolved.c_str(), "rb");
#endif
    if (!f) return false;
    int comp = 0;
    stbi_set_flip_vertically_on_load(1);
    unsigned char* data = stbi_load_from_file(f, &width, &height, &comp, 4);
    fclose(f);
    if (!data) {
        std::cerr << "[TextureManager] Cannot decode " << path << ": " << stbi_failure_reason() << std::endl;
        return false;
    }
    out.assign(data, data + size_t(width) * height * 4);
    stbi_image_free(data);
    return true;
}

uint32_t TextureManager::loadTexture(const std::string& path, int* width, int* height) {
    auto it = m_textureCache.find(path);
    if (it == m_textureCache.end()) {
        std::vector<uint8_t> pixels;
        int w = 0, h = 0;
        if (!loadImageRGBA(path, pixels, w, h)) {
            std::cerr << "[TextureManager] Failed to load image: " << path << std::endl;
            return 0;
        }
        uint32_t id = createTexture(w, h, pixels.data(), true);
        it = m_textureCache.emplace(path, Cached{id, w, h}).first;
    }
    if (width) *width = it->second.w;
    if (height) *height = it->second.h;
    return it->second.id;
}

void TextureManager::unloadTexture(const std::string& path) {
    auto it = m_textureCache.find(path);
    if (it == m_textureCache.end()) return;
    uint32_t id = it->second.id;
    m_textureCache.erase(it);
    deleteTexture(id);
}

static void setDefaultParams() {
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

uint32_t TextureManager::createTexture(int width, int height, const uint8_t* data, bool rgba) {
    GLuint texID = 0;
    glGenTextures(1, &texID);
    glBindTexture(GL_TEXTURE_2D, texID);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, rgba ? GL_RGBA8 : GL_RGB8, width, height, 0,
                 rgba ? GL_RGBA : GL_RGB, GL_UNSIGNED_BYTE, data);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    setDefaultParams();
    glBindTexture(GL_TEXTURE_2D, 0);
    m_ownedTextures[texID] = true;
    return texID;
}

void TextureManager::updateTexture(uint32_t textureID, int width, int height,
                                   const uint8_t* data, bool rgba) {
    if (!textureID || !data) return;
    glBindTexture(GL_TEXTURE_2D, textureID);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height,
                    rgba ? GL_RGBA : GL_RGB, GL_UNSIGNED_BYTE, data);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glBindTexture(GL_TEXTURE_2D, 0);
}

uint32_t TextureManager::createAudioTexture(int width) {
    GLuint texID = 0;
    glGenTextures(1, &texID);
    glBindTexture(GL_TEXTURE_2D, texID);
    std::vector<float> zeros(static_cast<size_t>(width), 0.0f);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, width, 1, 0, GL_RED, GL_FLOAT, zeros.data());
    setDefaultParams();
    glBindTexture(GL_TEXTURE_2D, 0);
    m_ownedTextures[texID] = true;
    return texID;
}

void TextureManager::updateAudioTexture(uint32_t textureID, int width, const float* data) {
    if (!textureID || !data) return;
    glBindTexture(GL_TEXTURE_2D, textureID);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, 1, GL_RED, GL_FLOAT, data);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void TextureManager::deleteTexture(uint32_t textureID) {
    if (!textureID) return;
    GLuint id = textureID;
    glDeleteTextures(1, &id);
    m_ownedTextures.erase(textureID);
    for (auto it = m_textureCache.begin(); it != m_textureCache.end(); ++it) {
        if (it->second.id == textureID) {
            m_textureCache.erase(it);
            break;
        }
    }
}

void TextureManager::releaseAll() {
    for (auto& pair : m_ownedTextures) {
        GLuint id = pair.first;
        glDeleteTextures(1, &id);
    }
    m_ownedTextures.clear();
    m_textureCache.clear();
}

} // namespace Fractal
