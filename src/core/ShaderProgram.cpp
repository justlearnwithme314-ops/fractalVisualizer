// ShaderProgram.cpp - OpenGL shader compilation and uniform management

#include "core/ShaderProgram.h"
#include "core/GL.h"

#include <iostream>
#include <ctime>
#include <vector>

namespace Fractal {

ShaderProgram::ShaderProgram() = default;

ShaderProgram::~ShaderProgram() {
    destroy();
}

static GLuint compileStage(GLenum type, const std::string& src, std::string& errorOut) {
    GLuint shader = glCreateShader(type);
    const char* s = src.c_str();
    glShaderSource(shader, 1, &s, nullptr);
    glCompileShader(shader);

    GLint success = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        GLint len = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &len);
        std::vector<char> log(len > 1 ? len : 1);
        glGetShaderInfoLog(shader, static_cast<GLsizei>(log.size()), nullptr, log.data());
        errorOut = std::string(type == GL_VERTEX_SHADER ? "Vertex" : "Fragment") +
                   " shader error: " + log.data();
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

bool ShaderProgram::compileFromSource(const std::string& vertexSrc, const std::string& fragmentSrc) {
    destroy();
    m_errorLog.clear();

    GLuint vs = compileStage(GL_VERTEX_SHADER, vertexSrc, m_errorLog);
    if (!vs) {
        std::cerr << "[Shader] " << m_errorLog << std::endl;
        return false;
    }
    GLuint fs = compileStage(GL_FRAGMENT_SHADER, fragmentSrc, m_errorLog);
    if (!fs) {
        std::cerr << "[Shader] " << m_errorLog << std::endl;
        glDeleteShader(vs);
        return false;
    }

    m_programID = glCreateProgram();
    glAttachShader(m_programID, vs);
    glAttachShader(m_programID, fs);
    glLinkProgram(m_programID);

    GLint success = 0;
    glGetProgramiv(m_programID, GL_LINK_STATUS, &success);
    if (!success) {
        char infoLog[2048];
        glGetProgramInfoLog(m_programID, sizeof(infoLog), nullptr, infoLog);
        m_errorLog = "Link error: " + std::string(infoLog);
        std::cerr << "[Shader] " << m_errorLog << std::endl;
        glDeleteProgram(m_programID);
        m_programID = 0;
    }

    glDeleteShader(vs);
    glDeleteShader(fs);
    return m_programID != 0;
}

void ShaderProgram::destroy() {
    if (m_programID) {
        glDeleteProgram(m_programID);
        m_programID = 0;
    }
    m_uniformCache.clear();
}

void ShaderProgram::bind() const {
    if (m_programID) glUseProgram(m_programID);
}

void ShaderProgram::unbind() const {
    glUseProgram(0);
}

int ShaderProgram::getUniformLocation(const std::string& name) {
    auto it = m_uniformCache.find(name);
    if (it != m_uniformCache.end()) return it->second;
    int loc = m_programID ? glGetUniformLocation(m_programID, name.c_str()) : -1;
    m_uniformCache[name] = loc;
    return loc;
}

void ShaderProgram::setFloat(const std::string& name, float value) {
    int loc = getUniformLocation(name);
    if (loc >= 0) glUniform1f(loc, value);
}

void ShaderProgram::setInt(const std::string& name, int value) {
    int loc = getUniformLocation(name);
    if (loc >= 0) glUniform1i(loc, value);
}

void ShaderProgram::setBool(const std::string& name, bool value) {
    setInt(name, value ? 1 : 0);
}

void ShaderProgram::setVec2(const std::string& name, float x, float y) {
    int loc = getUniformLocation(name);
    if (loc >= 0) glUniform2f(loc, x, y);
}

void ShaderProgram::setVec3(const std::string& name, float x, float y, float z) {
    int loc = getUniformLocation(name);
    if (loc >= 0) glUniform3f(loc, x, y, z);
}

void ShaderProgram::setVec4(const std::string& name, float x, float y, float z, float w) {
    int loc = getUniformLocation(name);
    if (loc >= 0) glUniform4f(loc, x, y, z, w);
}

void ShaderProgram::setMat4(const std::string& name, const float* matrix) {
    int loc = getUniformLocation(name);
    if (loc >= 0) glUniformMatrix4fv(loc, 1, GL_FALSE, matrix);
}

void ShaderProgram::setISFUniforms(float time, float timeDelta, int frameIndex,
                                   int renderWidth, int renderHeight, int passIndex) {
    setVec2("RENDERSIZE", static_cast<float>(renderWidth), static_cast<float>(renderHeight));
    setFloat("TIME", time);
    setFloat("TIMEDELTA", timeDelta);
    setInt("FRAMEINDEX", frameIndex);
    setInt("PASSINDEX", passIndex);

    // DATE: year, month (1-12), day, seconds since midnight
    std::time_t now = std::time(nullptr);
    std::tm t{};
#ifdef _WIN32
    localtime_s(&t, &now);
#else
    localtime_r(&now, &t);
#endif
    setVec4("DATE",
            static_cast<float>(t.tm_year + 1900),
            static_cast<float>(t.tm_mon + 1),
            static_cast<float>(t.tm_mday),
            static_cast<float>(t.tm_hour * 3600 + t.tm_min * 60 + t.tm_sec));
}

std::string ShaderProgram::getISFVertexPreamble() {
    return R"(#version 330 core
uniform vec2 RENDERSIZE;
uniform float TIME;
uniform float TIMEDELTA;
uniform int FRAMEINDEX;
uniform int PASSINDEX;
uniform vec4 DATE;

layout(location = 0) in vec2 position;
layout(location = 1) in vec2 texCoord;

out vec2 isf_FragNormCoord;

// ISF v1 / VDMX compatibility
#define vv_vertShaderInit isf_vertShaderInit
#define vv_FragNormCoord isf_FragNormCoord
#define varying out
#define texture2D texture

void isf_vertShaderInit() {
    isf_FragNormCoord = texCoord;
    gl_Position = vec4(position, 0.0, 1.0);
}
)";
}

std::string ShaderProgram::getDefaultISFVertexShader() {
    return getISFVertexPreamble() + "\nvoid main() { isf_vertShaderInit(); }\n";
}

std::string ShaderProgram::getISFFragmentPreamble() {
    // NOTE: gl_FragColor is rewritten to isf_FragColor by the ISF loader
    // (a #define of a gl_ name is illegal in GLSL).
    return R"(#version 330 core
uniform vec2 RENDERSIZE;
uniform float TIME;
uniform float TIMEDELTA;
uniform int FRAMEINDEX;
uniform int PASSINDEX;
uniform vec4 DATE;

in vec2 isf_FragNormCoord;
out vec4 isf_FragColor;

// ISF v1 / VDMX compatibility
#define vv_FragNormCoord isf_FragNormCoord
#define varying in
#define texture2D texture

vec4 IMG_NORM_PIXEL(sampler2D tex, vec2 coord) { return texture(tex, coord); }
vec4 IMG_PIXEL(sampler2D tex, vec2 pixelCoord) { return texture(tex, pixelCoord / vec2(textureSize(tex, 0))); }
vec2 IMG_SIZE(sampler2D tex) { return vec2(textureSize(tex, 0)); }
#define IMG_THIS_PIXEL(tex) texture(tex, isf_FragNormCoord)
#define IMG_THIS_NORM_PIXEL(tex) texture(tex, isf_FragNormCoord)
)";
}

} // namespace Fractal
