// ShaderModules.h - Special/GLSLShader and Special/ISFShader

#pragma once

#include "modules/ISFModule.h"

namespace Fractal {

// GLSLShader: a plain GLSL fragment shader file (Shadertoy-compatible).
// Provides iResolution, iTime, iTimeDelta, iFrame, iMouse, iDate, iChannel0-3
// (module inputs), iChannelResolution, plus audioFFT / audioWave samplers and
// audioBass/Mid/Treble/Volume floats. If the file defines mainImage() it is
// wrapped automatically. `uniform float/int/bool/vec4` declarations in the file
// become parameters (optional trailing comment "// min max default").
class GLSLShaderModule : public Module {
public:
    explicit GLSLShaderModule(const std::string& path = "");
    void render(Renderer* renderer, float time) override;
    std::string getError() const { return m_error; }
private:
    bool load(const std::string& path);
    std::string m_loadedPath;
    long long m_loadedStamp = 0;
    std::string m_error;
    std::vector<std::string> m_userUniforms;
};

// ISFShader: any ISF file chosen from disk, reloadable, with the file as a parameter
class ISFShaderModule : public ISFModule {
public:
    explicit ISFShaderModule(const std::string& path = "");
    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;
private:
    void ensureFileParam();
    std::string m_loadedPath;
    long long m_loadedStamp = 0;
};

// File modification time (for auto-reload), 0 if missing
long long fileStamp(const std::string& path);

} // namespace Fractal
