// LightingDmxPanel.h - Art-Net DMX512 fixture patcher and live universe monitor UI

#pragma once

namespace Fractal {

class Application;

class LightingDmxPanel {
public:
    void render(Application& app, bool& open);

private:
    int m_monitorPage = 0;
};

} // namespace Fractal
