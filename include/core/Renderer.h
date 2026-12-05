// Renderer.h - Core OpenGL rendering engine

#pragma once

#include <cstdint>
#include <string>
#include <memory>
#include <chrono>
#include <functional>

namespace Fractal {

class RenderTarget;
class ShaderProgram;
class Scene;
struct AudioFrame;

struct RenderStats {
    float fps = 0.0f;
    float frameTimeMs = 0.0f;
    int drawCalls = 0;
};

class Renderer {
public:
    Renderer();
    ~Renderer();

    // Requires a current GL context. Loads GL functions (GLEW).
    bool initialize();
    void shutdown();

    // Frame timing / stats
    void beginFrame();
    void endFrame();

    // Render all modules of a scene into their offscreen targets
    void renderScene(Scene* scene, const AudioFrame& audio);
    void renderScene(Scene* scene, const AudioFrame& audio,
                     const std::function<Scene*(const std::string&)>& findScene);

    // Draw a fullscreen quad with whatever shader is bound
    void drawFullscreenQuad();

    // Draw a texture into the given rect of the currently bound framebuffer.
    // flipY = true for textures stored top-row-first (video frames).
    // keepAlpha = copy alpha (else output is opaque); opacity multiplies alpha.
    void drawTexture(uint32_t textureID, int x, int y, int width, int height, bool flipY = false,
                     bool keepAlpha = false, float opacity = 1.0f, bool flipX = false);

    // One-shot options for the next drawTexture call: show only the source
    // region (u0,v0)-(u1,v1) and/or blend line pairs (deinterlace)
    void setNextBlitRegion(float u0, float v0, float u1, float v1) { m_uv[0] = u0; m_uv[1] = v0; m_uv[2] = u1; m_uv[3] = v1; }
    void setNextBlitDeinterlace(bool on) { m_deinterlace = on; }

    // Draw an alpha-preserving copy multiplied by an RGBA tint
    void drawTintedTexture(uint32_t textureID, int x, int y, int width, int height, const float tint[4]);

    // Composite scene transition (Cut/Crossfade/Additive/Wipe/Zoom) + master Dimmer/Blackout/Strobe
    // Returns the composed texture ID ready for screen/projector/recorder output.
    uint32_t composeFinalOutput(uint32_t currTex, uint32_t prevTex, float transitionT, int transitionType,
                                float dimmer, bool blackout, bool strobeFlash, int width, int height);
    RenderTarget* getFinalTarget() const { return m_finalTarget.get(); }

    // Attach a shared depth buffer (w x h) to the currently bound framebuffer
    // and clear it; detachDepth() removes it again. Used by DepthTest.
    void attachSharedDepth(int width, int height);
    void detachDepth();

    // Default framebuffer viewport
    void setViewport(int x, int y, int width, int height);
    void clearScreen(float r = 0.0f, float g = 0.0f, float b = 0.0f);

    // A 1x1 black texture, bound for unconnected image inputs
    uint32_t getBlackTexture() const { return m_blackTexture; }

    // Timing
    float getTime() const { return m_currentTime; }
    float getDeltaTime() const { return m_deltaTime; }
    int getFrameIndex() const { return m_frameIndex; }

    const RenderStats& getStats() const { return m_stats; }
    std::string getGLVersion() const { return m_glVersion; }
    std::string getGLRenderer() const { return m_glRenderer; }

    // Save the current default framebuffer to a 24-bit BMP
    bool saveScreenshot(const std::string& path, int width, int height);
    // Save the current default framebuffer or an offscreen GL texture to PNG
    bool saveScreenshotPNG(const std::string& path, int width, int height);
    bool saveTexturePNG(uint32_t textureID, int width, int height, const std::string& path);

private:
    void createFullscreenQuad();

    bool m_initialized = false;
    uint32_t m_quadVAO = 0;
    uint32_t m_quadVBO = 0;
    uint32_t m_blackTexture = 0;
    std::unique_ptr<ShaderProgram> m_blitShader;
    std::unique_ptr<ShaderProgram> m_compositeShader;
    std::unique_ptr<RenderTarget> m_finalTarget;
    float m_tint[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    float m_uv[4] = {0.0f, 0.0f, 1.0f, 1.0f};
    bool m_deinterlace = false;
    uint32_t m_depthRB = 0;
    int m_depthW = 0, m_depthH = 0;

    std::chrono::steady_clock::time_point m_startTime;
    float m_currentTime = 0.0f;
    float m_lastFrameTime = 0.0f;
    float m_deltaTime = 1.0f / 60.0f;
    int m_frameIndex = 0;

    int m_fpsFrames = 0;
    float m_lastFPSTime = 0.0f;
    int m_viewportWidth = 0;
    int m_viewportHeight = 0;

    RenderStats m_stats;
    std::string m_glVersion;
    std::string m_glRenderer;
};

} // namespace Fractal
