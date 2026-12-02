// RenderTarget.h - Framebuffer object wrapper for offscreen rendering

#pragma once

#include <cstdint>
#include <string>

namespace Fractal {

class RenderTarget {
public:
    RenderTarget();
    ~RenderTarget();

    RenderTarget(const RenderTarget&) = delete;
    RenderTarget& operator=(const RenderTarget&) = delete;

    bool create(int width, int height, bool floatingPoint = false, bool withDepth = false);
    void destroy();

    // Binds the FBO and sets the viewport to its size
    void bind() const;
    static void unbind();
    void clear(float r = 0.0f, float g = 0.0f, float b = 0.0f, float a = 0.0f);

    // Bind the color texture for sampling
    void bindTexture(int unit = 0) const;
    uint32_t getTextureID() const { return m_textureID; }

    int getWidth() const { return m_width; }
    int getHeight() const { return m_height; }
    bool isFloat() const { return m_floatPrecision; }
    bool hasDepth() const { return m_depthRBO != 0; }
    bool isValid() const { return m_fboID != 0; }

    // Copy contents from another render target (scaled if sizes differ)
    void blitFrom(const RenderTarget* source);

    void setLabel(const std::string& label) { m_label = label; }
    const std::string& getLabel() const { return m_label; }

private:
    uint32_t m_fboID = 0;
    uint32_t m_textureID = 0;
    uint32_t m_depthRBO = 0;
    int m_width = 0;
    int m_height = 0;
    bool m_floatPrecision = false;
    std::string m_label;
};

} // namespace Fractal
