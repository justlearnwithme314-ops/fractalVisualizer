// ShaderProgram.h - OpenGL shader compilation and uniform management

#pragma once

#include <string>
#include <unordered_map>
#include <cstdint>

namespace Fractal {

class ShaderProgram {
public:
    ShaderProgram();
    ~ShaderProgram();

    ShaderProgram(const ShaderProgram&) = delete;
    ShaderProgram& operator=(const ShaderProgram&) = delete;

    // Compilation
    bool compileFromSource(const std::string& vertexSrc, const std::string& fragmentSrc);
    void destroy();

    // The ISF preamble is prepended to ISF shaders to provide built-in uniforms
    static std::string getISFVertexPreamble();
    static std::string getISFFragmentPreamble();
    // Preamble + a main() that just calls isf_vertShaderInit()
    static std::string getDefaultISFVertexShader();

    void bind() const;
    void unbind() const;
    uint32_t getID() const { return m_programID; }
    bool isValid() const { return m_programID != 0; }

    // Uniform setters (silently ignore uniforms the shader doesn't use)
    void setFloat(const std::string& name, float value);
    void setInt(const std::string& name, int value);
    void setBool(const std::string& name, bool value);
    void setVec2(const std::string& name, float x, float y);
    void setVec3(const std::string& name, float x, float y, float z);
    void setVec4(const std::string& name, float x, float y, float z, float w);
    void setMat4(const std::string& name, const float* matrix);
    void setTexture(const std::string& name, int unit) { setInt(name, unit); }

    // ISF built-ins: RENDERSIZE, TIME, TIMEDELTA, FRAMEINDEX, PASSINDEX, DATE
    void setISFUniforms(float time, float timeDelta, int frameIndex,
                        int renderWidth, int renderHeight, int passIndex);

    const std::string& getLastError() const { return m_errorLog; }

private:
    int getUniformLocation(const std::string& name);

    uint32_t m_programID = 0;
    std::string m_errorLog;
    std::unordered_map<std::string, int> m_uniformCache;
};

} // namespace Fractal
