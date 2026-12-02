// ISFModule.cpp - ISF shader module (multi-pass, persistent + sized buffers,
//                 IMPORTED images, audio inputs)

#include "modules/ISFModule.h"
#include "core/GL.h"
#include "core/ShaderProgram.h"
#include "core/RenderTarget.h"
#include "core/Renderer.h"
#include "core/TextureManager.h"

#include <iostream>
#include <algorithm>
#include <cmath>

namespace Fractal {

ISFModule::ISFModule(const std::string& name, ModuleCategory category)
    : Module(name, category)
{
    m_typeName = "ISF";
}

ISFModule::~ISFModule() = default;

bool ISFModule::loadFromISF(const std::string& filepath) {
    ISFShaderLoader loader;
    if (!loader.loadFromFile(filepath)) {
        std::cerr << "[ISFModule] Failed to load ISF: " << filepath << std::endl;
        return false;
    }

    auto shader = loader.compile();
    if (!shader) {
        std::cerr << "[ISFModule] Failed to compile ISF shader: " << filepath << std::endl;
        return false;
    }

    std::vector<ModuleParameter> previous = std::move(m_parameters);
    m_isfData = loader.getData();
    m_shader = std::move(shader);
    m_source = filepath;
    m_description = m_isfData.description;

    m_inputNames.clear();
    for (const auto& in : m_isfData.inputs)
        if (in.type == ISFInputType::Image) m_inputNames.push_back(in.label);
    setInputCount(static_cast<int>(m_inputNames.size()));
    createParametersFromISF(previous);

    m_imports.clear();
    for (const auto& im : m_isfData.imports) {
        Imported i;
        i.name = im.name;
        i.tex = TextureManager::getInstance().loadTexture(im.path, &i.w, &i.h);
        m_imports.push_back(i);
    }

    m_passTargets.clear();
    m_frameIndex = 0;
    if (m_outputTarget) updatePassTargets(m_outputTarget->getWidth(), m_outputTarget->getHeight());
    return true;
}

bool ISFModule::reload() {
    if (m_source.empty()) return false;
    return loadFromISF(m_source);
}

void ISFModule::createParametersFromISF(const std::vector<ModuleParameter>& previous) {
    m_parameters.clear();
    for (const auto& input : m_isfData.inputs) {
        ModuleParameter p;
        p.name = input.name;
        p.label = input.label;

        switch (input.type) {
            case ISFInputType::Float:
                p.type = ParameterType::Float;
                p.floatValue = input.defaultValue;
                p.minValue = input.minValue;
                p.maxValue = input.maxValue;
                break;
            case ISFInputType::Long:
                p.type = input.values.empty() ? ParameterType::Int : ParameterType::Enum;
                p.intValue = static_cast<int>(input.defaultValue);
                p.minValue = input.minValue;
                p.maxValue = input.maxValue;
                p.enumValues = input.values;
                p.enumLabels = input.labels;
                break;
            case ISFInputType::Bool:
                p.type = ParameterType::Bool;
                p.boolValue = input.defaultValue > 0.5f;
                break;
            case ISFInputType::Event:
                p.type = ParameterType::Event;
                break;
            case ISFInputType::Color:
                p.type = ParameterType::Color;
                std::copy(std::begin(input.colorDefault), std::end(input.colorDefault), p.colorValue);
                break;
            case ISFInputType::Point2D:
                p.type = ParameterType::Point2D;
                p.pointValue[0] = input.pointDefault[0];
                p.pointValue[1] = input.pointDefault[1];
                if (input.hasRange) {
                    p.pointMin[0] = input.pointMin[0]; p.pointMin[1] = input.pointMin[1];
                    p.pointMax[0] = input.pointMax[0]; p.pointMax[1] = input.pointMax[1];
                } else {
                    // No range given: pixel space of the render size
                    p.pointMin[0] = p.pointMin[1] = 0.0f;
                    p.pointMax[0] = m_outputTarget ? float(m_outputTarget->getWidth()) : 1920.0f;
                    p.pointMax[1] = m_outputTarget ? float(m_outputTarget->getHeight()) : 1080.0f;
                }
                break;
            case ISFInputType::Audio:
            case ISFInputType::AudioFFT:
                // Audio inputs pick which source feeds them ("Source 0" = left, "Source 1" = right)
                p.type = ParameterType::Enum;
                p.enumLabels = {"Source 0", "Source 1"};
                p.enumValues = {0, 1};
                p.minValue = 0; p.maxValue = 1;
                p.notUniform = true;
                break;
            case ISFInputType::Image:
                continue;   // textures, not parameters
        }

        // Keep values/links when reloading the same shader
        for (const auto& old : previous) {
            if (old.name == p.name && old.type == p.type) {
                p.floatValue = old.floatValue;
                p.intValue = old.intValue;
                p.boolValue = old.boolValue;
                std::copy(std::begin(old.colorValue), std::end(old.colorValue), p.colorValue);
                p.pointValue[0] = old.pointValue[0]; p.pointValue[1] = old.pointValue[1];
                p.link = old.link;
            }
        }
        addParameter(p);
    }
}

bool ISFModule::initialize(int width, int height) {
    if (!Module::initialize(width, height)) return false;
    updatePassTargets(width, height);
    return true;
}

void ISFModule::shutdown() {
    m_passTargets.clear();
    Module::shutdown();
}

float ISFModule::lookupVar(const std::string& name) {
    if (name == "WIDTH") return m_outputTarget ? float(m_outputTarget->getWidth()) : 0.0f;
    if (name == "HEIGHT") return m_outputTarget ? float(m_outputTarget->getHeight()) : 0.0f;
    if (auto* p = getParameter(name)) {
        switch (p->type) {
            case ParameterType::Float: return p->floatValue;
            case ParameterType::Int:
            case ParameterType::Enum: return float(p->intValue);
            case ParameterType::Bool: return p->boolValue ? 1.0f : 0.0f;
            default: return 0.0f;
        }
    }
    return 0.0f;
}

void ISFModule::updatePassTargets(int width, int height) {
    for (const auto& pass : m_isfData.passes) {
        if (pass.target.empty()) continue;

        // Size from WIDTH/HEIGHT expressions (e.g. "floor($WIDTH/4.0)")
        int w = width, h = height;
        auto lookup = [this](const std::string& n) { return lookupVar(n); };
        if (!pass.widthExpression.empty()) {
            bool ok = false;
            float v = ISFShaderLoader::evaluateExpression(pass.widthExpression, lookup, &ok);
            if (ok) w = std::clamp(int(v), 1, 8192);
        }
        if (!pass.heightExpression.empty()) {
            bool ok = false;
            float v = ISFShaderLoader::evaluateExpression(pass.heightExpression, lookup, &ok);
            if (ok) h = std::clamp(int(v), 1, 8192);
        }

        PassTarget* pt = findPassTarget(pass.target);
        if (!pt) {
            m_passTargets.emplace_back();
            pt = &m_passTargets.back();
            pt->name = pass.target;
            pt->persistent = pass.persistent;
            pt->useFloat = pass.useFloat;
        } else if (pt->width == w && pt->height == h) {
            continue;
        }

        pt->width = w;
        pt->height = h;
        int count = pt->persistent ? 2 : 1;
        for (int i = 0; i < count; i++) {
            pt->buffers[i] = std::make_unique<RenderTarget>();
            pt->buffers[i]->create(w, h, pass.useFloat);
            pt->buffers[i]->setLabel(pass.target);
        }
    }
}

ISFModule::PassTarget* ISFModule::findPassTarget(const std::string& name) {
    for (auto& pt : m_passTargets)
        if (pt.name == name) return &pt;
    return nullptr;
}

void ISFModule::setImageSize(const std::string& name, float w, float h) {
    m_shader->setVec2("_" + name + "_imgSize", w, h);
    m_shader->setVec4("_" + name + "_imgRect", 0.0f, 0.0f, w, h);
    m_shader->setBool("_" + name + "_flip", false);
}

int ISFModule::bindTextures(Renderer* renderer, int currentPass) {
    int unit = 0;
    int imageIdx = 0;
    const uint32_t black = renderer->getBlackTexture();

    for (const auto& input : m_isfData.inputs) {
        uint32_t tex = 0;
        float w = 1, h = 1;
        switch (input.type) {
            case ISFInputType::Image:
                tex = getInputTexture(imageIdx);
                w = float(std::max(1, getInputWidth(imageIdx)));
                h = float(std::max(1, getInputHeight(imageIdx)));
                if (!tex && m_outputTarget) { w = float(m_outputTarget->getWidth()); h = float(m_outputTarget->getHeight()); }
                imageIdx++;
                break;
            case ISFInputType::AudioFFT: {
                int src = std::clamp(getInt(input.name, 0), 0, AudioFrame::kSources - 1);
                tex = m_audio.sourceFFTTexture[src] ? m_audio.sourceFFTTexture[src] : m_audio.fftTexture;
                w = m_audio.sourceFFT[src] ? float(m_audio.sourceFFT[src]->size()) : 1.0f;
                break;
            }
            case ISFInputType::Audio: {
                int src = std::clamp(getInt(input.name, 0), 0, AudioFrame::kSources - 1);
                tex = m_audio.sourceWaveTexture[src] ? m_audio.sourceWaveTexture[src] : m_audio.waveTexture;
                w = m_audio.sourceWave[src] ? float(m_audio.sourceWave[src]->size()) : 1.0f;
                break;
            }
            default:
                continue;
        }
        glActiveTexture(GL_TEXTURE0 + unit);
        glBindTexture(GL_TEXTURE_2D, tex ? tex : black);
        m_shader->setInt(input.name, unit);
        setImageSize(input.name, w, h);
        unit++;
    }

    for (const auto& im : m_imports) {
        glActiveTexture(GL_TEXTURE0 + unit);
        glBindTexture(GL_TEXTURE_2D, im.tex ? im.tex : black);
        m_shader->setInt(im.name, unit);
        setImageSize(im.name, float(std::max(1, im.w)), float(std::max(1, im.h)));
        unit++;
    }

    // Pass buffers: persistent ones expose last frame's result; a non-persistent
    // buffer being written by the current pass is not bound (feedback loop).
    const std::string& writing =
        (currentPass >= 0 && currentPass < (int)m_isfData.passes.size()) ? m_isfData.passes[currentPass].target : std::string();
    for (const auto& pt : m_passTargets) {
        glActiveTexture(GL_TEXTURE0 + unit);
        if (!pt.persistent && pt.name == writing) {
            glBindTexture(GL_TEXTURE_2D, black);
        } else {
            glBindTexture(GL_TEXTURE_2D, pt.read()->getTextureID());
        }
        m_shader->setInt(pt.name, unit);
        setImageSize(pt.name, float(pt.width), float(pt.height));
        unit++;
    }
    return unit;
}

void ISFModule::render(Renderer* renderer, float time) {
    if (!m_shader || !m_outputTarget || !renderer) return;

    const int width = m_outputTarget->getWidth();
    const int height = m_outputTarget->getHeight();
    updatePassTargets(width, height);   // expressions may depend on parameters

    m_shader->bind();
    syncParametersToShader(*m_shader);
    m_shader->setFloat("BPM", m_audio.bpm);
    m_shader->setFloat("BEAT", m_audio.beat ? 1.0f : 0.0f);
    m_shader->setFloat("BEATPHASE", m_audio.beatPhase);
    m_shader->setFloat("BARPHASE", m_audio.barPhase);
    m_shader->setFloat("audioVolume", m_audio.volume);
    m_shader->setFloat("audioBass", m_audio.bass);
    m_shader->setFloat("audioMid", m_audio.mid);
    m_shader->setFloat("audioTreble", m_audio.high);
    m_shader->setFloat("audioOnset", m_audio.onset);
    m_shader->setFloat("audioCentroid", m_audio.centroid);

    int maxUnit = 0;
    if (m_isfData.passes.empty()) {
        m_outputTarget->bind();
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT);
        m_shader->setISFUniforms(time, renderer->getDeltaTime(), m_frameIndex, width, height, 0);
        int unit = bindTextures(renderer, 0);
        setExtraUniforms(*m_shader, unit);
        maxUnit = unit;
        renderer->drawFullscreenQuad();
    } else {
        RenderTarget* lastWritten = nullptr;
        for (size_t passIdx = 0; passIdx < m_isfData.passes.size(); passIdx++) {
            const ISFPass& pass = m_isfData.passes[passIdx];
            PassTarget* pt = pass.target.empty() ? nullptr : findPassTarget(pass.target);
            RenderTarget* dst = pt ? pt->write() : m_outputTarget.get();

            dst->bind();
            if (!pt || !pt->persistent) {
                glClearColor(0, 0, 0, 0);
                glClear(GL_COLOR_BUFFER_BIT);
            }

            // RENDERSIZE is the size of the buffer this pass draws into
            m_shader->setISFUniforms(time, renderer->getDeltaTime(), m_frameIndex,
                                     dst->getWidth(), dst->getHeight(), static_cast<int>(passIdx));
            int unit = bindTextures(renderer, static_cast<int>(passIdx));
            setExtraUniforms(*m_shader, unit);
            maxUnit = std::max(maxUnit, unit);
            renderer->drawFullscreenQuad();

            if (pt && pt->persistent) pt->front = 1 - pt->front;
            lastWritten = pt ? pt->read() : dst;
        }

        // If the last pass rendered into a named buffer, that buffer is the output
        if (lastWritten && lastWritten != m_outputTarget.get()) {
            m_outputTarget->blitFrom(lastWritten);
        }
    }

    for (int u = 0; u < std::max(maxUnit, 1); u++) {
        glActiveTexture(GL_TEXTURE0 + u);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    glActiveTexture(GL_TEXTURE0);

    m_shader->unbind();
    RenderTarget::unbind();
    resetEvents();
    m_frameIndex++;
}

} // namespace Fractal
