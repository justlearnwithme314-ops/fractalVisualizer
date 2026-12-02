// TextModules.cpp - Text and TextFile (stb_truetype)

#include "modules/TextModules.h"
#include "modules/ShaderModules.h"
#include "core/GL.h"
#include "core/Platform.h"
#include "core/RenderTarget.h"
#include "core/Renderer.h"
#include "core/TextureManager.h"

#include <stb_truetype.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>

namespace fs = std::filesystem;

namespace Fractal {

// ---------------------------------------------------------------------------
// Font discovery: read only the 'name' table of each font file
// ---------------------------------------------------------------------------

static uint16_t be16(const unsigned char* p) { return uint16_t(p[0] << 8 | p[1]); }
static uint32_t be32(const unsigned char* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }

static bool readFontNames(const fs::path& path, std::string& family, std::string& style) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    unsigned char head[12];
    if (!f.read(reinterpret_cast<char*>(head), 12)) return false;
    uint32_t tag = be32(head);
    if (tag != 0x00010000 && tag != 0x4F54544F) return false;   // TrueType / OpenType (not collections)
    const uint16_t numTables = be16(head + 4);
    std::vector<unsigned char> dir(size_t(numTables) * 16);
    if (!f.read(reinterpret_cast<char*>(dir.data()), std::streamsize(dir.size()))) return false;
    uint32_t nameOff = 0, nameLen = 0;
    for (uint16_t i = 0; i < numTables; i++) {
        const unsigned char* e = &dir[size_t(i) * 16];
        if (be32(e) == 0x6E616D65) { nameOff = be32(e + 8); nameLen = be32(e + 12); }   // 'name'
    }
    if (!nameOff || nameLen < 6 || nameLen > 1 << 20) return false;
    std::vector<unsigned char> t(nameLen);
    f.seekg(nameOff);
    if (!f.read(reinterpret_cast<char*>(t.data()), nameLen)) return false;
    const uint16_t count = be16(&t[2]), strOff = be16(&t[4]);
    std::map<int, std::string> names;
    for (uint16_t i = 0; i < count && 6u + i * 12u + 12u <= nameLen; i++) {
        const unsigned char* r = &t[6 + size_t(i) * 12];
        uint16_t platform = be16(r), encoding = be16(r + 2), lang = be16(r + 4), id = be16(r + 6);
        uint16_t len = be16(r + 8), off = be16(r + 10);
        if (platform != 3 || encoding != 1 || (lang != 0x0409 && names.count(id))) continue;
        if (id != 1 && id != 2 && id != 16 && id != 17) continue;
        if (size_t(strOff) + off + len > nameLen) continue;
        std::string s;
        for (uint16_t k = 0; k + 1 < len; k += 2) {
            uint16_t ch = be16(&t[size_t(strOff) + off + k]);
            s += ch < 128 ? char(ch) : '?';
        }
        names[id] = s;
    }
    family = names.count(16) ? names[16] : names[1];
    style = names.count(17) ? names[17] : names[2];
    return !family.empty();
}

const std::vector<FontFace>& installedFonts() {
    static std::vector<FontFace> fonts;
    static bool scanned = false;
    if (scanned) return fonts;
    scanned = true;
    std::vector<fs::path> dirs;
#ifdef _WIN32
    if (const char* windir = std::getenv("WINDIR")) dirs.push_back(fs::u8path(windir) / "Fonts");
    if (const char* local = std::getenv("LOCALAPPDATA")) dirs.push_back(fs::u8path(local) / "Microsoft" / "Windows" / "Fonts");
#else
    dirs = {"/usr/share/fonts", "/Library/Fonts", "/System/Library/Fonts"};
#endif
    std::error_code ec;
    for (const auto& d : dirs) {
        for (auto it = fs::recursive_directory_iterator(d, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
            std::string ext = it->path().extension().u8string();
            std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return char(std::tolower(c)); });
            if (ext != ".ttf" && ext != ".otf") continue;
            FontFace face;
            if (readFontNames(it->path(), face.family, face.style)) {
                face.path = it->path().u8string();
                fonts.push_back(face);
            }
        }
    }
    std::sort(fonts.begin(), fonts.end(), [](const FontFace& a, const FontFace& b) {
        return a.family != b.family ? a.family < b.family : a.style < b.style;
    });
    return fonts;
}

std::vector<std::string> fontFamilies() {
    std::set<std::string> fam;
    for (const auto& f : installedFonts()) fam.insert(f.family);
    return std::vector<std::string>(fam.begin(), fam.end());
}

// ---------------------------------------------------------------------------

static std::vector<uint32_t> decodeUtf8(const std::string& s) {
    std::vector<uint32_t> out;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        uint32_t cp = c;
        int extra = 0;
        if (c >= 0xF0) { cp = c & 0x07; extra = 3; }
        else if (c >= 0xE0) { cp = c & 0x0F; extra = 2; }
        else if (c >= 0xC0) { cp = c & 0x1F; extra = 1; }
        i++;
        for (int k = 0; k < extra && i < s.size(); k++, i++) cp = (cp << 6) | (static_cast<unsigned char>(s[i]) & 0x3F);
        out.push_back(cp);
    }
    return out;
}

TextModule::TextModule(bool fromFile, const std::string& path)
    : Module(fromFile ? "TextFile" : "Text", ModuleCategory::Special), m_fromFile(fromFile)
{
    std::vector<std::string> families = fontFamilies();
    if (families.empty()) families.push_back("(default)");
    int verdana = 0;
    for (int i = 0; i < int(families.size()); i++) if (families[i] == "Verdana") verdana = i;

    if (fromFile) {
        m_description = "Text from a file (Line # -1 = all lines)";
        addFile("File", "Text files|*.txt|All files|*.*").stringValue = path;
        addEvent("Reload");
    } else {
        m_description = "Text (use \\n for new lines; Line # -1 = all lines)";
        addString("Text", "");
    }
    addEnum("Font", verdana, families);
    addEnum("Align", 1, {"Left", "Center", "Right"});
    addFloat("Size", fromFile ? 2.5f : 10.0f, 0.1f, 50.0f);
    if (!fromFile) {
        addBool("Bold", false);
        addBool("Italic", false);
        addBool("Underline", false);
    }
    addInt("Line #", -1, -1, 10000);
}

TextModule::~TextModule() {
    delete static_cast<stbtt_fontinfo*>(m_fontInfo);
}

void TextModule::shutdown() {
    if (m_tex) TextureManager::getInstance().deleteTexture(m_tex);
    m_tex = 0;
    Module::shutdown();
}

std::string TextModule::resolveFontFile() const {
    const ModuleParameter* fp = nullptr;
    for (const auto& p : m_parameters) if (p.name == "Font") fp = &p;
    std::string family = (fp && fp->intValue >= 0 && fp->intValue < int(fp->enumLabels.size())) ? fp->enumLabels[fp->intValue] : "";
    bool bold = false, italic = false;
    for (const auto& p : m_parameters) {
        if (p.name == "Bold") bold = p.boolValue;
        if (p.name == "Italic") italic = p.boolValue;
    }
    std::string want = bold && italic ? "Bold Italic" : bold ? "Bold" : italic ? "Italic" : "Regular";
    std::string fallback;
    for (const auto& f : installedFonts()) {
        if (f.family != family) continue;
        if (f.style == want) return f.path;
        if (fallback.empty() || f.style == "Regular") fallback = f.path;
    }
    if (!fallback.empty()) return fallback;
    for (const auto& f : installedFonts()) if (f.family == "Arial" && f.style == "Regular") return f.path;
    return installedFonts().empty() ? std::string() : installedFonts().front().path;
}

bool TextModule::loadFont(const std::string& path) {
    m_fontPath = path;
    m_fontData.clear();
    delete static_cast<stbtt_fontinfo*>(m_fontInfo);
    m_fontInfo = nullptr;
    std::ifstream f(fs::u8path(path), std::ios::binary);
    if (!f) return false;
    m_fontData.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    auto* info = new stbtt_fontinfo;
    int offset = stbtt_GetFontOffsetForIndex(m_fontData.data(), 0);
    if (offset < 0 || !stbtt_InitFont(info, m_fontData.data(), offset)) {
        delete info;
        m_fontData.clear();
        std::cerr << "[Text] Not a usable font: " << path << std::endl;
        return false;
    }
    m_fontInfo = info;
    m_renderedKey.clear();
    return true;
}

void TextModule::rasterize(const std::string& text, float pixelHeight, bool underline) {
    auto* info = static_cast<stbtt_fontinfo*>(m_fontInfo);
    auto& tm = TextureManager::getInstance();
    if (m_tex) { tm.deleteTexture(m_tex); m_tex = 0; }
    m_texW = m_texH = 0;
    if (!info || text.empty()) return;

    const float scale = stbtt_ScaleForPixelHeight(info, pixelHeight);
    int ascent, descent, lineGap;
    stbtt_GetFontVMetrics(info, &ascent, &descent, &lineGap);
    const float lineH = (ascent - descent + lineGap) * scale;
    const int align = getInt("Align");

    std::vector<std::vector<uint32_t>> lines;
    std::stringstream ss(text);
    std::string l;
    while (std::getline(ss, l)) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        lines.push_back(decodeUtf8(l));
    }
    if (lines.empty()) return;
    std::vector<float> widths;
    float maxW = 1.0f;
    for (const auto& ln : lines) {
        float w = 0.0f;
        for (size_t i = 0; i < ln.size(); i++) {
            int adv, lsb;
            stbtt_GetCodepointHMetrics(info, int(ln[i]), &adv, &lsb);
            w += adv * scale;
            if (i + 1 < ln.size()) w += stbtt_GetCodepointKernAdvance(info, int(ln[i]), int(ln[i + 1])) * scale;
        }
        widths.push_back(w);
        maxW = std::max(maxW, w);
    }

    const int pad = 4;
    const int W = std::min(8192, int(std::ceil(maxW)) + pad * 2);
    const int H = std::min(8192, int(std::ceil(lineH * lines.size())) + pad * 2);
    std::vector<unsigned char> alpha(size_t(W) * H, 0);

    for (size_t li = 0; li < lines.size(); li++) {
        const auto& ln = lines[li];
        float x0 = pad + (align == 0 ? 0.0f : align == 1 ? (maxW - widths[li]) * 0.5f : (maxW - widths[li]));
        float x = x0;
        const float baseline = pad + ascent * scale + li * lineH;
        for (size_t i = 0; i < ln.size(); i++) {
            int adv, lsb;
            stbtt_GetCodepointHMetrics(info, int(ln[i]), &adv, &lsb);
            int bx0, by0, bx1, by1;
            float fx = x - std::floor(x);
            stbtt_GetCodepointBitmapBoxSubpixel(info, int(ln[i]), scale, scale, fx, 0, &bx0, &by0, &bx1, &by1);
            int gx = int(std::floor(x)) + bx0, gy = int(baseline) + by0;
            int gw = bx1 - bx0, gh = by1 - by0;
            if (gw > 0 && gh > 0 && gx >= 0 && gy >= 0 && gx + gw <= W && gy + gh <= H) {
                std::vector<unsigned char> g(size_t(gw) * gh);
                stbtt_MakeCodepointBitmapSubpixel(info, g.data(), gw, gh, gw, scale, scale, fx, 0, int(ln[i]));
                for (int yy = 0; yy < gh; yy++)
                    for (int xx = 0; xx < gw; xx++) {
                        unsigned char& d = alpha[size_t(gy + yy) * W + gx + xx];
                        d = std::max(d, g[size_t(yy) * gw + xx]);
                    }
            }
            x += adv * scale;
            if (i + 1 < ln.size()) x += stbtt_GetCodepointKernAdvance(info, int(ln[i]), int(ln[i + 1])) * scale;
        }
        if (underline) {
            int uy = std::min(H - 1, int(baseline + pixelHeight * 0.08f));
            int thick = std::max(1, int(pixelHeight * 0.05f));
            for (int t = 0; t < thick && uy + t < H; t++)
                for (int xx = int(x0); xx < int(x0 + widths[li]) && xx < W; xx++) alpha[size_t(uy + t) * W + xx] = 255;
        }
    }

    std::vector<uint8_t> rgba(size_t(W) * H * 4);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            unsigned char a = alpha[size_t(H - 1 - y) * W + x];
            uint8_t* p = &rgba[(size_t(y) * W + x) * 4];
            p[0] = p[1] = p[2] = 255;
            p[3] = a;
        }
    m_tex = tm.createTexture(W, H, rgba.data(), true);
    m_texW = W;
    m_texH = H;
}

std::string TextModule::currentText() {
    std::string text;
    if (m_fromFile) {
        const std::string& path = getString("File");
        long long stamp = path.empty() ? 0 : fileStamp(path);
        if (path != m_loadedFile || stamp != m_loadedStamp || getBool("Reload")) {
            m_loadedFile = path;
            m_loadedStamp = stamp;
            std::ifstream f(fs::u8path(Platform::resolvePath(path)), std::ios::binary);
            std::stringstream ss;
            ss << f.rdbuf();
            m_fileText = ss.str();
            if (m_fileText.size() >= 3 && (unsigned char)m_fileText[0] == 0xEF) m_fileText = m_fileText.substr(3);
        }
        text = m_fileText;
    } else {
        text = getString("Text");
        size_t pos = 0;
        while ((pos = text.find("\\n", pos)) != std::string::npos) text.replace(pos, 2, "\n");
    }
    const int line = getInt("Line #");
    if (line >= 0) {
        std::stringstream ss(text);
        std::string l;
        for (int i = 0; std::getline(ss, l); i++) if (i == line) return l;
        return "";
    }
    return text;
}

void TextModule::render(Renderer* renderer, float) {
    if (!m_outputTarget) return;
    const int W = m_outputTarget->getWidth(), H = m_outputTarget->getHeight();

    const std::string fontFile = resolveFontFile();
    if (fontFile != m_fontPath) loadFont(fontFile);

    const std::string text = currentText();
    resetEvents();
    const float px = std::max(4.0f, getFloat("Size") * H / 50.0f);
    const bool underline = getBool("Underline");
    const std::string key = text + "|" + std::to_string(int(px)) + "|" + std::to_string(getInt("Align")) +
                            "|" + (underline ? "u" : "") + "|" + m_fontPath;
    if (key != m_renderedKey) {
        m_renderedKey = key;
        rasterize(text, px, underline);
    }

    m_outputTarget->bind();
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    if (m_tex) {
        const int align = getInt("Align");
        int x = align == 0 ? W / 20 : align == 1 ? (W - m_texW) / 2 : W - W / 20 - m_texW;
        int y = (H - m_texH) / 2;
        const float white[4] = {1, 1, 1, 1};
        glEnable(GL_BLEND);
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        renderer->drawTintedTexture(m_tex, x, y, m_texW, m_texH, white);
        glDisable(GL_BLEND);
        glViewport(0, 0, W, H);
    }
    RenderTarget::unbind();
}

} // namespace Fractal
