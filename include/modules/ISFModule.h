// ISFModule.h - Common base for modules driven by an ISF shader
// (GeneratorModule, EffectModule, LayerModule, built-in ISF modules)

#pragma once

#include "modules/Module.h"
#include "core/ISFShaderLoader.h"

namespace Fractal {

class ISFModule : public Module {
public:
    ISFModule(const std::string& name, ModuleCategory category);
    ~ISFModule() override;

    // Parse + compile the ISF file and create parameters/inputs from it.
    // Requires a current GL context.
    bool loadFromISF(const std::string& filepath);

    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;
    void shutdown() override;

    const ISFShaderData& getISFData() const { return m_isfData; }
    int getPassCount() const { return static_cast<int>(m_isfData.passes.size()); }

    // Re-read and recompile the shader file, keeping parameter values
    bool reload();
    bool hasShader() const { return m_shader != nullptr; }

protected:
    // Hook for subclasses to set extra uniforms after the standard ones
    virtual void setExtraUniforms(ShaderProgram& /*shader*/, int& /*nextUnit*/) {}

private:
    void createParametersFromISF(const std::vector<ModuleParameter>& previous);
    void updatePassTargets(int width, int height);
    // Bind images/audio/pass buffers. Returns next free texture unit.
    int bindTextures(Renderer* renderer, int currentPass);
    void setImageSize(const std::string& name, float w, float h);

    struct PassTarget {
        std::string name;
        bool persistent = false;
        bool useFloat = false;
        int width = 0, height = 0;
        // Persistent buffers ping-pong so a pass can read its previous frame.
        std::unique_ptr<RenderTarget> buffers[2];
        int front = 0;   // buffer holding the latest result

        RenderTarget* read() const { return buffers[front].get(); }
        RenderTarget* write() const { return persistent ? buffers[1 - front].get() : buffers[0].get(); }
    };
    PassTarget* findPassTarget(const std::string& name);
    float lookupVar(const std::string& name);

    ISFShaderData m_isfData;
    std::vector<PassTarget> m_passTargets;
    struct Imported { std::string name; uint32_t tex = 0; int w = 0, h = 0; };
    std::vector<Imported> m_imports;
    int m_frameIndex = 0;   // FRAMEINDEX counts frames since this module started
};

} // namespace Fractal
