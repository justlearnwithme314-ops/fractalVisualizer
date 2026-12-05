// EqFuncPanel.h - 8-Band Audio Equalizer, Quick Router & Custom Math Function Generators

#pragma once

namespace Fractal {

class Application;

class EqFuncPanel {
public:
    void render(Application& app, bool& open);

private:
    void renderEqTab(Application& app);
    void renderFuncTab(Application& app);

    int m_routeSourceIdx = 0;
    int m_routeModIdx = 0;
    int m_routeParamIdx = 0;
    float m_routeMin = 0.0f;
    float m_routeMax = 1.0f;
    float m_routeSmooth = 0.15f;
    int m_funcLinkParamIdx[4] = {0, 0, 0, 0};
};

} // namespace Fractal
