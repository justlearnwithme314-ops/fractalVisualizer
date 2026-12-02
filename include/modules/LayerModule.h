// LayerModule.h - ISF-based layer/compositor module (blends multiple inputs)

#pragma once

#include "modules/ISFModule.h"

namespace Fractal {

// A LayerModule wraps an ISF shader that takes two or more image inputs and
// composites them together. Examples: Blend (with many blend modes), Mix, Mask.

class LayerModule : public ISFModule {
public:
    explicit LayerModule(const std::string& name = "Layer");
    ~LayerModule() override;
};

} // namespace Fractal
