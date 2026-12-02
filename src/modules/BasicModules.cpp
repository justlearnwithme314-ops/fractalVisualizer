// BasicModules.cpp - Resolution, DepthTest, InputSelector, Null, Restart

#include "modules/BasicModules.h"
#include "core/GL.h"
#include "core/RenderTarget.h"
#include "core/Renderer.h"
#include "core/Scene.h"

#include <algorithm>
#include <cmath>

namespace Fractal {

// --- Resolution -------------------------------------------------------------

ResolutionModule::ResolutionModule() : Module("Resolution", ModuleCategory::Effect) {
    m_description = "Render the input at Width x Height. Scale on: stretch back to the frame";
    setInputCount(1);
    addInt("Width", 320, 8, 4096);
    addInt("Height", 240, 8, 4096);
    addBool("Scale", true);
}

bool ResolutionModule::initialize(int width, int height) {
    m_frameW = width;
    m_frameH = height;
    return Module::initialize(std::max(8, getInt("Width")), std::max(8, getInt("Height")));
}

void ResolutionModule::render(Renderer* renderer, float) {
    int w = std::clamp(getInt("Width"), 8, 4096);
    int h = std::clamp(getInt("Height"), 8, 4096);
    bool smooth = false;
    if (!m_outputTarget || w != m_curW || h != m_curH) {
        if (!m_outputTarget) m_outputTarget = std::make_unique<RenderTarget>();
        m_outputTarget->create(w, h);
        m_curW = w; m_curH = h;
        m_curSmooth = !smooth;   // force filter update
    }
    if (smooth != m_curSmooth) {
        glBindTexture(GL_TEXTURE_2D, m_outputTarget->getTextureID());
        GLint f = smooth ? GL_LINEAR : GL_NEAREST;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, f);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, f);
        glBindTexture(GL_TEXTURE_2D, 0);
        m_curSmooth = smooth;
    }

    if (!getBool("Scale")) {
        // Keep the frame size; the image is shown at its pixel size in the center
        if (!m_frameTarget || m_frameTarget->getWidth() != m_frameW || m_frameTarget->getHeight() != m_frameH) {
            m_frameTarget = std::make_unique<RenderTarget>();
            m_frameTarget->create(m_frameW, m_frameH);
        }
    }
    m_outputTarget->bind();
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    if (uint32_t in = getInputTexture(0)) renderer->drawTexture(in, 0, 0, w, h, false, true);
    if (!getBool("Scale") && m_frameTarget) {
        m_frameTarget->bind();
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT);
        renderer->drawTexture(m_outputTarget->getTextureID(), (m_frameW - w) / 2, (m_frameH - h) / 2, w, h, false, true);
    }
    RenderTarget::unbind();
}

uint32_t ResolutionModule::shownTexture() const {
    return (!m_parameters.empty() && m_frameTarget && !m_parameters[2].boolValue) ? m_frameTarget->getTextureID() : 0;
}

// --- InputSelector -----------------------------------------------------------

InputSelectorModule::InputSelectorModule() : Module("InputSelector", ModuleCategory::Layer) {
    m_description = "Pick one of 8 inputs";
    setInputCount(8);
    addInt("Index", 0, 0, 7);
}

int InputSelectorModule::getPassthroughInput() const {
    for (const auto& p : m_parameters)
        if (p.name == "Index") return std::clamp(p.intValue, 0, 7);
    return 0;
}

// --- Null -------------------------------------------------------------------------

NullModule::NullModule() : Module("Null", ModuleCategory::Layer) {
    m_description = "Pass the input through unchanged (the text field is a note)";
    setInputCount(1);
    addString("Note", "");
}

// --- Restart ------------------------------------------------------------------

RestartModule::RestartModule() : Module("Restart", ModuleCategory::Special) {
    m_description = "Restart scene time (TIME = 0) on trigger, beat or interval";
    setInputCount(1);
    addEvent("Restart Now");
}

void RestartModule::render(Renderer* renderer, float) {
    m_sinceRestart += renderer->getDeltaTime();
    bool fire = getBool("Restart Now");
    if (fire && m_context.scene) {
        m_context.scene->restart();
        m_sinceRestart = 0.0f;
    }
    resetEvents();
}

MissingModule::MissingModule(const std::string& type, const std::string& savedJson)
    : Module(type + " (missing)", ModuleCategory::Special), m_json(savedJson)
{
    m_typeName = type;
    m_description = "Could not be loaded - kept so the project is saved unchanged";
    setInputCount(8);
}

void MissingModule::render(Renderer*, float) {
    if (!m_outputTarget) return;
    m_outputTarget->clear(0, 0, 0, 0);
}

// --- Output ("Output") ---------------------------------------------------------

OutputModule::OutputModule() : Module("Output", ModuleCategory::Special) {
    m_typeName = "Output";
    m_description = "Scene output: layers all connected inputs (first pin at the back)";
    setInputCount(kMaxInputs);
}

void OutputModule::render(Renderer* renderer, float) {
    if (!m_outputTarget) return;
    const int w = m_outputTarget->getWidth(), h = m_outputTarget->getHeight();
    m_outputTarget->bind();
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    for (int i = 0; i < getInputCount(); i++) {
        if (uint32_t tex = getInputTexture(i)) renderer->drawTexture(tex, 0, 0, w, h, false, true);
    }
    glDisable(GL_BLEND);
    RenderTarget::unbind();
}

// --- MultiMix ------------------------------------------------------------------

MultiMixModule::MultiMixModule() : Module("MultiMix", ModuleCategory::Layer) {
    m_description = "Select between inputs by index (Smooth = crossfade, Repeat = wrap)";
    setInputCount(kMaxInputs);
    addFloat("Index", 0.0f, 0.0f, 16.0f);
    addBool("Smooth", false);
    addBool("Repeat", false);
}

void MultiMixModule::render(Renderer* renderer, float) {
    if (!m_outputTarget) return;
    const int w = m_outputTarget->getWidth(), h = m_outputTarget->getHeight();
    int count = 0;
    for (int i = 0; i < getInputCount(); i++) if (getInputModule(i)) count = i + 1;
    if (auto* p = getParameter("Index")) p->maxValue = float(std::max(1, count - 1));

    m_outputTarget->bind();
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    if (count > 0) {
        float idx = getFloat("Index");
        if (getBool("Repeat")) { idx = std::fmod(idx, float(count)); if (idx < 0) idx += float(count); }
        else idx = std::clamp(idx, 0.0f, float(count - 1));
        int a = int(std::floor(idx));
        float f = idx - float(a);
        int b = getBool("Repeat") ? (a + 1) % count : std::min(a + 1, count - 1);
        glEnable(GL_BLEND);
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        if (!getBool("Smooth") || f < 1e-4f) {
            if (uint32_t t = getInputTexture(a)) renderer->drawTexture(t, 0, 0, w, h, false, true);
        } else {
            if (uint32_t t = getInputTexture(a)) renderer->drawTexture(t, 0, 0, w, h, false, true, 1.0f - f);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE);
            if (uint32_t t = getInputTexture(b)) renderer->drawTexture(t, 0, 0, w, h, false, true, f);
        }
        glDisable(GL_BLEND);
    }
    RenderTarget::unbind();
}

} // namespace Fractal
