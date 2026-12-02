// ModuleFactory.h - Creates modules by type id (built-ins and ISF files)

#pragma once

#include <memory>
#include <string>
#include <vector>

namespace Fractal {

class Module;

// One entry in the "Add Module" menu
struct ModuleRegistryEntry {
    std::string name;       // display name
    std::string category;   // menu group ("Color", "Effects2D", ... or ISF folder)
    std::string typeId;     // "ISF" for library shaders, otherwise the built-in name
    std::string path;       // ISF path (typeId == "ISF")
    std::string description;
    bool builtin = false;   // top half of the menu
};

class ModuleFactory {
public:
    // Built-in modules in menu order (Color, Effects2D, Geometry, Layers, Media, Special, Transforms)
    static std::vector<ModuleRegistryEntry> getBuiltins();
    static const std::vector<std::string>& builtinMenus();

    // Scan ISF folders ("Modules", ...) for .fs files
    static std::vector<ModuleRegistryEntry> scanISFModules(const std::vector<std::string>& searchPaths);

    // Create a module (not initialized). source = ISF path / URL / scene name.
    // Requires a current GL context for shader modules.
    static std::unique_ptr<Module> create(const std::string& typeId, const std::string& source = "");
    static std::unique_ptr<Module> create(const ModuleRegistryEntry& entry);

    // Folder holding the built-in shader modules (<exe>/Builtin)
    static std::string builtinShaderDir();
};

} // namespace Fractal
