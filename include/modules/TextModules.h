// TextModules.h - Special/Text and Special/TextFile

#pragma once

#include "modules/Module.h"

namespace Fractal {

// Installed fonts (family + style -> file), read from the font folder once
struct FontFace {
    std::string family;
    std::string style;   // "Regular", "Bold", "Italic", "Bold Italic"...
    std::string path;
};
const std::vector<FontFace>& installedFonts();
std::vector<std::string> fontFamilies();

// Text: renders the Text parameter. TextFile: renders a text file.
// "Line #" = -1 shows every line, otherwise only that line (0-based).
// Output is white text on transparent - color it with ColorHSB/ColorRGB.
class TextModule : public Module {
public:
    explicit TextModule(bool fromFile, const std::string& path = "");
    ~TextModule() override;
    void render(Renderer* renderer, float time) override;
    void shutdown() override;

private:
    bool loadFont(const std::string& path);
    std::string resolveFontFile() const;
    void rasterize(const std::string& text, float pixelHeight, bool underline);
    std::string currentText();

    bool m_fromFile;
    std::vector<unsigned char> m_fontData;
    std::string m_fontPath;
    void* m_fontInfo = nullptr;   // stbtt_fontinfo*

    std::string m_renderedKey;
    uint32_t m_tex = 0;
    int m_texW = 0, m_texH = 0;

    std::string m_loadedFile;
    long long m_loadedStamp = 0;
    std::string m_fileText;
};

} // namespace Fractal
