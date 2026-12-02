// FractalModule.cpp - Built-in Julia set fractal generator

#include "modules/FractalModule.h"
#include "core/GL.h"
#include "core/ShaderProgram.h"
#include "core/RenderTarget.h"
#include "core/Renderer.h"

#include <iostream>
#include <cmath>

namespace Fractal {

static const char* s_fractalFragSrc = R"(#version 330 core
uniform vec2 RENDERSIZE;
uniform float Iterations;
uniform float Real;
uniform float Imaginary;
uniform float Zoom;
uniform float Center_X;
uniform float Center_Y;
in vec2 isf_FragNormCoord;
out vec4 isf_FragColor;
void main() {
    float aspect = RENDERSIZE.x / RENDERSIZE.y;
    vec2 z = (isf_FragNormCoord - 0.5) * vec2(aspect, 1.0) * 3.0 / max(Zoom, 1e-4) + vec2(Center_X, Center_Y);
    vec2 c = vec2(Real, Imaginary);
    int maxIter = int(clamp(Iterations, 1.0, 1000.0));
    int i;
    for (i = 0; i < maxIter; i++) {
        if (dot(z, z) > 4.0) break;
        z = vec2(z.x * z.x - z.y * z.y, 2.0 * z.x * z.y) + c;
    }
    if (i == maxIter) { isf_FragColor = vec4(0.0, 0.0, 0.0, 1.0); return; }
    float smoothI = float(i) + 1.0 - log2(log2(max(dot(z, z), 1.0001)) * 0.5);
    float v = clamp(smoothI / float(maxIter), 0.0, 1.0);
    isf_FragColor = vec4(vec3(sqrt(v)), 1.0);
}
)";

FractalModule::FractalModule(const std::string& name)
    : Module(name, ModuleCategory::Special)
{
    m_typeName = "Fractal";
    m_description = "Julia set z = z^2 + c with c = Real + i*Imaginary (grayscale; color it with ColorHSB)";
    addFloat("Iterations", 100.0f, 1.0f, 1000.0f);
    addFloat("Real", -1.0f, -2.0f, 2.0f);
    addFloat("Imaginary", 0.0f, -2.0f, 2.0f);
    addFloat("Zoom", 1.0f, 0.01f, 100.0f);
    addFloat("Center_X", 0.0f, -2.0f, 2.0f, "Center X");
    addFloat("Center_Y", 0.0f, -2.0f, 2.0f, "Center Y");
}

FractalModule::~FractalModule() = default;

bool FractalModule::initialize(int width, int height) {
    if (!Module::initialize(width, height)) return false;

    m_shader = std::make_unique<ShaderProgram>();
    if (!m_shader->compileFromSource(ShaderProgram::getDefaultISFVertexShader(), s_fractalFragSrc)) {
        std::cerr << "[FractalModule] Failed to compile fractal shader" << std::endl;
        m_shader.reset();
        return false;
    }
    return true;
}

void FractalModule::render(Renderer* renderer, float time) {
    if (!m_shader || !m_outputTarget || !renderer) return;

    const int w = m_outputTarget->getWidth();
    const int h = m_outputTarget->getHeight();

    m_outputTarget->bind();
    m_shader->bind();
    m_shader->setISFUniforms(time, renderer->getDeltaTime(), renderer->getFrameIndex(), w, h, 0);
    syncParametersToShader(*m_shader);
    renderer->drawFullscreenQuad();
    m_shader->unbind();
    RenderTarget::unbind();
}

} // namespace Fractal
