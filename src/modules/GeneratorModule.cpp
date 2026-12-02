// GeneratorModule.cpp - ISF generator module (no image input)

#include "modules/GeneratorModule.h"

namespace Fractal {

GeneratorModule::GeneratorModule(const std::string& name)
    : ISFModule(name, ModuleCategory::Generator)
{
}

GeneratorModule::~GeneratorModule() = default;

} // namespace Fractal
