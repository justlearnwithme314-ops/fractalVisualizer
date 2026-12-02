// EffectModule.cpp - ISF effect module (requires inputImage)

#include "modules/EffectModule.h"

namespace Fractal {

EffectModule::EffectModule(const std::string& name)
    : ISFModule(name, ModuleCategory::Effect)
{
    setInputCount(1);   // replaced by the ISF image input count on load
}

EffectModule::~EffectModule() = default;

} // namespace Fractal
