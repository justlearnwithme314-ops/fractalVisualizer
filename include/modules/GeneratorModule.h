// GeneratorModule.h - ISF-based generator module (no input, produces output)

#pragma once

#include "modules/ISFModule.h"

namespace Fractal {

// A GeneratorModule wraps an ISF shader that takes no image input.
// It generates visuals purely from its parameters and built-in uniforms
// (TIME, RENDERSIZE, etc.). Audio-reactive generators (FFT Spectrogram,
// FFT Color Lines) also use this class, with audioFFT/audio inputs mapped
// to the analyzer's textures.

class GeneratorModule : public ISFModule {
public:
    explicit GeneratorModule(const std::string& name = "Generator");
    ~GeneratorModule() override;
};

} // namespace Fractal
