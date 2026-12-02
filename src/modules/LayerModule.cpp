// LayerModule.cpp - ISF layer module (blending 2+ images)

#include "modules/LayerModule.h"

namespace Fractal {

LayerModule::LayerModule(const std::string& name)
    : ISFModule(name, ModuleCategory::Layer)
{
    setInputCount(2);   // replaced by the ISF image input count on load
}

LayerModule::~LayerModule() = default;

} // namespace Fractal
