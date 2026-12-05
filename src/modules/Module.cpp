// Module.cpp - Base module implementation

#include "modules/Module.h"
#include "core/RenderTarget.h"
#include "core/ShaderProgram.h"
#include "core/Renderer.h"
#include "core/Expression.h"

#include <algorithm>
#include <cmath>
#include <random>

namespace Fractal {

const char* linkSourceName(LinkSource s) {
    switch (s) {
        case LinkSource::None:        return "None";
        case LinkSource::Volume:      return "Volume";
        case LinkSource::Bass:        return "Bass";
        case LinkSource::Mid:         return "Mid";
        case LinkSource::Treble:      return "Treble";
        case LinkSource::Beat:        return "Beat";
        case LinkSource::Time:        return "Time (saw)";
        case LinkSource::SineLFO:     return "Sine LFO";
        case LinkSource::Random:      return "Random";
        case LinkSource::Iteration:   return "Iterator";
        case LinkSource::SubBass:     return "Sub (20-60Hz)";
        case LinkSource::LowMid:      return "LowMid (250-500Hz)";
        case LinkSource::HighMid:     return "HighMid (2-4kHz)";
        case LinkSource::Presence:    return "Presence (4-6kHz)";
        case LinkSource::Brilliance:  return "Brilliance (6-12kHz)";
        case LinkSource::Air:         return "Air (12-20kHz)";
        case LinkSource::Onset:       return "Onset (Flux)";
        case LinkSource::Centroid:    return "Spectral Centroid";
        case LinkSource::BeatPhase:   return "Beat Phase";
        case LinkSource::BarPhase:    return "Bar Phase";
        case LinkSource::TriangleLFO: return "Triangle LFO";
        case LinkSource::SquareLFO:   return "Square LFO";
        case LinkSource::NoiseLFO:    return "Noise LFO";
        case LinkSource::Expression:  return "Expression (=...)";
        case LinkSource::MidiCC:      return "MIDI CC";
        case LinkSource::MidiNote:    return "MIDI Note";
        case LinkSource::OSC:         return "OSC Address";
        case LinkSource::Macro1:      return "Macro 1";
        case LinkSource::Macro2:      return "Macro 2";
        case LinkSource::Macro3:      return "Macro 3";
        case LinkSource::Macro4:      return "Macro 4";
        case LinkSource::Macro5:      return "Macro 5";
        case LinkSource::Macro6:      return "Macro 6";
        case LinkSource::Macro7:      return "Macro 7";
        case LinkSource::Macro8:      return "Macro 8";
        case LinkSource::XY1X:        return "XY Pad 1 X";
        case LinkSource::XY1Y:        return "XY Pad 1 Y";
        case LinkSource::XY2X:        return "XY Pad 2 X";
        case LinkSource::XY2Y:        return "XY Pad 2 Y";
        case LinkSource::ImageLuma:     return "Image Luminance";
        case LinkSource::ImageMotion:   return "Image Motion";
        case LinkSource::MidiVelocity:  return "MIDI Velocity";
        case LinkSource::MidiPitchBend: return "MIDI Pitch Bend";
        case LinkSource::MidiNoteGate:  return "MIDI Note Gate";
        case LinkSource::Serial1:       return "Serial In 1";
        case LinkSource::Serial2:       return "Serial In 2";
        case LinkSource::Serial3:       return "Serial In 3";
        case LinkSource::Serial4:       return "Serial In 4";
        case LinkSource::MouseX:        return "Mouse X";
        case LinkSource::MouseY:        return "Mouse Y";
        case LinkSource::GamepadLX:     return "Gamepad Left X";
        case LinkSource::GamepadLY:     return "Gamepad Left Y";
        case LinkSource::GamepadRX:     return "Gamepad Right X";
        case LinkSource::GamepadRY:     return "Gamepad Right Y";
        case LinkSource::GamepadLT:     return "Gamepad Left Trig";
        case LinkSource::GamepadRT:     return "Gamepad Right Trig";
        case LinkSource::Func1:         return "Math Func 1";
        case LinkSource::Func2:         return "Math Func 2";
        case LinkSource::Func3:         return "Math Func 3";
        case LinkSource::Func4:         return "Math Func 4";
        case LinkSource::Count:         break;
    }
    return "?";
}

Module::Module(const std::string& name, ModuleCategory category)
    : m_name(name)
    , m_category(category)
{
}

Module::~Module() = default;

const char* Module::categoryToString(ModuleCategory cat) {
    switch (cat) {
        case ModuleCategory::Generator: return "Generator";
        case ModuleCategory::Effect:    return "Effect";
        case ModuleCategory::Layer:     return "Layer";
        case ModuleCategory::Geometry:  return "Geometry";
        case ModuleCategory::Transform: return "Transform";
        case ModuleCategory::Media:     return "Media";
        case ModuleCategory::Special:   return "Special";
        case ModuleCategory::Color:     return "Color";
    }
    return "Unknown";
}

bool Module::initialize(int width, int height) {
    m_outputTarget = std::make_unique<RenderTarget>();
    if (!m_outputTarget->create(width, height)) {
        m_outputTarget.reset();
        return false;
    }
    m_outputTarget->setLabel(m_name);
    m_initialized = true;
    return true;
}

void Module::shutdown() {
    m_shader.reset();
    m_outputTarget.reset();
    m_initialized = false;
}

uint32_t Module::getOutputTexture() const {
    return m_outputTarget ? m_outputTarget->getTextureID() : 0;
}

int Module::getOutputWidth() const {
    return m_outputTarget ? m_outputTarget->getWidth() : 0;
}

int Module::getOutputHeight() const {
    return m_outputTarget ? m_outputTarget->getHeight() : 0;
}

// --- parameter helpers -------------------------------------------------------

ModuleParameter& Module::addParameter(const ModuleParameter& param) {
    m_parameters.push_back(param);
    return m_parameters.back();
}

ModuleParameter& Module::addFloat(const std::string& name, float value, float mn, float mx, const std::string& label) {
    ModuleParameter p;
    p.name = name; p.label = label; p.type = ParameterType::Float;
    p.floatValue = value; p.minValue = mn; p.maxValue = mx;
    return addParameter(p);
}

ModuleParameter& Module::addInt(const std::string& name, int value, int mn, int mx, const std::string& label) {
    ModuleParameter p;
    p.name = name; p.label = label; p.type = ParameterType::Int;
    p.intValue = value; p.minValue = float(mn); p.maxValue = float(mx);
    return addParameter(p);
}

ModuleParameter& Module::addBool(const std::string& name, bool value, const std::string& label) {
    ModuleParameter p;
    p.name = name; p.label = label; p.type = ParameterType::Bool;
    p.boolValue = value;
    return addParameter(p);
}

ModuleParameter& Module::addColor(const std::string& name, float r, float g, float b, float a, const std::string& label) {
    ModuleParameter p;
    p.name = name; p.label = label; p.type = ParameterType::Color;
    p.colorValue[0] = r; p.colorValue[1] = g; p.colorValue[2] = b; p.colorValue[3] = a;
    return addParameter(p);
}

ModuleParameter& Module::addEnum(const std::string& name, int value, const std::vector<std::string>& labels, const std::string& label) {
    ModuleParameter p;
    p.name = name; p.label = label; p.type = ParameterType::Enum;
    p.intValue = value;
    p.enumLabels = labels;
    for (int i = 0; i < static_cast<int>(labels.size()); i++) p.enumValues.push_back(i);
    p.minValue = 0; p.maxValue = float(labels.empty() ? 0 : labels.size() - 1);
    return addParameter(p);
}

ModuleParameter& Module::addString(const std::string& name, const std::string& value, const std::string& label) {
    ModuleParameter p;
    p.name = name; p.label = label; p.type = ParameterType::String;
    p.stringValue = value;
    return addParameter(p);
}

ModuleParameter& Module::addFile(const std::string& name, const std::string& filter, const std::string& label) {
    ModuleParameter p;
    p.name = name; p.label = label; p.type = ParameterType::File;
    p.fileFilter = filter;
    return addParameter(p);
}

ModuleParameter& Module::addFolder(const std::string& name, const std::string& label) {
    ModuleParameter p;
    p.name = name; p.label = label; p.type = ParameterType::Folder;
    return addParameter(p);
}

ModuleParameter& Module::addEvent(const std::string& name, const std::string& label) {
    ModuleParameter p;
    p.name = name; p.label = label; p.type = ParameterType::Event;
    return addParameter(p);
}

ModuleParameter* Module::getParameter(const std::string& name) {
    for (auto& p : m_parameters) {
        if (p.name == name) return &p;
    }
    return nullptr;
}

float Module::getFloat(const std::string& name, float def) {
    auto* p = getParameter(name);
    if (!p) return def;
    if (p->type == ParameterType::Int || p->type == ParameterType::Enum) return float(p->intValue);
    if (p->type == ParameterType::Bool) return p->boolValue ? 1.0f : 0.0f;
    return p->floatValue;
}

int Module::getInt(const std::string& name, int def) {
    auto* p = getParameter(name);
    if (!p) return def;
    if (p->type == ParameterType::Float) return int(std::lround(p->floatValue));
    return p->intValue;
}

bool Module::getBool(const std::string& name, bool def) {
    auto* p = getParameter(name);
    if (!p) return def;
    if (p->type == ParameterType::Event) return p->eventTriggered;
    return p->boolValue;
}

const std::string& Module::getString(const std::string& name) {
    static const std::string empty;
    auto* p = getParameter(name);
    return p ? p->stringValue : empty;
}

// --- links ---------------------------------------------------------------------

static float noise1D(float x) {
    float i = std::floor(x);
    float f = x - i;
    float u = f * f * (3.0f - 2.0f * f);
    auto h = [](float k) {
        float s = std::sin(k * 127.1f + 311.7f) * 43758.5453f;
        return s - std::floor(s);
    };
    return h(i) * (1.0f - u) + h(i + 1.0f) * u;
}

void Module::updateLinks(const AudioFrame& audio, float dt) {
    static std::mt19937 rng(1234);
    static std::uniform_real_distribution<float> uni(0.0f, 1.0f);

    for (auto& p : m_parameters) {
        ParameterLink& l = p.link;
        if (!l.active() || !p.isLinkable()) continue;

        if (l.source == LinkSource::Expression) {
            ExprContext ctx;
            ctx.audio = &audio;
            ctx.lo = p.minValue;
            ctx.hi = p.maxValue;
            ctx.current = p.floatValue;
            ctx.iteration = s_iteration.value();
            float target = 0.0f;
            if (Expression::evaluate(l.expression, ctx, target, l.exprError)) {
                if (l.invert) target = (p.maxValue + p.minValue) - target;
                float norm = (p.maxValue > p.minValue)
                    ? std::clamp((target - p.minValue) / (p.maxValue - p.minValue), 0.0f, 1.0f)
                    : std::clamp(target, 0.0f, 1.0f);
                l.lastSignal = norm;
                switch (p.type) {
                    case ParameterType::Float: {
                        float k = std::clamp(l.smoothing, 0.0f, 0.99f);
                        p.floatValue = p.floatValue * k + target * (1.0f - k);
                        break;
                    }
                    case ParameterType::Int: p.intValue = int(std::lround(target)); break;
                    case ParameterType::Enum:
                        if (!p.enumValues.empty()) {
                            int idx = std::clamp(int(std::lround(target)), 0, int(p.enumValues.size()) - 1);
                            p.intValue = p.enumValues[idx];
                        }
                        break;
                    case ParameterType::Bool: p.boolValue = target > 0.5f; break;
                    case ParameterType::Event:
                        if (target > 0.5f && l.randomTimer <= 0.5f) p.eventTriggered = true;
                        l.randomTimer = target;
                        break;
                    default: break;
                }
            }
            continue;
        }

        auto lfoPhase = [&]() {
            if (l.bpmSync) {
                float ph = std::fmod(audio.beats * l.speed, 1.0f);
                return ph < 0.0f ? ph + 1.0f : ph;
            }
            l.randomTimer = std::fmod(l.randomTimer + dt * l.speed, 1.0f);
            if (l.randomTimer < 0.0f) l.randomTimer += 1.0f;
            return l.randomTimer;
        };

        float s = 0.0f;
        switch (l.source) {
            case LinkSource::Volume:     s = audio.volume; break;
            case LinkSource::Bass:       s = audio.bass; break;
            case LinkSource::Mid:        s = audio.mid; break;
            case LinkSource::Treble:     s = audio.high; break;
            case LinkSource::SubBass:    s = audio.bands[0]; break;
            case LinkSource::LowMid:     s = audio.bands[2]; break;
            case LinkSource::HighMid:    s = audio.bands[4]; break;
            case LinkSource::Presence:   s = audio.bands[5]; break;
            case LinkSource::Brilliance: s = audio.bands[6]; break;
            case LinkSource::Air:        s = audio.bands[7]; break;
            case LinkSource::Onset:      s = audio.onset; break;
            case LinkSource::Centroid:   s = audio.centroid; break;
            case LinkSource::BeatPhase:  s = audio.beatPhase; break;
            case LinkSource::BarPhase:   s = audio.barPhase; break;
            case LinkSource::Beat:
                l.state = audio.beat ? 1.0f : std::max(0.0f, l.state - dt * 4.0f);
                s = l.state;
                break;
            case LinkSource::Time:
                if (l.bpmSync) {
                    float ph = std::fmod(audio.beats * l.speed, 1.0f);
                    s = ph < 0.0f ? ph + 1.0f : ph;
                } else {
                    l.state = std::fmod(l.state + dt * l.speed, 1.0f);
                    if (l.state < 0) l.state += 1.0f;
                    s = l.state;
                }
                break;
            case LinkSource::SineLFO:     s = 0.5f + 0.5f * std::sin(lfoPhase() * 6.2831853f); break;
            case LinkSource::TriangleLFO: { float ph = lfoPhase(); s = 1.0f - std::fabs(2.0f * ph - 1.0f); break; }
            case LinkSource::SquareLFO:   s = lfoPhase() < 0.5f ? 1.0f : 0.0f; break;
            case LinkSource::NoiseLFO: {
                float pos = l.bpmSync ? (audio.beats * l.speed) : (audio.transportTime * l.speed);
                s = noise1D(pos);
                break;
            }
            case LinkSource::Random:
                if (l.bpmSync) {
                    int step = int(std::floor(audio.beats * std::max(0.01f, l.speed)));
                    if (step != int(l.randomTimer)) { l.randomTimer = float(step); l.state = uni(rng); }
                } else {
                    l.randomTimer += dt * l.speed;
                    if (l.randomTimer >= 1.0f) { l.randomTimer = 0.0f; l.state = uni(rng); }
                }
                s = l.state;
                break;
            case LinkSource::Iteration:   s = s_iteration.value(); break;
            case LinkSource::MidiCC:      s = (audio.midiCC && l.midiCC >= 0 && l.midiCC < 128) ? audio.midiCC[l.midiCC] : 0.0f; break;
            case LinkSource::MidiNote:    s = audio.midiNote; break;
            case LinkSource::OSC:         s = audio.oscLookup ? audio.oscLookup(l.oscAddress) : 0.0f; break;
            case LinkSource::Macro1:      s = audio.macros[0]; break;
            case LinkSource::Macro2:      s = audio.macros[1]; break;
            case LinkSource::Macro3:      s = audio.macros[2]; break;
            case LinkSource::Macro4:      s = audio.macros[3]; break;
            case LinkSource::Macro5:      s = audio.macros[4]; break;
            case LinkSource::Macro6:      s = audio.macros[5]; break;
            case LinkSource::Macro7:      s = audio.macros[6]; break;
            case LinkSource::Macro8:      s = audio.macros[7]; break;
            case LinkSource::XY1X:        s = audio.xyPad[0][0]; break;
            case LinkSource::XY1Y:        s = audio.xyPad[0][1]; break;
            case LinkSource::XY2X:        s = audio.xyPad[1][0]; break;
            case LinkSource::XY2Y:        s = audio.xyPad[1][1]; break;
            case LinkSource::ImageLuma:     s = audio.imageLuma; break;
            case LinkSource::ImageMotion:   s = audio.imageMotion; break;
            case LinkSource::MidiVelocity:  s = audio.midiVelocity; break;
            case LinkSource::MidiPitchBend: s = audio.midiPitchBend; break;
            case LinkSource::MidiNoteGate:  s = audio.midiNoteGate; break;
            case LinkSource::Serial1:       s = audio.serialIn[0]; break;
            case LinkSource::Serial2:       s = audio.serialIn[1]; break;
            case LinkSource::Serial3:       s = audio.serialIn[2]; break;
            case LinkSource::Serial4:       s = audio.serialIn[3]; break;
            case LinkSource::MouseX:        s = audio.mouseX; break;
            case LinkSource::MouseY:        s = audio.mouseY; break;
            case LinkSource::GamepadLX:     s = audio.gamepadAxes[0]; break;
            case LinkSource::GamepadLY:     s = audio.gamepadAxes[1]; break;
            case LinkSource::GamepadRX:     s = audio.gamepadAxes[2]; break;
            case LinkSource::GamepadRY:     s = audio.gamepadAxes[3]; break;
            case LinkSource::GamepadLT:     s = audio.gamepadAxes[4]; break;
            case LinkSource::GamepadRT:     s = audio.gamepadAxes[5]; break;
            case LinkSource::Func1:         s = audio.funcGen[0]; break;
            case LinkSource::Func2:         s = audio.funcGen[1]; break;
            case LinkSource::Func3:         s = audio.funcGen[2]; break;
            case LinkSource::Func4:         s = audio.funcGen[3]; break;
            default: break;
        }

        s = std::clamp(s, 0.0f, 1.0f);
        if (l.invert) s = 1.0f - s;
        if (std::fabs(l.curve - 1.0f) > 1e-3f) s = std::pow(s, std::clamp(l.curve, 0.1f, 5.0f));
        l.lastSignal = s;

        float target = l.min + (l.max - l.min) * s;
        switch (p.type) {
            case ParameterType::Float: {
                float k = std::clamp(l.smoothing, 0.0f, 0.99f);
                p.floatValue = p.floatValue * k + target * (1.0f - k);
                break;
            }
            case ParameterType::Int:
                p.intValue = int(std::lround(target));
                break;
            case ParameterType::Enum:
                if (!p.enumValues.empty()) {
                    int idx = std::clamp(int(std::lround(target)), 0, int(p.enumValues.size()) - 1);
                    p.intValue = p.enumValues[idx];
                }
                break;
            case ParameterType::Bool:
                p.boolValue = target > 0.5f;
                break;
            case ParameterType::Event:
                if (target > 0.5f && l.randomTimer <= 0.5f) p.eventTriggered = true;   // rising edge
                l.randomTimer = target;
                break;
            default: break;
        }
    }
}

// --- inputs --------------------------------------------------------------------

void Module::setInputCount(int count) {
    m_inputs.resize(static_cast<size_t>(count < 0 ? 0 : count));
}

void Module::setInputTexture(int index, uint32_t textureID, int width, int height) {
    if (index >= 0 && index < static_cast<int>(m_inputs.size())) {
        m_inputs[index].textureID = textureID;
        m_inputs[index].width = width;
        m_inputs[index].height = height;
    }
}

uint32_t Module::getInputTexture(int index) const {
    if (index >= 0 && index < static_cast<int>(m_inputs.size())) return m_inputs[index].textureID;
    return 0;
}

int Module::getInputWidth(int index) const {
    if (index >= 0 && index < static_cast<int>(m_inputs.size())) return m_inputs[index].width;
    return 0;
}

int Module::getInputHeight(int index) const {
    if (index >= 0 && index < static_cast<int>(m_inputs.size())) return m_inputs[index].height;
    return 0;
}

std::string Module::getInputName(int index) const {
    if (index >= 0 && index < static_cast<int>(m_inputNames.size())) return m_inputNames[index];
    return "Input " + std::to_string(index + 1);
}

void Module::clearInputTextures() {
    for (auto& in : m_inputs) in = InputSlot{};
    for (auto& m : m_inputModules) m = nullptr;
}

IterationState Module::s_iteration;

void Module::applyIterationLinks() {
    bool any = false;
    for (const auto& p : m_parameters) if (p.link.source == LinkSource::Iteration) any = true;
    if (!any) return;
    AudioFrame none;
    for (auto& p : m_parameters) {
        if (p.link.source != LinkSource::Iteration || !p.isLinkable()) continue;
        float target = p.link.min + (p.link.max - p.link.min) * std::clamp(s_iteration.value(), 0.0f, 1.0f);
        switch (p.type) {
            case ParameterType::Float: p.floatValue = target; break;
            case ParameterType::Int: p.intValue = int(std::lround(target)); break;
            case ParameterType::Bool: p.boolValue = target > 0.5f; break;
            default: break;
        }
    }
}

void Module::setInputModule(int index, Module* m) {
    if (index < 0) return;
    if (int(m_inputModules.size()) <= index) m_inputModules.resize(size_t(index) + 1, nullptr);
    m_inputModules[index] = m;
}

Module* Module::getInputModule(int index) const {
    return (index >= 0 && index < int(m_inputModules.size())) ? m_inputModules[index] : nullptr;
}

bool Module::providesGeometry() const {
    if (!m_powered) return false;
    if (isGeometrySource()) return true;
    if (!passesGeometry()) return false;
    // Pass-through modules also carry plain images (drawn as a card)
    Module* in = getInputModule(0);
    return in && in != this && (in->providesGeometry() || getInputTexture(0) != 0);
}

bool Module::drawInputGeometry(Renderer* renderer, int index, GeoState state, float time) {
    Module* in = getInputModule(index);
    if (!in || !in->providesGeometry()) return false;
    in->drawGeometry(renderer, state, time);
    return true;
}

void Module::syncParametersToShader(ShaderProgram& shader) {
    for (const auto& p : m_parameters) {
        if (p.notUniform) continue;
        switch (p.type) {
            case ParameterType::Float:
                shader.setFloat(p.name, p.floatValue); break;
            case ParameterType::Int:
            case ParameterType::Enum:
                shader.setInt(p.name, p.intValue); break;
            case ParameterType::Bool:
                shader.setBool(p.name, p.boolValue); break;
            case ParameterType::Event:
                shader.setBool(p.name, p.eventTriggered); break;
            case ParameterType::Color:
                shader.setVec4(p.name, p.colorValue[0], p.colorValue[1], p.colorValue[2], p.colorValue[3]); break;
            case ParameterType::Point2D:
                shader.setVec2(p.name, p.pointValue[0], p.pointValue[1]); break;
            case ParameterType::String:
            case ParameterType::File:
            case ParameterType::Folder:
                break;
        }
    }
}

void Module::resetEvents() {
    for (auto& p : m_parameters) p.eventTriggered = false;
}

} // namespace Fractal
