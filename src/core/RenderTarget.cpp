// RenderTarget.cpp - FBO wrapper for offscreen rendering

#include "core/RenderTarget.h"
#include "core/GL.h"

#include <iostream>

namespace Fractal {

RenderTarget::RenderTarget() = default;

RenderTarget::~RenderTarget() {
    destroy();
}

bool RenderTarget::create(int width, int height, bool floatPrecision, bool withDepth) {
    destroy();

    if (width <= 0 || height <= 0) return false;

    m_width = width;
    m_height = height;
    m_floatPrecision = floatPrecision;

    glGenTextures(1, &m_textureID);
    glBindTexture(GL_TEXTURE_2D, m_textureID);
    glTexImage2D(GL_TEXTURE_2D, 0, floatPrecision ? GL_RGBA32F : GL_RGBA8, width, height, 0,
                 GL_RGBA, floatPrecision ? GL_FLOAT : GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);

    glGenFramebuffers(1, &m_fboID);
    glBindFramebuffer(GL_FRAMEBUFFER, m_fboID);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_textureID, 0);
    if (withDepth) {
        glGenRenderbuffers(1, &m_depthRBO);
        glBindRenderbuffer(GL_RENDERBUFFER, m_depthRBO);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
        glBindRenderbuffer(GL_RENDERBUFFER, 0);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, m_depthRBO);
    }

    GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        std::cerr << "[RenderTarget] Framebuffer incomplete: 0x" << std::hex << status << std::dec << std::endl;
        destroy();
        return false;
    }

    clear();
    return true;
}

void RenderTarget::destroy() {
    if (m_fboID) {
        glDeleteFramebuffers(1, &m_fboID);
        m_fboID = 0;
    }
    if (m_textureID) {
        glDeleteTextures(1, &m_textureID);
        m_textureID = 0;
    }
    if (m_depthRBO) {
        glDeleteRenderbuffers(1, &m_depthRBO);
        m_depthRBO = 0;
    }
}

void RenderTarget::bind() const {
    if (m_fboID) {
        glBindFramebuffer(GL_FRAMEBUFFER, m_fboID);
        glViewport(0, 0, m_width, m_height);
    }
}

void RenderTarget::unbind() {
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void RenderTarget::clear(float r, float g, float b, float a) {
    if (!m_fboID) return;
    bind();
    glClearColor(r, g, b, a);
    glClear(GL_COLOR_BUFFER_BIT | (m_depthRBO ? GL_DEPTH_BUFFER_BIT : 0));
    unbind();
}

void RenderTarget::bindTexture(int unit) const {
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, m_textureID);
}

void RenderTarget::blitFrom(const RenderTarget* source) {
    if (!source || !source->m_fboID || !m_fboID) return;

    glBindFramebuffer(GL_READ_FRAMEBUFFER, source->m_fboID);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, m_fboID);
    glBlitFramebuffer(0, 0, source->m_width, source->m_height,
                      0, 0, m_width, m_height,
                      GL_COLOR_BUFFER_BIT, GL_LINEAR);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

} // namespace Fractal
