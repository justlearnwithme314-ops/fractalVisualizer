// SceneModules.h - Using a scene inside another scene
//   Scene       (menu "Scenes > name"): renders another scene as a module; its
//               input is handed to SceneInput modules inside that scene.
//   SceneInput : outputs whatever the enclosing Scene module received.

#pragma once

#include "modules/Module.h"

namespace Fractal {

class SceneModule : public Module {
public:
    explicit SceneModule(const std::string& sceneName);
    void render(Renderer* renderer, float time) override;
    const std::string& getSceneName() const { return m_source; }
};

class SceneInputModule : public Module {
public:
    SceneInputModule();
    void render(Renderer* renderer, float time) override;
};

} // namespace Fractal
