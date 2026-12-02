// FractalModule.h - Built-in fractal generator (Julia set)

#pragma once

#include "modules/Module.h"

namespace Fractal {

// Built-in Julia set fractal generator. Native (not ISF) so it is always
// available, even when the Modules/ shader library is missing.

class FractalModule : public Module {
public:
    explicit FractalModule(const std::string& name = "Fractal");
    ~FractalModule() override;

    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;

    enum class ColorMode {
        BlackWhite = 0,   // grayscale escape time
        Smooth = 1,       // cosine palette
        AudioReactive = 2 // palette cycles with time, zoom pulses with bass
    };
};

} // namespace Fractal
