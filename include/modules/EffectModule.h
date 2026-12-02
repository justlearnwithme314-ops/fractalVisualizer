// EffectModule.h - ISF-based effect module (processes one input image)

#pragma once

#include "modules/ISFModule.h"

namespace Fractal {

// An EffectModule wraps an ISF shader that takes one "inputImage" and
// produces a modified output. Examples: Contrast, Kaleidoscope, Bloom, Neon.
// Multi-pass effects are supported through the ISF PASSES mechanism.

class EffectModule : public ISFModule {
public:
    explicit EffectModule(const std::string& name = "Effect");
    ~EffectModule() override;
};

} // namespace Fractal
