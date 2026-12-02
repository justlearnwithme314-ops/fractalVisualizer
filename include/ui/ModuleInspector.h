// ModuleInspector.h - Module details and connection inspector

#pragma once

namespace Fractal {

class Application;
class Module;

// Shows module details (type, ISF info, resolution) and lets you pick the
// source for each input from a dropdown.
class ModuleInspector {
public:
    ModuleInspector();
    ~ModuleInspector();

    void render(Application& app, Module* selected);
};

} // namespace Fractal
