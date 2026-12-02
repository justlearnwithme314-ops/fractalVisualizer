// ShaderModules.cpp - GLSLShader and ISFShader

#include "modules/ShaderModules.h"
#include "core/GL.h"
#include "core/Platform.h"
#include "core/RenderTarget.h"
#include "core/Renderer.h"
#include "core/ShaderProgram.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <regex>
#include <sstream>
#include <ctime>
#include <set>
#include <algorithm>

namespace fs = std::filesystem;

namespace Fractal {

long long fileStamp(const std::string& path) {
    std::error_code ec;
    auto t = fs::last_write_time(fs::u8path(Platform::resolvePath(path)), ec);
    if (ec) return 0;
    return static_cast<long long>(t.time_since_epoch().count());
}

// GLSLShader

GLSLShaderModule::GLSLShaderModule(const std::string& path) : Module("GLSLShader", ModuleCategory::Special) {
    m_description = "GLSL fragment shader file (Shadertoy compatible)";
    setInputCount(4);
    m_inputNames = {"iChannel0", "iChannel1", "iChannel2", "iChannel3"};
    addFile("File", "GLSL shaders|*.glsl;*.frag;*.fs;*.txt|All files|*.*").stringValue = path.empty() ? std::string("Builtin/default.txt") : path;
    addEvent("Reload");
    addFloat("Speed", 1.0f, -10.0f, 10.0f);
    addFloat("xParam", 0.4f, 0.0f, 1.0f, "X Param");
    addFloat("yParam", 0.6f, 0.0f, 1.0f, "Y Param");
    addFloat("zParam", 0.3f, 0.0f, 1.0f, "Z Param");
    addFloat("wParam", 0.7f, 0.0f, 1.0f, "W Param");
}

bool GLSLShaderModule::load(const std::string& path) {
    std::ifstream f(fs::u8path(Platform::resolvePath(path)), std::ios::binary);
    if (!f) { m_error = "Cannot open file"; return false; }
    std::stringstream ss;
    ss << f.rdbuf();
    std::string body = ss.str();

    // Drop #version, remember user uniforms
    std::string cleaned;
    std::istringstream in(body);
    std::string line;
    std::vector<ModuleParameter> newParams;
    static const std::regex uniRe(R"(^\s*uniform\s+(float|int|bool|vec4)\s+(\w+)\s*;\s*(//\s*(.*))?$)");
    static const std::set<std::string> builtins = {
        "iResolution", "iTime", "iTimeDelta", "iFrame", "iMouse", "iDate", "iChannel0", "iChannel1",
        "iChannel2", "iChannel3", "iChannelResolution", "audioFFT", "audioWave", "audioBass", "audioMid",
        "audioTreble", "audioVolume", "iSampleRate", "xParam", "yParam", "zParam", "wParam", "speed"};
    m_userUniforms.clear();
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::string t = line.substr(line.find_first_not_of(" \t") == std::string::npos ? 0 : line.find_first_not_of(" \t"));
        if (t.rfind("#version", 0) == 0) { cleaned += "\n"; continue; }
        std::smatch m;
        if (std::regex_match(line, m, uniRe) && !builtins.count(m[2].str())) {
            ModuleParameter p;
            p.name = m[2].str();
            std::istringstream hint(m[4].str());
            float mn = 0.0f, mx = 1.0f, def = 0.5f;
            hint >> mn >> mx >> def;
            if (!hint && m[4].str().empty()) { mn = 0.0f; mx = 1.0f; def = 0.5f; }
            const std::string type = m[1].str();
            if (type == "float") { p.type = ParameterType::Float; p.minValue = mn; p.maxValue = mx; p.floatValue = def; }
            else if (type == "int") { p.type = ParameterType::Int; p.minValue = mn; p.maxValue = mx > mn ? mx : 10.0f; p.intValue = int(def); }
            else if (type == "bool") { p.type = ParameterType::Bool; p.boolValue = def > 0.5f; }
            else { p.type = ParameterType::Color; }
            newParams.push_back(p);
            m_userUniforms.push_back(p.name);
        }
        cleaned += line + "\n";
    }

    const bool hasMainImage = cleaned.find("mainImage") != std::string::npos;
    std::string frag = R"(#version 330 core
uniform vec3 iResolution;
uniform float iTime;
uniform float iTimeDelta;
uniform int iFrame;
uniform vec4 iMouse;
uniform vec4 iDate;
uniform float iSampleRate;
uniform sampler2D iChannel0;
uniform sampler2D iChannel1;
uniform sampler2D iChannel2;
uniform sampler2D iChannel3;
uniform vec3 iChannelResolution[4];
uniform sampler2D audioFFT;
uniform sampler2D audioWave;
uniform float audioBass;
uniform float audioMid;
uniform float audioTreble;
uniform float audioVolume;
uniform float xParam;
uniform float yParam;
uniform float zParam;
uniform float wParam;
out vec4 fractal_FragColor;
#define texture2D texture
)";
    if (!hasMainImage) frag += "#define gl_FragColor fractal_FragColor_\nvec4 fractal_FragColor_;\n";
    frag += "#line 1\n" + cleaned;
    if (hasMainImage) {
        frag += "\nvoid main() { vec4 c = vec4(0.0); mainImage(c, gl_FragCoord.xy); fractal_FragColor = c; }\n";
    } else {
        // Plain main(): rename it and forward gl_FragColor
        size_t pos = frag.rfind("void main");
        if (pos != std::string::npos) frag.replace(pos, 9, "void fractal_user_main");
        frag += "\nvoid main() { fractal_FragColor_ = vec4(0.0); fractal_user_main(); fractal_FragColor = fractal_FragColor_; }\n";
    }

    auto shader = std::make_unique<ShaderProgram>();
    if (!shader->compileFromSource(ShaderProgram::getDefaultISFVertexShader(), frag)) {
        m_error = shader->getLastError();
        return false;
    }
    m_shader = std::move(shader);
    m_error.clear();

    // Replace user parameters, keeping values of ones that still exist
    std::vector<ModuleParameter> kept;
    static const std::set<std::string> fixed = {"File", "Reload", "Speed", "xParam", "yParam", "zParam", "wParam"};
    for (auto& p : m_parameters)
        if (fixed.count(p.name)) kept.push_back(p);
    for (auto np : newParams) {
        for (auto& old : m_parameters)
            if (old.name == np.name && old.type == np.type) np = old;
        kept.push_back(np);
    }
    m_parameters = kept;
    // Grey out X/Y/Z/W params the shader doesn't use
    for (const char* n : {"xParam", "yParam", "zParam", "wParam"}) {
        if (auto* p = getParameter(n)) p->disabled = glGetUniformLocation(m_shader->getID(), n) < 0;
    }
    return true;
}

void GLSLShaderModule::render(Renderer* renderer, float time) {
    if (!m_outputTarget) return;
    const std::string& path = getString("File");
    long long stamp = path.empty() ? 0 : fileStamp(path);
    if (path != m_loadedPath || getBool("Reload") || stamp != m_loadedStamp) {
        m_loadedPath = path;
        m_loadedStamp = stamp;
        if (path.empty()) { m_shader.reset(); m_error.clear(); }
        else if (!load(path)) std::cerr << "[GLSLShader] " << path << ": " << m_error << std::endl;
    }
    resetEvents();

    const int w = m_outputTarget->getWidth(), h = m_outputTarget->getHeight();
    m_outputTarget->bind();
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    if (m_shader) {
        m_shader->bind();
        m_shader->setVec3("iResolution", float(w), float(h), 1.0f);
        m_shader->setFloat("iTime", time * getFloat("Speed"));
        m_shader->setFloat("iTimeDelta", renderer->getDeltaTime());
        m_shader->setInt("iFrame", renderer->getFrameIndex());
        m_shader->setVec4("iMouse", 0, 0, 0, 0);
        m_shader->setFloat("iSampleRate", 44100.0f);
        std::time_t now = std::time(nullptr);
        std::tm t{};
#ifdef _WIN32
        localtime_s(&t, &now);
#else
        localtime_r(&now, &t);
#endif
        m_shader->setVec4("iDate", float(t.tm_year + 1900), float(t.tm_mon), float(t.tm_mday),
                          float(t.tm_hour * 3600 + t.tm_min * 60 + t.tm_sec));
        for (int i = 0; i < 4; i++) {
            glActiveTexture(GL_TEXTURE0 + i);
            uint32_t tex = getInputTexture(i);
            glBindTexture(GL_TEXTURE_2D, tex ? tex : renderer->getBlackTexture());
            m_shader->setInt("iChannel" + std::to_string(i), i);
            m_shader->setVec3("iChannelResolution[" + std::to_string(i) + "]",
                              float(tex ? getInputWidth(i) : 1), float(tex ? getInputHeight(i) : 1), 1.0f);
        }
        glActiveTexture(GL_TEXTURE4);
        glBindTexture(GL_TEXTURE_2D, m_audio.fftTexture ? m_audio.fftTexture : renderer->getBlackTexture());
        m_shader->setInt("audioFFT", 4);
        glActiveTexture(GL_TEXTURE5);
        glBindTexture(GL_TEXTURE_2D, m_audio.waveTexture ? m_audio.waveTexture : renderer->getBlackTexture());
        m_shader->setInt("audioWave", 5);
        m_shader->setFloat("audioBass", m_audio.bass);
        m_shader->setFloat("audioMid", m_audio.mid);
        m_shader->setFloat("audioTreble", m_audio.high);
        m_shader->setFloat("audioVolume", m_audio.volume);
        m_shader->setFloat("audioOnset", m_audio.onset);
        m_shader->setFloat("audioCentroid", m_audio.centroid);
        m_shader->setFloat("iBPM", m_audio.bpm);
        m_shader->setFloat("iBeats", m_audio.beats);
        m_shader->setFloat("iBeatPhase", m_audio.beatPhase);
        m_shader->setFloat("iBarPhase", m_audio.barPhase);
        syncParametersToShader(*m_shader);
        renderer->drawFullscreenQuad();
        for (int i = 0; i < 6; i++) { glActiveTexture(GL_TEXTURE0 + i); glBindTexture(GL_TEXTURE_2D, 0); }
        glActiveTexture(GL_TEXTURE0);
        m_shader->unbind();
    }
    RenderTarget::unbind();
}

// ISFShader

ISFShaderModule::ISFShaderModule(const std::string& path) : ISFModule("ISFShader", ModuleCategory::Special) {
    m_description = "Any ISF shader file; its inputs appear below";
    m_typeName = "ISFShader";
    ensureFileParam();
    getParameter("File")->stringValue = path;
}

void ISFShaderModule::ensureFileParam() {
    if (!getParameter("File")) {
        ModuleParameter f;
        f.name = "File";
        f.type = ParameterType::File;
        f.fileFilter = "ISF shaders|*.fs|All files|*.*";
        f.notUniform = true;
        m_parameters.insert(m_parameters.begin(), f);
    }
}

bool ISFShaderModule::initialize(int width, int height) {
    return ISFModule::initialize(width, height);
}

void ISFShaderModule::render(Renderer* renderer, float time) {
    if (!m_outputTarget) return;
    std::string path = getString("File");
    long long stamp = path.empty() ? 0 : fileStamp(path);
    bool reload = false;
    if (path != m_loadedPath || reload || stamp != m_loadedStamp) {
        m_loadedPath = path;
        m_loadedStamp = stamp;
        if (!path.empty()) {
            if (!loadFromISF(path)) std::cerr << "[ISFShader] Failed to load " << path << std::endl;
            m_typeName = "ISFShader";
        }
        // loadFromISF rebuilt the parameter list: put file/reload back
        ensureFileParam();
        getParameter("File")->stringValue = path;
    }

    if (hasShader()) {
        ISFModule::render(renderer, time);
    } else {
        m_outputTarget->bind();
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT);
        RenderTarget::unbind();
    }
}

} // namespace Fractal
