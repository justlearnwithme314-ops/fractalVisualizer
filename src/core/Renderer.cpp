// Renderer.cpp - OpenGL rendering engine

#include "core/Renderer.h"
#include "core/GL.h"
#include "core/RenderTarget.h"
#include "core/ShaderProgram.h"
#include "core/Scene.h"
#include "modules/Module.h"

#include <iostream>
#include <fstream>
#include <vector>
#include <stb_image_write.h>

namespace Fractal {

static const char* s_blitVert = R"(#version 330 core
layout(location = 0) in vec2 position;
layout(location = 1) in vec2 texCoord;
uniform int flipY;
uniform int flipX;
uniform vec4 uvRect;
out vec2 vUV;
void main() {
    vUV = flipY == 1 ? vec2(texCoord.x, 1.0 - texCoord.y) : texCoord;
    if (flipX == 1) vUV.x = 1.0 - vUV.x;
    vUV = mix(uvRect.xy, uvRect.zw, vUV);
    gl_Position = vec4(position, 0.0, 1.0);
}
)";

static const char* s_blitFrag = R"(#version 330 core
uniform sampler2D tex;
uniform int keepAlpha;
uniform float opacity;
uniform vec4 tint;
uniform int deinterlace;
in vec2 vUV;
out vec4 fragColor;
void main() {
    vec4 c = texture(tex, vUV);
    if (deinterlace == 1) {
        float dy = 1.0 / float(textureSize(tex, 0).y);
        c = 0.5 * c + 0.25 * (texture(tex, vUV + vec2(0.0, dy)) + texture(tex, vUV - vec2(0.0, dy)));
    }
    c *= tint;
    fragColor = keepAlpha == 1 ? c * vec4(1.0, 1.0, 1.0, opacity) : vec4(c.rgb, 1.0);
}
)";

Renderer::Renderer() = default;

Renderer::~Renderer() {
    shutdown();
}

bool Renderer::initialize() {
    std::cout << "[Renderer] Initializing OpenGL..." << std::endl;

    glewExperimental = GL_TRUE;
    GLenum err = glewInit();
    // GLEW can report GLEW_ERROR_NO_GLX_DISPLAY on Wayland even though it works
    if (err != GLEW_OK && glGenVertexArrays == nullptr) {
        std::cerr << "[Renderer] glewInit failed: " << glewGetErrorString(err) << std::endl;
        return false;
    }
    while (glGetError() != GL_NO_ERROR) {}   // glewInit may leave a benign error

    auto str = [](GLenum e) {
        const GLubyte* s = glGetString(e);
        return s ? std::string(reinterpret_cast<const char*>(s)) : std::string("?");
    };
    m_glVersion = str(GL_VERSION);
    m_glRenderer = str(GL_RENDERER);
    std::cout << "[Renderer] GL Vendor:   " << str(GL_VENDOR) << std::endl;
    std::cout << "[Renderer] GL Renderer: " << m_glRenderer << std::endl;
    std::cout << "[Renderer] GL Version:  " << m_glVersion << std::endl;

    if (!GLEW_VERSION_3_3) {
        std::cerr << "[Renderer] OpenGL 3.3 is required" << std::endl;
        return false;
    }

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);

    createFullscreenQuad();

    m_blitShader = std::make_unique<ShaderProgram>();
    if (!m_blitShader->compileFromSource(s_blitVert, s_blitFrag)) {
        std::cerr << "[Renderer] Failed to compile blit shader" << std::endl;
        return false;
    }

    const uint8_t black[4] = {0, 0, 0, 255};
    glGenTextures(1, &m_blackTexture);
    glBindTexture(GL_TEXTURE_2D, m_blackTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, black);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D, 0);

    m_startTime = std::chrono::steady_clock::now();
    m_initialized = true;
    std::cout << "[Renderer] Initialized" << std::endl;
    return true;
}

void Renderer::shutdown() {
    if (!m_initialized) return;
    m_blitShader.reset();
    m_compositeShader.reset();
    m_finalTarget.reset();
    if (m_blackTexture) { glDeleteTextures(1, &m_blackTexture); m_blackTexture = 0; }
    if (m_depthRB) { glDeleteRenderbuffers(1, &m_depthRB); m_depthRB = 0; }
    if (m_quadVAO) { glDeleteVertexArrays(1, &m_quadVAO); m_quadVAO = 0; }
    if (m_quadVBO) { glDeleteBuffers(1, &m_quadVBO); m_quadVBO = 0; }
    m_initialized = false;
}

void Renderer::beginFrame() {
    auto now = std::chrono::steady_clock::now();
    m_currentTime = std::chrono::duration<float>(now - m_startTime).count();
    if (m_frameIndex > 0) {
        m_deltaTime = m_currentTime - m_lastFrameTime;
    }
    m_lastFrameTime = m_currentTime;

    m_stats.drawCalls = 0;
    m_fpsFrames++;
    float fpsElapsed = m_currentTime - m_lastFPSTime;
    if (fpsElapsed >= 0.5f) {
        m_stats.fps = m_fpsFrames / fpsElapsed;
        m_stats.frameTimeMs = 1000.0f * fpsElapsed / m_fpsFrames;
        m_fpsFrames = 0;
        m_lastFPSTime = m_currentTime;
    }
}

void Renderer::endFrame() {
    m_frameIndex++;
}

void Renderer::renderScene(Scene* scene, const AudioFrame& audio) {
    renderScene(scene, audio, nullptr);
}

void Renderer::renderScene(Scene* scene, const AudioFrame& audio,
                           const std::function<Scene*(const std::string&)>& findScene) {
    if (!scene || !scene->isEnabled()) return;
    RenderContext ctx;
    ctx.findScene = findScene;
    scene->render(this, audio, ctx);
    RenderTarget::unbind();
}

void Renderer::drawFullscreenQuad() {
    if (!m_quadVAO) return;
    glBindVertexArray(m_quadVAO);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glBindVertexArray(0);
    m_stats.drawCalls++;
}

void Renderer::drawTexture(uint32_t textureID, int x, int y, int width, int height, bool flipY,
                           bool keepAlpha, float opacity, bool flipX) {
    if (!textureID || !m_blitShader) return;
    glViewport(x, y, width, height);
    m_blitShader->bind();
    m_blitShader->setInt("flipY", flipY ? 1 : 0);
    m_blitShader->setInt("keepAlpha", keepAlpha ? 1 : 0);
    m_blitShader->setInt("flipX", flipX ? 1 : 0);
    m_blitShader->setVec4("tint", m_tint[0], m_tint[1], m_tint[2], m_tint[3]);
    m_blitShader->setVec4("uvRect", m_uv[0], m_uv[1], m_uv[2], m_uv[3]);
    m_blitShader->setInt("deinterlace", m_deinterlace ? 1 : 0);
    m_uv[0] = m_uv[1] = 0.0f; m_uv[2] = m_uv[3] = 1.0f;
    m_deinterlace = false;
    m_blitShader->setFloat("opacity", opacity);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, textureID);
    m_blitShader->setInt("tex", 0);
    drawFullscreenQuad();
    glBindTexture(GL_TEXTURE_2D, 0);
    m_blitShader->unbind();
}

void Renderer::drawTintedTexture(uint32_t textureID, int x, int y, int width, int height, const float tint[4]) {
    for (int i = 0; i < 4; i++) m_tint[i] = tint[i];
    drawTexture(textureID, x, y, width, height, false, true, 1.0f);
    for (int i = 0; i < 4; i++) m_tint[i] = 1.0f;
}

static const char* s_compositeFrag = R"(#version 330 core
uniform sampler2D uCurr;
uniform sampler2D uPrev;
uniform float uT;
uniform int uType;
uniform float uDimmer;
uniform int uBlackout;
uniform int uStrobe;
in vec2 vUV;
out vec4 fragColor;
void main() {
    if (uBlackout == 1) { fragColor = vec4(0.0, 0.0, 0.0, 1.0); return; }
    vec4 c = texture(uCurr, vUV);
    if (uT < 0.999) {
        vec4 p = texture(uPrev, vUV);
        if (uType == 1) {
            c = mix(p, c, uT);
        } else if (uType == 2) {
            c = clamp(p * (1.0 - uT) + c * uT + p * c * (1.0 - abs(2.0 * uT - 1.0)), 0.0, 1.0);
        } else if (uType == 3) {
            float edge = smoothstep(uT - 0.06, uT + 0.06, vUV.x);
            c = mix(c, p, edge);
        } else if (uType == 4) {
            vec2 z = (vUV - 0.5) * mix(1.0, 0.65, 1.0 - uT) + 0.5;
            c = mix(texture(uPrev, clamp(z, 0.0, 1.0)), c, uT);
        }
    }
    c.rgb *= uDimmer;
    if (uStrobe == 1) c.rgb = vec3(1.0);
    fragColor = vec4(clamp(c.rgb, 0.0, 1.0), 1.0);
}
)";

uint32_t Renderer::composeFinalOutput(uint32_t currTex, uint32_t prevTex, float transitionT, int transitionType,
                                      float dimmer, bool blackout, bool strobeFlash, int width, int height) {
    if (width <= 0 || height <= 0) return currTex;
    // Fast path: no transition, full dimmer, no blackout, no strobe
    if (transitionT >= 0.999f && dimmer >= 0.999f && !blackout && !strobeFlash && currTex != 0) {
        return currTex;
    }
    if (!m_compositeShader) {
        m_compositeShader = std::make_unique<ShaderProgram>();
        if (!m_compositeShader->compileFromSource(s_blitVert, s_compositeFrag)) return currTex;
    }
    if (!m_finalTarget || m_finalTarget->getWidth() != width || m_finalTarget->getHeight() != height) {
        m_finalTarget = std::make_unique<RenderTarget>();
        m_finalTarget->create(width, height);
    }
    m_finalTarget->bind();
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    m_compositeShader->bind();
    m_compositeShader->setInt("flipY", 0);
    m_compositeShader->setInt("flipX", 0);
    m_compositeShader->setVec4("uvRect", 0.0f, 0.0f, 1.0f, 1.0f);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, currTex ? currTex : m_blackTexture);
    m_compositeShader->setInt("uCurr", 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, prevTex ? prevTex : m_blackTexture);
    m_compositeShader->setInt("uPrev", 1);
    m_compositeShader->setFloat("uT", transitionT);
    m_compositeShader->setInt("uType", transitionType);
    m_compositeShader->setFloat("uDimmer", dimmer);
    m_compositeShader->setInt("uBlackout", blackout ? 1 : 0);
    m_compositeShader->setInt("uStrobe", strobeFlash ? 1 : 0);
    drawFullscreenQuad();
    m_compositeShader->unbind();
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, 0);
    RenderTarget::unbind();
    return m_finalTarget->getTextureID();
}

void Renderer::attachSharedDepth(int width, int height) {
    if (!m_depthRB || width != m_depthW || height != m_depthH) {
        if (!m_depthRB) glGenRenderbuffers(1, &m_depthRB);
        glBindRenderbuffer(GL_RENDERBUFFER, m_depthRB);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
        glBindRenderbuffer(GL_RENDERBUFFER, 0);
        m_depthW = width;
        m_depthH = height;
    }
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, m_depthRB);
    glClearDepth(1.0);
    glClear(GL_DEPTH_BUFFER_BIT);
}

void Renderer::detachDepth() {
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, 0);
}

void Renderer::setViewport(int x, int y, int width, int height) {
    glViewport(x, y, width, height);
    m_viewportWidth = width;
    m_viewportHeight = height;
}

void Renderer::clearScreen(float r, float g, float b) {
    RenderTarget::unbind();
    glClearColor(r, g, b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
}

void Renderer::createFullscreenQuad() {
    // Position (xy) + TexCoord (uv)
    const float quadVertices[] = {
        -1.0f, -1.0f,  0.0f, 0.0f,
         1.0f, -1.0f,  1.0f, 0.0f,
        -1.0f,  1.0f,  0.0f, 1.0f,
         1.0f,  1.0f,  1.0f, 1.0f,
    };

    glGenVertexArrays(1, &m_quadVAO);
    glGenBuffers(1, &m_quadVBO);
    glBindVertexArray(m_quadVAO);
    glBindBuffer(GL_ARRAY_BUFFER, m_quadVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quadVertices), quadVertices, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
    glBindVertexArray(0);
}

bool Renderer::saveScreenshot(const std::string& path, int width, int height) {
    if (width <= 0 || height <= 0) return false;
    const int rowSize = (width * 3 + 3) & ~3;
    std::vector<uint8_t> pixels(static_cast<size_t>(rowSize) * height);

    RenderTarget::unbind();
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, width, height, GL_BGR, GL_UNSIGNED_BYTE, pixels.data());

    std::ofstream f(path, std::ios::binary);
    if (!f) return false;
    const uint32_t dataSize = static_cast<uint32_t>(pixels.size());
    const uint32_t fileSize = 54 + dataSize;
    uint8_t header[54] = {'B', 'M'};
    auto put32 = [&](int off, uint32_t v) { for (int i = 0; i < 4; i++) header[off + i] = (v >> (8 * i)) & 0xFF; };
    put32(2, fileSize);
    put32(10, 54);
    put32(14, 40);
    put32(18, static_cast<uint32_t>(width));
    put32(22, static_cast<uint32_t>(height));   // positive = bottom-up, matches GL
    header[26] = 1;
    header[28] = 24;
    put32(34, dataSize);
    f.write(reinterpret_cast<const char*>(header), sizeof(header));
    f.write(reinterpret_cast<const char*>(pixels.data()), pixels.size());
    std::cout << "[Renderer] Screenshot saved: " << path << std::endl;
    return true;
}

bool Renderer::saveScreenshotPNG(const std::string& path, int width, int height) {
    if (width <= 0 || height <= 0) return false;
    std::vector<uint8_t> pixels(static_cast<size_t>(width) * height * 4);
    RenderTarget::unbind();
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    stbi_flip_vertically_on_write(1);
    int ok = stbi_write_png(path.c_str(), width, height, 4, pixels.data(), width * 4);
    stbi_flip_vertically_on_write(0);
    if (ok) std::cout << "[Renderer] PNG saved: " << path << std::endl;
    return ok != 0;
}

bool Renderer::saveTexturePNG(uint32_t textureID, int width, int height, const std::string& path) {
    if (!textureID || width <= 0 || height <= 0) return false;
    std::vector<uint8_t> pixels(static_cast<size_t>(width) * height * 4);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glBindTexture(GL_TEXTURE_2D, textureID);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    glBindTexture(GL_TEXTURE_2D, 0);
    stbi_flip_vertically_on_write(1);
    int ok = stbi_write_png(path.c_str(), width, height, 4, pixels.data(), width * 4);
    stbi_flip_vertically_on_write(0);
    if (ok) std::cout << "[Renderer] PNG snapshot saved: " << path << std::endl;
    return ok != 0;
}

} // namespace Fractal
