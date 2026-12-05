// StageOverlay.cpp - Branded logo and text banner overlay composited onto render targets

#include "core/StageOverlay.h"
#include "core/GL.h"
#include "core/Platform.h"
#include "core/Renderer.h"
#include "core/RenderTarget.h"
#include "core/TextureManager.h"
#include "modules/TextModules.h"

#include <stb_truetype.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace Fractal {

namespace {

// Compact 5x7 ASCII bitmap font (printable ASCII 32..126).
// Each glyph has 5 columns; bits 0..6 represent rows top-to-bottom.
static const uint8_t kFont5x7[95][5] = {
    {0x00, 0x00, 0x00, 0x00, 0x00}, // ' '
    {0x00, 0x00, 0x5F, 0x00, 0x00}, // '!'
    {0x00, 0x07, 0x00, 0x07, 0x00}, // '"'
    {0x14, 0x7F, 0x14, 0x7F, 0x14}, // '#'
    {0x24, 0x2A, 0x7F, 0x2A, 0x12}, // '$'
    {0x23, 0x13, 0x08, 0x64, 0x62}, // '%'
    {0x36, 0x49, 0x55, 0x22, 0x50}, // '&'
    {0x00, 0x05, 0x03, 0x00, 0x00}, // '''
    {0x00, 0x1C, 0x22, 0x41, 0x00}, // '('
    {0x00, 0x41, 0x22, 0x1C, 0x00}, // ')'
    {0x14, 0x08, 0x3E, 0x08, 0x14}, // '*'
    {0x08, 0x08, 0x3E, 0x08, 0x08}, // '+'
    {0x00, 0x50, 0x30, 0x00, 0x00}, // ','
    {0x08, 0x08, 0x08, 0x08, 0x08}, // '-'
    {0x00, 0x60, 0x60, 0x00, 0x00}, // '.'
    {0x20, 0x10, 0x08, 0x04, 0x02}, // '/'
    {0x3E, 0x51, 0x49, 0x45, 0x3E}, // '0'
    {0x00, 0x42, 0x7F, 0x40, 0x00}, // '1'
    {0x42, 0x61, 0x51, 0x49, 0x46}, // '2'
    {0x21, 0x41, 0x45, 0x4B, 0x31}, // '3'
    {0x18, 0x14, 0x12, 0x7F, 0x10}, // '4'
    {0x27, 0x45, 0x45, 0x45, 0x39}, // '5'
    {0x3C, 0x4A, 0x49, 0x49, 0x30}, // '6'
    {0x01, 0x71, 0x09, 0x05, 0x03}, // '7'
    {0x36, 0x49, 0x49, 0x49, 0x36}, // '8'
    {0x06, 0x49, 0x49, 0x29, 0x1E}, // '9'
    {0x00, 0x36, 0x36, 0x00, 0x00}, // ':'
    {0x00, 0x56, 0x36, 0x00, 0x00}, // ';'
    {0x08, 0x14, 0x22, 0x41, 0x00}, // '<'
    {0x14, 0x14, 0x14, 0x14, 0x14}, // '='
    {0x00, 0x41, 0x22, 0x14, 0x08}, // '>'
    {0x02, 0x01, 0x51, 0x09, 0x06}, // '?'
    {0x32, 0x49, 0x79, 0x41, 0x3E}, // '@'
    {0x7E, 0x11, 0x11, 0x11, 0x7E}, // 'A'
    {0x7F, 0x49, 0x49, 0x49, 0x36}, // 'B'
    {0x3E, 0x41, 0x41, 0x41, 0x22}, // 'C'
    {0x7F, 0x41, 0x41, 0x22, 0x1C}, // 'D'
    {0x7F, 0x49, 0x49, 0x49, 0x41}, // 'E'
    {0x7F, 0x09, 0x09, 0x09, 0x01}, // 'F'
    {0x3E, 0x41, 0x49, 0x49, 0x7A}, // 'G'
    {0x7F, 0x08, 0x08, 0x08, 0x7F}, // 'H'
    {0x00, 0x41, 0x7F, 0x41, 0x00}, // 'I'
    {0x20, 0x40, 0x41, 0x3F, 0x01}, // 'J'
    {0x7F, 0x08, 0x14, 0x22, 0x41}, // 'K'
    {0x7F, 0x40, 0x40, 0x40, 0x40}, // 'L'
    {0x7F, 0x02, 0x0C, 0x02, 0x7F}, // 'M'
    {0x7F, 0x04, 0x08, 0x10, 0x7F}, // 'N'
    {0x3E, 0x41, 0x41, 0x41, 0x3E}, // 'O'
    {0x7F, 0x09, 0x09, 0x09, 0x06}, // 'P'
    {0x3E, 0x41, 0x51, 0x21, 0x5E}, // 'Q'
    {0x7F, 0x09, 0x19, 0x29, 0x46}, // 'R'
    {0x46, 0x49, 0x49, 0x49, 0x31}, // 'S'
    {0x01, 0x01, 0x7F, 0x01, 0x01}, // 'T'
    {0x3F, 0x40, 0x40, 0x40, 0x3F}, // 'U'
    {0x1F, 0x20, 0x40, 0x20, 0x1F}, // 'V'
    {0x3F, 0x40, 0x38, 0x40, 0x3F}, // 'W'
    {0x63, 0x14, 0x08, 0x14, 0x63}, // 'X'
    {0x07, 0x08, 0x70, 0x08, 0x07}, // 'Y'
    {0x61, 0x51, 0x49, 0x45, 0x43}, // 'Z'
    {0x00, 0x7F, 0x41, 0x41, 0x00}, // '['
    {0x02, 0x04, 0x08, 0x10, 0x20}, // '\'
    {0x00, 0x41, 0x41, 0x7F, 0x00}, // ']'
    {0x04, 0x02, 0x01, 0x02, 0x04}, // '^'
    {0x40, 0x40, 0x40, 0x40, 0x40}, // '_'
    {0x00, 0x01, 0x02, 0x04, 0x00}, // '`'
    {0x20, 0x54, 0x54, 0x54, 0x78}, // 'a'
    {0x7F, 0x48, 0x44, 0x44, 0x38}, // 'b'
    {0x38, 0x44, 0x44, 0x44, 0x20}, // 'c'
    {0x38, 0x44, 0x44, 0x48, 0x7F}, // 'd'
    {0x38, 0x54, 0x54, 0x54, 0x18}, // 'e'
    {0x08, 0x7E, 0x09, 0x01, 0x02}, // 'f'
    {0x0C, 0x52, 0x52, 0x52, 0x3E}, // 'g'
    {0x7F, 0x08, 0x04, 0x04, 0x78}, // 'h'
    {0x00, 0x44, 0x7D, 0x40, 0x00}, // 'i'
    {0x20, 0x40, 0x44, 0x3D, 0x00}, // 'j'
    {0x7F, 0x10, 0x28, 0x44, 0x00}, // 'k'
    {0x00, 0x41, 0x7F, 0x40, 0x00}, // 'l'
    {0x7C, 0x04, 0x18, 0x04, 0x78}, // 'm'
    {0x7C, 0x08, 0x04, 0x04, 0x78}, // 'n'
    {0x38, 0x44, 0x44, 0x44, 0x38}, // 'o'
    {0x7C, 0x14, 0x14, 0x14, 0x08}, // 'p'
    {0x08, 0x14, 0x14, 0x18, 0x7C}, // 'q'
    {0x7C, 0x08, 0x04, 0x04, 0x08}, // 'r'
    {0x48, 0x54, 0x54, 0x54, 0x20}, // 's'
    {0x04, 0x3F, 0x44, 0x40, 0x20}, // 't'
    {0x3C, 0x40, 0x40, 0x20, 0x7C}, // 'u'
    {0x1C, 0x20, 0x40, 0x20, 0x1C}, // 'v'
    {0x3C, 0x40, 0x30, 0x40, 0x3C}, // 'w'
    {0x44, 0x28, 0x10, 0x28, 0x44}, // 'x'
    {0x0C, 0x50, 0x50, 0x50, 0x3C}, // 'y'
    {0x44, 0x64, 0x54, 0x4C, 0x44}, // 'z'
    {0x00, 0x08, 0x36, 0x41, 0x00}, // '{'
    {0x00, 0x00, 0x7F, 0x00, 0x00}, // '|'
    {0x00, 0x41, 0x36, 0x08, 0x00}, // '}'
    {0x10, 0x08, 0x08, 0x10, 0x08}, // '~'
};

std::vector<uint32_t> decodeUtf8(const std::string& s) {
    std::vector<uint32_t> out;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        uint32_t cp = c;
        int extra = 0;
        if (c >= 0xF0) { cp = c & 0x07; extra = 3; }
        else if (c >= 0xE0) { cp = c & 0x0F; extra = 2; }
        else if (c >= 0xC0) { cp = c & 0x1F; extra = 1; }
        i++;
        for (int k = 0; k < extra && i < s.size(); k++, i++) {
            cp = (cp << 6) | (static_cast<unsigned char>(s[i]) & 0x3F);
        }
        out.push_back(cp);
    }
    return out;
}

std::string pickOverlayFontPath() {
    const auto& fonts = installedFonts();
    if (fonts.empty()) return {};

    static const char* kPreferredFamilies[] = {
        "Segoe UI", "Arial", "Verdana", "Tahoma", "DejaVu Sans", "Liberation Sans", "Helvetica"
    };
    for (const char* fam : kPreferredFamilies) {
        std::string fallbackPath;
        for (const auto& f : fonts) {
            if (f.family != fam) continue;
            if (f.style == "Bold" || f.style == "SemiBold") return f.path;
            if (f.style == "Regular" || fallbackPath.empty()) fallbackPath = f.path;
        }
        if (!fallbackPath.empty()) return fallbackPath;
    }
    return fonts.front().path;
}

} // namespace

StageOverlay::~StageOverlay() {
    delete static_cast<stbtt_fontinfo*>(m_fontInfo);
    m_fontInfo = nullptr;
}

void StageOverlay::shutdown() {
    auto& tm = TextureManager::getInstance();
    if (m_whiteTex) {
        tm.deleteTexture(m_whiteTex);
        m_whiteTex = 0;
    }
    if (m_bannerTex) {
        tm.deleteTexture(m_bannerTex);
        m_bannerTex = 0;
    }
    m_bannerW = 0;
    m_bannerH = 0;
    m_bannerCacheKey.clear();

    // m_logoTex is cached/owned by TextureManager
    m_logoTex = 0;
    m_logoW = 0;
    m_logoH = 0;
    m_cachedLogoPath.clear();

    delete static_cast<stbtt_fontinfo*>(m_fontInfo);
    m_fontInfo = nullptr;
    m_fontData.clear();
    m_fontAttempted = false;
}

void StageOverlay::ensureWhiteTexture() {
    if (m_whiteTex) return;
    const uint8_t white[4] = {255, 255, 255, 255};
    m_whiteTex = TextureManager::getInstance().createTexture(1, 1, white, true);
}

void StageOverlay::ensureLogoLoaded() {
    if (m_cfg.logoPath == m_cachedLogoPath) return;
    m_cachedLogoPath = m_cfg.logoPath;
    m_logoTex = 0;
    m_logoW = 0;
    m_logoH = 0;
    if (m_cfg.logoPath.empty()) return;

    const std::string resolved = Platform::resolvePath(m_cfg.logoPath);
    m_logoTex = TextureManager::getInstance().loadTexture(resolved, &m_logoW, &m_logoH);
}

bool StageOverlay::ensureFontLoaded() {
    if (m_fontInfo) return true;
    if (m_fontAttempted) return false;
    m_fontAttempted = true;

    const std::string fontPath = pickOverlayFontPath();
    if (fontPath.empty()) return false;

    std::ifstream f(fs::u8path(fontPath), std::ios::binary);
    if (!f) return false;

    m_fontData.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    if (m_fontData.empty()) return false;

    auto* info = new stbtt_fontinfo;
    int offset = stbtt_GetFontOffsetForIndex(m_fontData.data(), 0);
    if (offset < 0 || !stbtt_InitFont(info, m_fontData.data(), offset)) {
        delete info;
        m_fontData.clear();
        return false;
    }
    m_fontInfo = info;
    return true;
}

void StageOverlay::rasterizeWithStb(const std::string& title, const std::string& subtitle, float fontSize) {
    auto* info = static_cast<stbtt_fontinfo*>(m_fontInfo);
    if (!info) return;

    struct LineSpec {
        std::vector<uint32_t> cps;
        float scale = 1.0f;
        float width = 0.0f;
        float ascent = 0.0f;
        float lineH = 0.0f;
    };

    int asc = 0, desc = 0, gap = 0;
    stbtt_GetFontVMetrics(info, &asc, &desc, &gap);

    std::vector<LineSpec> lines;
    auto pushLine = [&](const std::string& text, float px) {
        if (text.empty()) return;
        LineSpec ln;
        ln.cps = decodeUtf8(text);
        ln.scale = stbtt_ScaleForPixelHeight(info, px);
        ln.ascent = asc * ln.scale;
        ln.lineH = (asc - desc + std::max(0, gap)) * ln.scale;
        for (size_t i = 0; i < ln.cps.size(); ++i) {
            int adv = 0, lsb = 0;
            stbtt_GetCodepointHMetrics(info, int(ln.cps[i]), &adv, &lsb);
            ln.width += adv * ln.scale;
            if (i + 1 < ln.cps.size()) {
                ln.width += stbtt_GetCodepointKernAdvance(info, int(ln.cps[i]), int(ln.cps[i + 1])) * ln.scale;
            }
        }
        lines.push_back(std::move(ln));
    };

    pushLine(title, fontSize);
    pushLine(subtitle, std::max(10.0f, fontSize * 0.52f));
    if (lines.empty()) return;

    float maxW = 1.0f;
    float totalH = 0.0f;
    for (size_t i = 0; i < lines.size(); ++i) {
        maxW = std::max(maxW, lines[i].width);
        totalH += lines[i].lineH;
        if (i + 1 < lines.size()) totalH += fontSize * 0.12f;
    }

    const int pad = 6;
    const int W = std::min(4096, std::max(8, int(std::ceil(maxW)) + pad * 2));
    const int H = std::min(2048, std::max(8, int(std::ceil(totalH)) + pad * 2));
    std::vector<uint8_t> alpha(size_t(W) * H, 0);

    float curY = float(pad);
    for (size_t li = 0; li < lines.size(); ++li) {
        const auto& ln = lines[li];
        float x = float(pad) + (maxW - ln.width) * 0.5f;
        const float baseline = curY + ln.ascent;
        for (size_t i = 0; i < ln.cps.size(); ++i) {
            int adv = 0, lsb = 0;
            stbtt_GetCodepointHMetrics(info, int(ln.cps[i]), &adv, &lsb);
            int bx0 = 0, by0 = 0, bx1 = 0, by1 = 0;
            float fx = x - std::floor(x);
            stbtt_GetCodepointBitmapBoxSubpixel(info, int(ln.cps[i]), ln.scale, ln.scale, fx, 0.0f, &bx0, &by0, &bx1, &by1);
            const int gx = int(std::floor(x)) + bx0;
            const int gy = int(std::floor(baseline)) + by0;
            const int gw = bx1 - bx0;
            const int gh = by1 - by0;
            if (gw > 0 && gh > 0) {
                std::vector<uint8_t> glyph(size_t(gw) * gh, 0);
                stbtt_MakeCodepointBitmapSubpixel(info, glyph.data(), gw, gh, gw, ln.scale, ln.scale, fx, 0.0f, int(ln.cps[i]));
                for (int yy = 0; yy < gh; ++yy) {
                    const int dy = gy + yy;
                    if (dy < 0 || dy >= H) continue;
                    for (int xx = 0; xx < gw; ++xx) {
                        const int dx = gx + xx;
                        if (dx < 0 || dx >= W) continue;
                        uint8_t& dst = alpha[size_t(dy) * W + dx];
                        dst = std::max(dst, glyph[size_t(yy) * gw + xx]);
                    }
                }
            }
            x += adv * ln.scale;
            if (i + 1 < ln.cps.size()) {
                x += stbtt_GetCodepointKernAdvance(info, int(ln.cps[i]), int(ln.cps[i + 1])) * ln.scale;
            }
        }
        curY += ln.lineH + fontSize * 0.12f;
    }

    // Upload bottom-up so Renderer::drawTintedTexture(..., flipY=false) displays upright
    std::vector<uint8_t> rgba(size_t(W) * H * 4);
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            const uint8_t a = alpha[size_t(H - 1 - y) * W + x];
            uint8_t* p = &rgba[(size_t(y) * W + x) * 4];
            p[0] = p[1] = p[2] = 255;
            p[3] = a;
        }
    }

    m_bannerTex = TextureManager::getInstance().createTexture(W, H, rgba.data(), true);
    m_bannerW = W;
    m_bannerH = H;
}

void StageOverlay::rasterizeFallback5x7(const std::string& title, const std::string& subtitle, float fontSize) {
    struct Line5x7 {
        std::string text;
        int cellScale = 1;
        int widthPx = 0;
        int heightPx = 0;
    };

    std::vector<Line5x7> lines;
    auto addLine = [&](const std::string& text, float px) {
        if (text.empty()) return;
        Line5x7 ln;
        ln.text = text;
        ln.cellScale = std::max(1, int(std::lround(px / 7.0f)));
        ln.widthPx = int(text.size()) * 6 * ln.cellScale - ln.cellScale;
        ln.heightPx = 7 * ln.cellScale;
        lines.push_back(std::move(ln));
    };

    addLine(title, fontSize);
    addLine(subtitle, std::max(10.0f, fontSize * 0.52f));
    if (lines.empty()) return;

    int maxW = 1;
    int totalH = 0;
    const int lineGap = std::max(4, int(std::lround(fontSize * 0.18f)));
    for (size_t i = 0; i < lines.size(); ++i) {
        maxW = std::max(maxW, lines[i].widthPx);
        totalH += lines[i].heightPx;
        if (i + 1 < lines.size()) totalH += lineGap;
    }

    const int pad = 6;
    const int W = std::min(4096, maxW + pad * 2);
    const int H = std::min(2048, totalH + pad * 2);
    std::vector<uint8_t> alpha(size_t(W) * H, 0);

    int curY = pad;
    for (const auto& ln : lines) {
        const int x0 = pad + (maxW - ln.widthPx) / 2;
        for (size_t ci = 0; ci < ln.text.size(); ++ci) {
            unsigned char ch = static_cast<unsigned char>(ln.text[ci]);
            if (ch < 32 || ch > 126) ch = '?';
            const uint8_t* glyph = kFont5x7[ch - 32];
            const int gx = x0 + int(ci) * 6 * ln.cellScale;
            for (int col = 0; col < 5; ++col) {
                const uint8_t bits = glyph[col];
                for (int row = 0; row < 7; ++row) {
                    if ((bits & (1u << row)) == 0) continue;
                    for (int sy = 0; sy < ln.cellScale; ++sy) {
                        const int py = curY + row * ln.cellScale + sy;
                        if (py < 0 || py >= H) continue;
                        for (int sx = 0; sx < ln.cellScale; ++sx) {
                            const int px = gx + col * ln.cellScale + sx;
                            if (px >= 0 && px < W) {
                                alpha[size_t(py) * W + px] = 255;
                            }
                        }
                    }
                }
            }
        }
        curY += ln.heightPx + lineGap;
    }

    std::vector<uint8_t> rgba(size_t(W) * H * 4);
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            const uint8_t a = alpha[size_t(H - 1 - y) * W + x];
            uint8_t* p = &rgba[(size_t(y) * W + x) * 4];
            p[0] = p[1] = p[2] = 255;
            p[3] = a;
        }
    }

    m_bannerTex = TextureManager::getInstance().createTexture(W, H, rgba.data(), true);
    m_bannerW = W;
    m_bannerH = H;
}

void StageOverlay::ensureBannerTexture() {
    if (!m_cfg.showBanner || (m_cfg.bannerTitle.empty() && m_cfg.bannerSubtitle.empty())) {
        return;
    }

    const float clampedFontSize = std::clamp(m_cfg.bannerFontSize, 8.0f, 240.0f);
    const std::string key = m_cfg.bannerTitle + "\n" + m_cfg.bannerSubtitle + "|" +
                            std::to_string(int(std::lround(clampedFontSize)));
    if (key == m_bannerCacheKey && m_bannerTex != 0) return;

    m_bannerCacheKey = key;
    if (m_bannerTex) {
        TextureManager::getInstance().deleteTexture(m_bannerTex);
        m_bannerTex = 0;
    }
    m_bannerW = 0;
    m_bannerH = 0;

    if (ensureFontLoaded()) {
        rasterizeWithStb(m_cfg.bannerTitle, m_cfg.bannerSubtitle, clampedFontSize);
    } else {
        rasterizeFallback5x7(m_cfg.bannerTitle, m_cfg.bannerSubtitle, clampedFontSize);
    }
}

void StageOverlay::renderOntoTarget(Renderer* renderer, RenderTarget* target, float dt) {
    (void)dt;
    if (!renderer || !target || !target->isValid()) return;
    if (!m_cfg.enabled) return;

    const float masterOp = std::clamp(m_cfg.masterOpacity, 0.0f, 1.0f);
    if (masterOp <= 0.001f) return;

    const int W = target->getWidth();
    const int H = target->getHeight();
    if (W <= 0 || H <= 0) return;

    ensureLogoLoaded();
    ensureBannerTexture();

    const bool drawBanner = m_cfg.showBanner && m_bannerTex != 0 && m_bannerW > 0 && m_bannerH > 0 &&
                            m_cfg.bannerOpacity > 0.001f;
    const bool drawLogo = m_logoTex != 0 && m_logoW > 0 && m_logoH > 0 && m_cfg.logoOpacity > 0.001f;
    if (!drawBanner && !drawLogo) return;

    if (drawBanner && m_cfg.bannerBgAlpha > 0.001f) {
        ensureWhiteTexture();
    }

    target->bind();
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

    const int margin = std::max(0, int(std::lround(m_cfg.marginPx)));

    // 1. Text Banner (backdrop + text)
    if (drawBanner) {
        const float bannerAlpha = std::clamp(m_cfg.bannerOpacity * masterOp, 0.0f, 1.0f);
        const int padX = std::max(16, int(std::lround(m_cfg.bannerFontSize * 0.45f)));
        const int padY = std::max(8, int(std::lround(m_cfg.bannerFontSize * 0.22f)));

        int drawTextW = m_bannerW;
        int drawTextH = m_bannerH;
        const int maxBoxW = std::max(32, W - 2 * margin);
        if (drawTextW + padX * 2 > maxBoxW) {
            const float availTextW = float(std::max(16, maxBoxW - padX * 2));
            const float s = availTextW / float(drawTextW);
            drawTextW = std::max(1, int(std::lround(drawTextW * s)));
            drawTextH = std::max(1, int(std::lround(drawTextH * s)));
        }

        const int boxW = drawTextW + padX * 2;
        const int boxH = drawTextH + padY * 2;
        const int boxX = (W - boxW) / 2;
        int boxY = margin;
        if (m_cfg.bannerPosition == 1) {
            boxY = H - margin - boxH;
        } else if (m_cfg.bannerPosition == 2) {
            boxY = (H - boxH) / 2;
        }

        if (m_whiteTex && m_cfg.bannerBgAlpha > 0.001f) {
            const float bgTint[4] = {
                0.02f, 0.02f, 0.04f,
                std::clamp(m_cfg.bannerBgAlpha * bannerAlpha, 0.0f, 1.0f)
            };
            renderer->drawTintedTexture(m_whiteTex, boxX, boxY, boxW, boxH, bgTint);
        }

        const float textTint[4] = {
            std::clamp(m_cfg.bannerColor[0], 0.0f, 1.0f),
            std::clamp(m_cfg.bannerColor[1], 0.0f, 1.0f),
            std::clamp(m_cfg.bannerColor[2], 0.0f, 1.0f),
            std::clamp(m_cfg.bannerColor[3] * bannerAlpha, 0.0f, 1.0f)
        };
        const int textX = boxX + (boxW - drawTextW) / 2;
        const int textY = boxY + (boxH - drawTextH) / 2;
        renderer->drawTintedTexture(m_bannerTex, textX, textY, drawTextW, drawTextH, textTint);
    }

    // 2. Logo overlay (TextureManager loads bottom-up -> flipY = false)
    if (drawLogo) {
        const float logoScale = std::clamp(m_cfg.logoScale, 0.01f, 1.0f);
        int lh = std::max(1, int(std::lround(logoScale * float(H))));
        int lw = std::max(1, int(std::lround(float(lh) * float(m_logoW) / float(m_logoH))));

        const int maxLogoW = std::max(16, W - 2 * margin);
        if (lw > maxLogoW) {
            const float s = float(maxLogoW) / float(lw);
            lw = maxLogoW;
            lh = std::max(1, int(std::lround(lh * s)));
        }

        int lx = margin;
        int ly = H - margin - lh;
        switch (std::clamp(m_cfg.logoCorner, 0, 4)) {
            case 0: // Top-Left
                lx = margin;
                ly = H - margin - lh;
                break;
            case 1: // Top-Right
                lx = W - margin - lw;
                ly = H - margin - lh;
                break;
            case 2: // Bottom-Left
                lx = margin;
                ly = margin;
                break;
            case 3: // Bottom-Right
                lx = W - margin - lw;
                ly = margin;
                break;
            case 4: // Center
                lx = (W - lw) / 2;
                ly = (H - lh) / 2;
                break;
        }

        const float logoAlpha = std::clamp(m_cfg.logoOpacity * masterOp, 0.0f, 1.0f);
        renderer->drawTexture(m_logoTex, lx, ly, lw, lh, false, true, logoAlpha);
    }

    glDisable(GL_BLEND);
    glViewport(0, 0, W, H);
    RenderTarget::unbind();
}

json StageOverlay::toJSON() const {
    return json{
        {"enabled", m_cfg.enabled},
        {"masterOpacity", m_cfg.masterOpacity},
        {"logoPath", m_cfg.logoPath},
        {"logoCorner", m_cfg.logoCorner},
        {"logoScale", m_cfg.logoScale},
        {"logoOpacity", m_cfg.logoOpacity},
        {"marginPx", m_cfg.marginPx},
        {"showBanner", m_cfg.showBanner},
        {"bannerTitle", m_cfg.bannerTitle},
        {"bannerSubtitle", m_cfg.bannerSubtitle},
        {"bannerPosition", m_cfg.bannerPosition},
        {"bannerFontSize", m_cfg.bannerFontSize},
        {"bannerOpacity", m_cfg.bannerOpacity},
        {"bannerBgAlpha", m_cfg.bannerBgAlpha},
        {"bannerColor", {m_cfg.bannerColor[0], m_cfg.bannerColor[1], m_cfg.bannerColor[2], m_cfg.bannerColor[3]}}
    };
}

void StageOverlay::fromJSON(const json& j) {
    if (!j.is_object()) return;
    m_cfg.enabled = j.value("enabled", false);
    m_cfg.masterOpacity = std::clamp(j.value("masterOpacity", 1.0f), 0.0f, 1.0f);
    m_cfg.logoPath = j.value("logoPath", std::string());
    m_cfg.logoCorner = std::clamp(j.value("logoCorner", 0), 0, 4);
    m_cfg.logoScale = std::clamp(j.value("logoScale", 0.16f), 0.01f, 1.0f);
    m_cfg.logoOpacity = std::clamp(j.value("logoOpacity", 0.9f), 0.0f, 1.0f);
    m_cfg.marginPx = std::clamp(j.value("marginPx", 24.0f), 0.0f, 500.0f);

    m_cfg.showBanner = j.value("showBanner", false);
    m_cfg.bannerTitle = j.value("bannerTitle", std::string("LIVE VISUALS"));
    m_cfg.bannerSubtitle = j.value("bannerSubtitle", std::string());
    m_cfg.bannerPosition = std::clamp(j.value("bannerPosition", 0), 0, 2);
    m_cfg.bannerFontSize = std::clamp(j.value("bannerFontSize", 42.0f), 8.0f, 240.0f);
    m_cfg.bannerOpacity = std::clamp(j.value("bannerOpacity", 0.95f), 0.0f, 1.0f);
    m_cfg.bannerBgAlpha = std::clamp(j.value("bannerBgAlpha", 0.55f), 0.0f, 1.0f);

    if (j.contains("bannerColor") && j["bannerColor"].is_array() && j["bannerColor"].size() >= 4) {
        for (int i = 0; i < 4; ++i) {
            m_cfg.bannerColor[i] = std::clamp(j["bannerColor"][i].get<float>(), 0.0f, 1.0f);
        }
    }
}

} // namespace Fractal
