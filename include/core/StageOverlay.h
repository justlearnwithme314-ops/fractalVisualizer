// StageOverlay.h - Branded logo and text banner overlay composited onto render targets

#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <nlohmann/json_fwd.hpp>

namespace Fractal {

class Renderer;
class RenderTarget;

struct StageOverlayConfig {
    bool enabled = false;
    float masterOpacity = 1.0f;

    // Logo overlay
    std::string logoPath;
    int logoCorner = 0;         // 0=Top-Left, 1=Top-Right, 2=Bottom-Left, 3=Bottom-Right, 4=Center
    float logoScale = 0.16f;    // fraction of target height
    float logoOpacity = 0.9f;
    float marginPx = 24.0f;

    // Text banner overlay
    bool showBanner = false;
    std::string bannerTitle = "LIVE VISUALS";
    std::string bannerSubtitle;
    int bannerPosition = 0;     // 0=Bottom, 1=Top, 2=Center
    float bannerFontSize = 42.0f;
    float bannerOpacity = 0.95f;
    float bannerBgAlpha = 0.55f;
    float bannerColor[4] = {1.0f, 1.0f, 1.0f, 1.0f};
};

class StageOverlay {
public:
    StageOverlay() = default;
    ~StageOverlay();

    StageOverlay(const StageOverlay&) = delete;
    StageOverlay& operator=(const StageOverlay&) = delete;

    StageOverlayConfig& config() { return m_cfg; }
    const StageOverlayConfig& config() const { return m_cfg; }

    void renderOntoTarget(Renderer* renderer, RenderTarget* target, float dt);
    void shutdown();

    nlohmann::json toJSON() const;
    void fromJSON(const nlohmann::json& j);

private:
    void ensureLogoLoaded();
    void ensureWhiteTexture();
    void ensureBannerTexture();
    bool ensureFontLoaded();
    void rasterizeWithStb(const std::string& title, const std::string& subtitle, float fontSize);
    void rasterizeFallback5x7(const std::string& title, const std::string& subtitle, float fontSize);

    StageOverlayConfig m_cfg;

    // Cached logo texture (managed by TextureManager)
    std::string m_cachedLogoPath;
    uint32_t m_logoTex = 0;
    int m_logoW = 0;
    int m_logoH = 0;

    // 1x1 white pixel texture for backdrop quads
    uint32_t m_whiteTex = 0;

    // Cached rasterized banner texture
    uint32_t m_bannerTex = 0;
    int m_bannerW = 0;
    int m_bannerH = 0;
    std::string m_bannerCacheKey;

    // Cached TrueType font data for stb_truetype
    bool m_fontAttempted = false;
    std::vector<unsigned char> m_fontData;
    void* m_fontInfo = nullptr; // stbtt_fontinfo*
};

} // namespace Fractal
