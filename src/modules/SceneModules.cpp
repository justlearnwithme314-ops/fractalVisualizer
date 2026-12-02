// SceneModules.cpp - Scene-in-scene and SceneInput

#include "modules/SceneModules.h"
#include "core/GL.h"
#include "core/RenderTarget.h"
#include "core/Renderer.h"
#include "core/Scene.h"

namespace Fractal {

static constexpr int kMaxSceneNesting = 4;

SceneModule::SceneModule(const std::string& sceneName) : Module(sceneName.empty() ? "Scene" : sceneName, ModuleCategory::Special) {
    m_source = sceneName;
    m_description = "Renders another scene";
    setInputCount(1);
    m_inputNames = {"Scene input"};
}

void SceneModule::render(Renderer* renderer, float) {
    if (!m_outputTarget) return;
    const int w = m_outputTarget->getWidth(), h = m_outputTarget->getHeight();

    Scene* target = m_context.findScene ? m_context.findScene(m_source) : nullptr;
    uint32_t tex = 0;
    if (target && target != m_context.scene && m_context.nestingDepth < kMaxSceneNesting) {
        RenderContext child = m_context;
        child.nestingDepth++;
        child.sceneInputTexture = getInputTexture(0);
        child.sceneInputWidth = getInputWidth(0);
        child.sceneInputHeight = getInputHeight(0);
        target->render(renderer, m_audio, child);
        tex = target->getOutputTexture();
    }

    // Copy: the nested scene's textures may be re-rendered by another reference
    m_outputTarget->bind();
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    if (tex) renderer->drawTexture(tex, 0, 0, w, h, false, true);
    RenderTarget::unbind();
}

SceneInputModule::SceneInputModule() : Module("SceneInput", ModuleCategory::Special) {
    m_description = "Input of this scene when it is used as a module elsewhere";
}

void SceneInputModule::render(Renderer* renderer, float) {
    if (!m_outputTarget) return;
    m_outputTarget->bind();
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    if (m_context.sceneInputTexture) {
        renderer->drawTexture(m_context.sceneInputTexture, 0, 0,
                              m_outputTarget->getWidth(), m_outputTarget->getHeight(), false, true);
    }
    RenderTarget::unbind();
}

} // namespace Fractal
