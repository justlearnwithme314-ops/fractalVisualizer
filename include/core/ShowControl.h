// ShowControl.h - Master VJ overrides & custom Keyboard/MIDI bindings for effects, scenes & presets

#pragma once

#include <nlohmann/json_fwd.hpp>
#include <string>
#include <vector>

namespace Fractal {

struct MasterControls {
    float dimmer = 1.0f;      // 0..1 master output brightness
    float speed = 1.0f;       // 0..4 master transport/shader time multiplier
    bool blackout = false;
    bool strobe = false;
    float strobeHz = 12.0f;
    bool freeze = false;
};

struct ControlBinding {
    enum class Action {
        SwitchScene = 0,
        LoadPreset,
        ToggleModulePower,
        ToggleModuleBypass,
        HoldModulePower,
        HoldModuleBypass,
        ToggleBlackout,
        HoldStrobe,
        ToggleFreeze,
        TapTempo,
        NextScene,
        PrevScene
    };

    std::string name;
    Action action = Action::ToggleModuleBypass;
    std::string targetName;   // module name, scene name, or preset name
    int targetIndex = 0;      // scene index or preset slot (0..9)
    int keyCode = 0;          // GLFW key code (0 = unbound)
    int keyMods = 0;          // GLFW_MOD_SHIFT/CONTROL/ALT bitmask
    int midiType = 0;         // 0 = None, 1 = Note, 2 = CC
    int midiChannel = 0;      // 0 = Any, 1..16
    int midiNumber = -1;      // 0..127
};

class ShowControl {
public:
    MasterControls& master() { return m_master; }
    const MasterControls& master() const { return m_master; }

    std::vector<ControlBinding>& bindings() { return m_bindings; }
    const std::vector<ControlBinding>& bindings() const { return m_bindings; }

    nlohmann::json toJSON() const;
    void fromJSON(const nlohmann::json& j);

    static const char* actionName(ControlBinding::Action a);
    static const char* glfwKeyName(int keyCode);
    static std::string formatKeybind(int keyCode, int mods);

private:
    MasterControls m_master;
    std::vector<ControlBinding> m_bindings;
};

} // namespace Fractal
