// Module.h - Base class for all visual processing modules

#pragma once

#include <string>
#include <vector>
#include <memory>
#include <cstdint>
#include <functional>

#include "core/MathUtil.h"

namespace Fractal {

class ShaderProgram;
class RenderTarget;
class Renderer;
class Scene;

// Parameter widget/uniform type
enum class ParameterType {
    Float,      // slider / drag
    Int,        // int slider
    Bool,       // checkbox
    Color,      // RGBA picker
    Point2D,    // 2D drag
    Enum,       // dropdown (ISF long with VALUES/LABELS)
    Event,      // momentary button (true for one frame)
    String,     // free text (Text module, URLs, OSC address...)
    File,       // file path with a browse button
    Folder      // folder path with a browse button
};

// What drives a linked parameter (the "chain" button next to every parameter)
enum class LinkSource {
    None = 0,
    Volume,      // RMS level of the input
    Bass,
    Mid,
    Treble,
    Beat,        // 1 on a beat, decays to 0
    Time,        // sawtooth 0..1 at `speed` Hz
    SineLFO,     // sine 0..1 at `speed` Hz
    Random,      // new random value `speed` times per second
    Iteration,   // index of the current Iterator pass, 0..1
    SubBass,     // 20-60 Hz
    LowMid,      // 250-500 Hz
    HighMid,     // 2-4 kHz
    Presence,    // 4-6 kHz
    Brilliance,  // 6-12 kHz
    Air,         // 12-20 kHz
    Onset,       // positive spectral flux
    Centroid,    // normalized spectral centroid
    BeatPhase,   // 0..1 phase within current beat
    BarPhase,    // 0..1 phase within 4-beat bar
    TriangleLFO, // triangle 0..1 at `speed`
    SquareLFO,   // square 0..1 at `speed`
    NoiseLFO,    // smooth 1D value noise 0..1 at `speed`
    Expression,  // inline algebraic expression (=...)
    MidiCC,      // MIDI CC 0..127
    MidiNote,    // last MIDI Note (0..1)
    OSC,         // incoming OSC address float
    Macro1, Macro2, Macro3, Macro4, Macro5, Macro6, Macro7, Macro8,
    XY1X, XY1Y, XY2X, XY2Y,
    ImageLuma,   // average frame luminance from ImageAnalyze
    ImageMotion, // frame-to-frame motion from ImageAnalyze
    MidiVelocity,  // velocity of active MIDI note (0..1)
    MidiPitchBend, // MIDI pitch bend (0..1, 0.5 center)
    MidiNoteGate,  // 1.0 while any MIDI note is held
    Serial1,       // inbound serial sensor channel 0
    Serial2,       // inbound serial sensor channel 1
    Serial3,       // inbound serial sensor channel 2
    Serial4,       // inbound serial sensor channel 3
    MouseX,        // normalized mouse X (0..1)
    MouseY,        // normalized mouse Y (0..1)
    GamepadLX,     // gamepad left stick X (0..1)
    GamepadLY,     // gamepad left stick Y (0..1)
    GamepadRX,     // gamepad right stick X (0..1)
    GamepadRY,     // gamepad right stick Y (0..1)
    GamepadLT,     // gamepad left trigger (0..1)
    GamepadRT,     // gamepad right trigger (0..1)
    Func1,         // custom math function generator 1 (0..1)
    Func2,         // custom math function generator 2 (0..1)
    Func3,         // custom math function generator 3 (0..1)
    Func4,         // custom math function generator 4 (0..1)
    Count
};
const char* linkSourceName(LinkSource s);

struct ParameterLink {
    LinkSource source = LinkSource::None;
    float min = 0.0f;       // value when the source is 0
    float max = 1.0f;       // value when the source is 1
    float speed = 1.0f;     // Hz (or cycles/beat when bpmSync=true) for Time / LFO / Random
    float smoothing = 0.0f; // 0 = none, ->1 = heavy
    float curve = 1.0f;     // power curve exponent (0.1..5.0)
    bool invert = false;    // invert normalized signal (1 - s)
    bool bpmSync = false;   // sync Time / LFO / Random rate to Transport beats
    std::string expression; // formula for LinkSource::Expression
    int midiCC = 1;         // CC number 0..127 for LinkSource::MidiCC
    std::string oscAddress = "/value"; // address for LinkSource::OSC
    // runtime
    float state = 0.0f;
    float randomTimer = 0.0f;
    float lastSignal = 0.0f;
    std::string exprError;
    bool active() const { return source != LinkSource::None; }
};

// Module parameter (exposed in the UI, synced to shader uniforms)
struct ModuleParameter {
    std::string name;       // uniform name
    std::string label;      // UI label (falls back to name)
    ParameterType type = ParameterType::Float;

    float floatValue = 0.0f;
    int intValue = 0;
    bool boolValue = false;
    float colorValue[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    float pointValue[2] = {0.0f, 0.0f};
    std::string stringValue;      // String / File / Folder
    std::string fileFilter;       // e.g. "Images|*.png;*.jpg"

    float minValue = 0.0f;
    float maxValue = 1.0f;
    float pointMin[2] = {0.0f, 0.0f};
    float pointMax[2] = {1.0f, 1.0f};

    // Enum: intValue holds the *value*; labels[i] describes values[i]
    std::vector<std::string> enumLabels;
    std::vector<int> enumValues;

    bool eventTriggered = false;

    ParameterLink link;            // audio / LFO modulation
    bool hidden = false;           // not shown in the node body
    bool disabled = false;         // shown greyed out (not used in the current mode)
    bool notUniform = false;       // never sent to the shader (e.g. audio source pickers)

    const std::string& displayName() const { return label.empty() ? name : label; }
    bool isLinkable() const {
        return type == ParameterType::Float || type == ParameterType::Int || type == ParameterType::Bool ||
               type == ParameterType::Event || type == ParameterType::Enum;
    }
};

// Module categories matching the Modules/ folder structure
enum class ModuleCategory {
    Generator,      // Creates imagery from nothing (fractals, shapes, noise)
    Effect,         // Processes an input image (blur, contrast, kaleidoscope)
    Layer,          // Combines multiple inputs (blend, mix, mask)
    Geometry,       // 2D/3D geometry rendering (polygon, spectrum, waveform)
    Transform,      // Spatial transforms (rotate, scale, translate)
    Media,          // Media sources (image, video, stream)
    Special,        // Special processing (GLSL shader, text, iterator)
    Color           // Color adjustments (RGB, HSB)
};

// Per-frame audio data handed to every module before it renders
// Audio sources: "Source 0" = left channel, "Source 1" = right channel.
struct AudioFrame {
    static constexpr int kSources = 2;
    uint32_t fftTexture = 0;        // mono, width x 1 R32F, values 0..1 (dB scaled)
    uint32_t waveTexture = 0;       // mono, width x 1 R32F, values 0..1 (0.5 = silence)
    const std::vector<float>* fft = nullptr;
    const std::vector<float>* wave = nullptr;   // -1..1
    uint32_t sourceFFTTexture[kSources] = {0, 0};
    uint32_t sourceWaveTexture[kSources] = {0, 0};
    const std::vector<float>* sourceFFT[kSources] = {nullptr, nullptr};     // 0..1
    const std::vector<float>* sourceFFTdB[kSources] = {nullptr, nullptr};   // dBFS
    const std::vector<float>* sourceWave[kSources] = {nullptr, nullptr};    // -1..1
    float sampleRate = 44100.0f;
    float volume = 0.0f;
    float bass = 0.0f;
    float mid = 0.0f;
    float high = 0.0f;
    bool beat = false;
    float bands[8] = {};          // 8-band spectrum (Sub..Air)
    float onset = 0.0f;           // spectral flux onset (0..1)
    float centroid = 0.0f;        // normalized spectral centroid (0..1)
    float peak = 0.0f;            // peak sample amplitude
    float bpm = 120.0f;
    float beats = 0.0f;
    float beatPhase = 0.0f;
    float barPhase = 0.0f;
    float transportTime = 0.0f;
    float macros[8] = {};
    float xyPad[2][2] = {{0.5f, 0.5f}, {0.5f, 0.5f}};
    float imageLuma = 0.0f;
    float imageMotion = 0.0f;
    const float* midiCC = nullptr; // 128 entries if connected
    float midiNote = 0.0f;
    float midiVelocity = 0.0f;
    float midiPitchBend = 0.5f;
    float midiNoteGate = 0.0f;
    float serialIn[8] = {};
    float mouseX = 0.5f;
    float mouseY = 0.5f;
    float gamepadAxes[6] = {0.5f, 0.5f, 0.5f, 0.5f, 0.0f, 0.0f};
    float funcGen[4] = {};        // custom math function generator outputs
    std::function<float(const std::string&)> oscLookup;
};

// Context handed to modules that need more than their inputs (SceneInput, Restart...)
struct RenderContext {
    Scene* scene = nullptr;             // scene being rendered
    uint32_t sceneInputTexture = 0;     // texture fed into this scene by a parent Scene module
    int sceneInputWidth = 0;
    int sceneInputHeight = 0;
    int nestingDepth = 0;               // scene-in-scene recursion guard
    float transportSeconds = 0.0f;
    bool transportPlaying = true;
    float* imageLumaOut = nullptr;
    float* imageMotionOut = nullptr;
    std::function<Scene*(const std::string&)> findScene;   // look up scenes by name
};

// State passed down a geometry chain (Polygon -> ColorHSB -> RotateAxis -> ...).
// Geometry is drawn in a 3D space where y spans -1..1 and x spans -aspect..aspect
// at z = 0 (the frame), seen by a perspective camera.
struct GeoState {
    Mat4 model = Mat4::identity();
    float color[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    bool colorOverride = false;   // replace geometry colors with `color`
    bool additive = false;        // additive blending
    int width = 0, height = 0;    // size of the target being drawn into
};

// Current Iterator pass (read by LinkSource::Iteration)
struct IterationState {
    int index = 0;
    int count = 1;
    float offset = 0.0f;
    float value() const { return count > 1 ? (index + offset) / float(count - 1) : offset; }
};

class Module {
public:
    Module(const std::string& name, ModuleCategory category);
    virtual ~Module();

    Module(const Module&) = delete;
    Module& operator=(const Module&) = delete;

    // Identity
    const std::string& getName() const { return m_name; }
    void setName(const std::string& name) { m_name = name; }
    // Factory type id ("ISF", "Fractal", "ColorHSB", ...)
    const std::string& getTypeName() const { return m_typeName; }
    void setTypeName(const std::string& t) { m_typeName = t; }
    // ISF path / stream URL - whatever the factory needs to recreate the module
    const std::string& getSource() const { return m_source; }
    void setSource(const std::string& s) { m_source = s; }
    ModuleCategory getCategory() const { return m_category; }
    static const char* categoryToString(ModuleCategory cat);
    const std::string& getDescription() const { return m_description; }

    // Parameters
    const std::vector<ModuleParameter>& getParameters() const { return m_parameters; }
    std::vector<ModuleParameter>& getParameters() { return m_parameters; }
    ModuleParameter* getParameter(const std::string& name);
    float getFloat(const std::string& name, float def = 0.0f);
    int getInt(const std::string& name, int def = 0);
    bool getBool(const std::string& name, bool def = false);
    const std::string& getString(const std::string& name);

    // Evaluate audio/LFO links (called by the scene before render)
    void updateLinks(const AudioFrame& audio, float deltaTime);

    // Image inputs
    int getInputCount() const { return static_cast<int>(m_inputs.size()); }
    void setInputTexture(int index, uint32_t textureID, int width, int height);
    uint32_t getInputTexture(int index) const;
    int getInputWidth(int index) const;
    int getInputHeight(int index) const;
    void clearInputTextures();
    virtual std::string getInputName(int index) const;

    // Lifecycle (GL context must be current)
    virtual bool initialize(int width, int height);
    virtual void render(Renderer* renderer, float time) = 0;
    virtual void shutdown();

    // Extra per-frame context (scene input etc.). Default: ignored.
    virtual void setRenderContext(const RenderContext& ctx) { m_context = ctx; }

    // Output
    RenderTarget* getOutputTarget() const { return m_outputTarget.get(); }
    uint32_t getOutputTexture() const;
    int getOutputWidth() const;
    int getOutputHeight() const;
    // Modules like Null/InputSelector forward one of their inputs without
    // rendering: return that input index (or -1 to use the output target)
    virtual int getPassthroughInput() const { return -1; }

    // Modules whose number of input pins grows as they are connected (Output, MultiMix)
    virtual bool hasDynamicInputs() const { return false; }

    // --- Geometry chain -----------------------------------------------------
    // Geometry sources (Polygon, Model...) can draw themselves into any target
    // with a transform/color; pass-through modules (Transforms, ColorHSB,
    // DepthTest, Iterator, Antialias...) modify the state and forward it.
    virtual bool isGeometrySource() const { return false; }
    virtual bool passesGeometry() const { return false; }
    bool providesGeometry() const;
    virtual void drawGeometry(Renderer* renderer, GeoState& state, float time) { (void)renderer; (void)state; (void)time; }
    // Draw input `index` as geometry if it provides geometry; false otherwise
    bool drawInputGeometry(Renderer* renderer, int index, GeoState state, float time);
    void setInputModule(int index, Module* m);
    Module* getInputModule(int index) const;

    // Re-evaluate parameters linked to the Iterator (called per iteration)
    void applyIterationLinks();
    static IterationState s_iteration;

    // State
    bool isInitialized() const { return m_initialized; }
    bool isBypassed() const { return m_bypassed; }
    void setBypassed(bool bypassed) { m_bypassed = bypassed; }
    bool isPowered() const { return m_powered; }
    void setPowered(bool powered) { m_powered = powered; }
    float getLastRenderMs() const { return m_lastRenderMs; }
    void setLastRenderMs(float ms) { m_lastRenderMs = ms; }

    // Audio
    void setAudioFrame(const AudioFrame& frame) { m_audio = frame; }

    // Node position in the scene editor
    float editorX = 0.0f;
    float editorY = 0.0f;
    bool editorCollapsed = false;

protected:
    ModuleParameter& addParameter(const ModuleParameter& param);
    ModuleParameter& addFloat(const std::string& name, float value, float mn, float mx, const std::string& label = "");
    ModuleParameter& addInt(const std::string& name, int value, int mn, int mx, const std::string& label = "");
    ModuleParameter& addBool(const std::string& name, bool value, const std::string& label = "");
    ModuleParameter& addColor(const std::string& name, float r, float g, float b, float a, const std::string& label = "");
    ModuleParameter& addEnum(const std::string& name, int value, const std::vector<std::string>& labels, const std::string& label = "");
    ModuleParameter& addString(const std::string& name, const std::string& value, const std::string& label = "");
    ModuleParameter& addFile(const std::string& name, const std::string& filter, const std::string& label = "");
    ModuleParameter& addFolder(const std::string& name, const std::string& label = "");
    ModuleParameter& addEvent(const std::string& name, const std::string& label = "");

    void setInputCount(int count);
    // Push all parameter values to the shader's uniforms
    void syncParametersToShader(ShaderProgram& shader);
    // Reset one-frame event parameters (call after rendering)
    void resetEvents();

    std::string m_name;
    std::string m_typeName;
    std::string m_source;
    std::string m_description;
    ModuleCategory m_category;

    std::vector<ModuleParameter> m_parameters;

    struct InputSlot {
        uint32_t textureID = 0;
        int width = 0;
        int height = 0;
    };
    std::vector<InputSlot> m_inputs;
    std::vector<std::string> m_inputNames;
    std::vector<Module*> m_inputModules;

    std::unique_ptr<RenderTarget> m_outputTarget;
    std::unique_ptr<ShaderProgram> m_shader;

    AudioFrame m_audio;
    RenderContext m_context;

    bool m_initialized = false;
    bool m_bypassed = false;
    bool m_powered = true;
    float m_lastRenderMs = 0.0f;
};

} // namespace Fractal
