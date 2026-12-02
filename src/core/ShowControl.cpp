// ShowControl.cpp - ShowControl serialization and key name helpers

#include "core/ShowControl.h"

#include <GLFW/glfw3.h>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cstdio>

using json = nlohmann::json;

namespace Fractal {

const char* ShowControl::actionName(ControlBinding::Action a) {
    switch (a) {
        case ControlBinding::Action::SwitchScene:        return "Switch Scene";
        case ControlBinding::Action::LoadPreset:         return "Load Preset Slot";
        case ControlBinding::Action::ToggleModulePower:  return "Toggle Effect Power";
        case ControlBinding::Action::ToggleModuleBypass: return "Toggle Effect Bypass";
        case ControlBinding::Action::HoldModulePower:    return "Hold Effect Power";
        case ControlBinding::Action::HoldModuleBypass:   return "Hold Effect Bypass";
        case ControlBinding::Action::ToggleBlackout:     return "Toggle Blackout";
        case ControlBinding::Action::HoldStrobe:         return "Hold Strobe";
        case ControlBinding::Action::ToggleFreeze:       return "Toggle Freeze";
        case ControlBinding::Action::TapTempo:           return "Tap Tempo";
        case ControlBinding::Action::NextScene:          return "Next Scene";
        case ControlBinding::Action::PrevScene:          return "Prev Scene";
    }
    return "?";
}

const char* ShowControl::glfwKeyName(int k) {
    if (k >= GLFW_KEY_A && k <= GLFW_KEY_Z) {
        static char buf[26][2];
        int i = k - GLFW_KEY_A;
        buf[i][0] = char('A' + i); buf[i][1] = '\0';
        return buf[i];
    }
    if (k >= GLFW_KEY_0 && k <= GLFW_KEY_9) {
        static char buf[10][2];
        int i = k - GLFW_KEY_0;
        buf[i][0] = char('0' + i); buf[i][1] = '\0';
        return buf[i];
    }
    if (k >= GLFW_KEY_F1 && k <= GLFW_KEY_F12) {
        static char buf[12][4];
        int i = k - GLFW_KEY_F1;
        std::snprintf(buf[i], sizeof(buf[i]), "F%d", i + 1);
        return buf[i];
    }
    switch (k) {
        case 0: return "(None)";
        case GLFW_KEY_SPACE: return "Space";
        case GLFW_KEY_LEFT_BRACKET: return "[";
        case GLFW_KEY_RIGHT_BRACKET: return "]";
        case GLFW_KEY_PAGE_UP: return "PgUp";
        case GLFW_KEY_PAGE_DOWN: return "PgDn";
        case GLFW_KEY_HOME: return "Home";
        case GLFW_KEY_END: return "End";
        case GLFW_KEY_UP: return "Up";
        case GLFW_KEY_DOWN: return "Down";
        case GLFW_KEY_LEFT: return "Left";
        case GLFW_KEY_RIGHT: return "Right";
        case GLFW_KEY_ENTER: return "Enter";
        case GLFW_KEY_BACKSPACE: return "Bksp";
        case GLFW_KEY_COMMA: return ",";
        case GLFW_KEY_PERIOD: return ".";
        case GLFW_KEY_SLASH: return "/";
        case GLFW_KEY_SEMICOLON: return ";";
        case GLFW_KEY_APOSTROPHE: return "'";
        case GLFW_KEY_MINUS: return "-";
        case GLFW_KEY_EQUAL: return "=";
        case GLFW_KEY_GRAVE_ACCENT: return "`";
        default: {
            const char* n = glfwGetKeyName(k, 0);
            return n ? n : "Key";
        }
    }
}

std::string ShowControl::formatKeybind(int keyCode, int mods) {
    if (keyCode == 0) return "(None)";
    std::string s;
    if (mods & GLFW_MOD_CONTROL) s += "Ctrl+";
    if (mods & GLFW_MOD_ALT) s += "Alt+";
    if (mods & GLFW_MOD_SHIFT) s += "Shift+";
    s += glfwKeyName(keyCode);
    return s;
}

json ShowControl::toJSON() const {
    json j;
    j["dimmer"] = m_master.dimmer;
    j["speed"] = m_master.speed;
    j["strobeHz"] = m_master.strobeHz;
    json arr = json::array();
    for (const auto& b : m_bindings) {
        arr.push_back({
            {"name", b.name},
            {"action", int(b.action)},
            {"targetName", b.targetName},
            {"targetIndex", b.targetIndex},
            {"keyCode", b.keyCode},
            {"keyMods", b.keyMods},
            {"midiType", b.midiType},
            {"midiChannel", b.midiChannel},
            {"midiNumber", b.midiNumber}
        });
    }
    j["bindings"] = arr;
    return j;
}

void ShowControl::fromJSON(const json& j) {
    m_bindings.clear();
    if (!j.is_object()) return;
    m_master.dimmer = std::clamp(j.value("dimmer", 1.0f), 0.0f, 1.0f);
    m_master.speed = std::clamp(j.value("speed", 1.0f), 0.0f, 4.0f);
    m_master.strobeHz = std::clamp(j.value("strobeHz", 12.0f), 1.0f, 30.0f);
    if (j.contains("bindings") && j["bindings"].is_array()) {
        for (const auto& jb : j["bindings"]) {
            ControlBinding b;
            b.name = jb.value("name", "");
            b.action = ControlBinding::Action(std::clamp(jb.value("action", 0), 0, int(ControlBinding::Action::PrevScene)));
            b.targetName = jb.value("targetName", "");
            b.targetIndex = jb.value("targetIndex", 0);
            b.keyCode = jb.value("keyCode", 0);
            b.keyMods = jb.value("keyMods", 0);
            b.midiType = jb.value("midiType", 0);
            b.midiChannel = jb.value("midiChannel", 0);
            b.midiNumber = jb.value("midiNumber", -1);
            m_bindings.push_back(std::move(b));
        }
    }
}

} // namespace Fractal
