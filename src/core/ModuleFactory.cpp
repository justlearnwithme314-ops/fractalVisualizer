// ModuleFactory.cpp - Creates modules by type id (built-ins and ISF files)
//
// Built-ins are either native C++ modules or shader modules whose ISF source
// ships in <exe>/Builtin/<Menu>/<Name>.fs (they are not user-editable library
// shaders, but writing them as ISF keeps them short and uniform).

#include "core/ModuleFactory.h"
#include "core/ISFShaderLoader.h"
#include "core/Platform.h"
#include "modules/GeneratorModule.h"
#include "modules/EffectModule.h"
#include "modules/LayerModule.h"
#include "modules/FractalModule.h"
#include "modules/GeometryModule.h"
#include "modules/MediaModules.h"
#include "modules/BasicModules.h"
#include "modules/TransformModules.h"
#include "modules/MediaModules.h"
#include "modules/ShaderModules.h"
#include "modules/TextModules.h"
#include "modules/SceneModules.h"
#include "modules/Geometry3DModules.h"
#include "modules/NetworkModules.h"
#include "modules/SimulationModules.h"
#include "modules/Visual3DModules.h"
#include "modules/InteractiveModules.h"
#include "modules/MathVisualModules.h"
#include "modules/StageVisualModules.h"

#include <filesystem>
#include <iostream>
#include <map>
#include <functional>

namespace fs = std::filesystem;

namespace Fractal {

namespace {

struct BuiltinDef {
    const char* menu;
    const char* name;
    const char* description;
    bool shader;   // true = Builtin/<menu>/<name>.fs
};

// Order of the Add Module menu
const BuiltinDef kBuiltins[] = {
    {"Color", "ColorHSB", "Color by hue / saturation / brightness", false},
    {"Color", "ColorRamp", "4-stop luminance gradient mapper", true},
    {"Color", "ColorRGB", "Color by red / green / blue", false},
    {"Color", "LUT", "3D Color Lookup Table (.cube or built-in looks)", false},
    {"Color", "Palette", "Extract 5-color palette or quantize image", false},
    {"Color", "Ramp", "Procedural multi-mode color gradient", true},

    {"Effects2D", "Array", "Repeat the input in a grid", false},
    {"Effects2D", "Bloom", "Multi-pass GPU bloom glow", true},
    {"Effects2D", "ChromaKeyFast", "Key out a color", true},
    {"Effects2D", "Contrast", "Contrast / brightness", true},
    {"Effects2D", "Curves", "5-point RGB & luminance tone curve", false},
    {"Effects2D", "Dither", "Ordered Bayer / noise dithering", true},
    {"Effects2D", "Feedback", "Persistent ping-pong frame feedback loop", false},
    {"Effects2D", "Fit", "Fit / Fill / Stretch / Tile resolution adaptor", true},
    {"Effects2D", "Fluid", "Real-time GPU Navier-Stokes fluid simulation", false},
    {"Effects2D", "HueSaturation", "Hue shift and saturation", true},
    {"Effects2D", "Invert", "Invert colors", true},
    {"Effects2D", "Kaleidoscope", "Mirror into rotating segments", true},
    {"Effects2D", "LumaKey", "Key out by brightness", true},
    {"Effects2D", "MilkWarp", "Classic MilkDrop ping-pong feedback warp (.milk presets)", false},
    {"Effects2D", "Noise", "Procedural GPU noise (Perlin / Voronoi / FBM)", true},
    {"Effects2D", "NoiseBlur", "Noisy scatter blur", true},
    {"Effects2D", "OpticalFlow", "Gradient optical flow motion vectors & warp", false},
    {"Effects2D", "Pixelate", "Big pixels", true},
    {"Effects2D", "Posterize", "Reduce color levels", true},
    {"Effects2D", "RadialBlur", "Zoom blur from a center point", true},
    {"Effects2D", "ReactionDiffusion", "Gray-Scott reaction-diffusion cellular simulation", false},
    {"Effects2D", "Resolution", "Render the input at another resolution", false},
    {"Effects2D", "Trails", "Motion trails (feedback)", true},
    {"Effects2D", "Transparency", "Set opacity", true},

    {"Geometry", "AudioMeter", "8-band LED spectrum + stereo VU + beat LED", false},
    {"Geometry", "AudioRibbon", "3D flowing audio-reactive ribbon mesh", false},
    {"Geometry", "AudioTexture", "GPU spectrogram, polar spectrum, and oscilloscope", false},
    {"Geometry", "BeamStrobe", "Moving-point projector fake strobe & laser fans", false},
    {"Geometry", "Cymatics", "Chladni plates, wave interference & complex math f(z)", false},
    {"Geometry", "DepthTest", "Depth testing for the input geometry", false},
    {"Geometry", "FourierEpicycles", "Rotating Fourier epicycles + vector arms + traced curve", false},
    {"Geometry", "LaserScope", "Glowing neon laser soundwave & stereo XY vectorscope", false},
    {"Geometry", "Lissajous", "Lissajous curve", false},
    {"Geometry", "Metaballs", "Raymarched 3D SDF metaballs", true},
    {"Geometry", "Model", "3D model (.obj)", false},
    {"Geometry", "Ocean", "Procedural Gerstner-wave 3D ocean surface", false},
    {"Geometry", "ParametricMath", "Rose, Maurer Rose, Spirograph, Superformula & Torus Knot", false},
    {"Geometry", "ParticleSystem", "3D GPU particle emitter with beat bursts", false},
    {"Geometry", "Polygon", "Regular polygon", false},
    {"Geometry", "Primitives3D", "Procedural 3D meshes with audio displace", false},
    {"Geometry", "ProximityLines", "3D animated plexus / constellation lines", false},
    {"Geometry", "Shape", "Procedural anti-aliased SDF 2D shapes", true},
    {"Geometry", "SineWave", "Animated sine wave", false},
    {"Geometry", "Spectrum", "Audio spectrum", false},
    {"Geometry", "Starfield", "3D star field", false},
    {"Geometry", "StrangeAttractor", "3D chaos attractors (Lorenz, Rossler, Aizawa, Thomas, etc.)", false},
    {"Geometry", "Waveform", "Audio waveform", false},

    {"Layers", "Blend", "Blend two inputs (32 blend modes)", true},
    {"Layers", "InputSelector", "Pick one of several inputs", false},
    {"Layers", "Mask", "Mask one input with another", true},
    {"Layers", "Mix", "Crossfade two inputs", true},
    {"Layers", "MultiMix", "Select between any number of inputs", false},
    {"Layers", "Null", "Pass the input through", false},

    {"Media", "ImageFile", "Still image", false},
    {"Media", "ImageFolder", "Slideshow from a folder", false},
    {"Media", "JpegFolder", "Image sequence (JPEG) playback", false},
    {"Media", "PaintCanvas", "Interactive persistent paint canvas", false},
    {"Media", "VideoCapture", "Webcam / capture device", false},
    {"Media", "VideoCaptureDS", "DirectShow capture device", false},
    {"Media", "VideoFile", "Video file playback", false},
    {"Media", "VideoFolder", "Play the videos in a folder", false},
    {"Media", "VideoStream", "Network / YouTube stream", false},

    {"Special", "Antialias", "Supersampling (geometry) / FXAA (images)", false},
    {"Special", "ArtNetSender", "Send Art-Net DMX512 over UDP (port 6454)", false},
    {"Special", "Comment", "Sticky annotation note on the canvas", false},
    {"Special", "Formula", "Live editable GLSL pixel formula", false},
    {"Special", "Fractal", "Julia set fractal", false},
    {"Special", "GLSLShader", "Shadertoy-style GLSL file", false},
    {"Special", "ImageAnalyze", "Measure image luminance & motion for links", false},
    {"Special", "ISFShader", "Any ISF shader file", false},
    {"Special", "Iterator", "Draw the input N times (link params to Iterator)", false},
    {"Special", "MidiSender", "Send MIDI CC / Note triggers from linked values", false},
    {"Special", "OSCSender", "Send values over OSC/UDP", false},
    {"Special", "Projection", "4-corner homography projection mapping warp", true},
    {"Special", "Restart", "Restart scene time", false},
    {"Special", "SerialSender", "Send audio/color signals to Arduino via Serial", false},
    {"Special", "SpoutReceiver", "Receive a Spout texture", false},
    {"Special", "SpoutSender", "Publish texture to other apps via Spout", false},
    {"Special", "Text", "Render text", false},
    {"Special", "TextFile", "Render lines from a text file", false},

    {"Transforms", "RotateAxis", "Rotate around an axis (3D)", false},
    {"Transforms", "RotateVector", "Point along a vector (3D)", false},
    {"Transforms", "Scale", "Scale", false},
    {"Transforms", "Translate", "Move", false},
};

ModuleCategory menuCategory(const std::string& menu) {
    if (menu == "Color") return ModuleCategory::Color;
    if (menu == "Effects2D") return ModuleCategory::Effect;
    if (menu == "Geometry") return ModuleCategory::Geometry;
    if (menu == "Layers") return ModuleCategory::Layer;
    if (menu == "Media") return ModuleCategory::Media;
    if (menu == "Transforms") return ModuleCategory::Transform;
    return ModuleCategory::Special;
}

const BuiltinDef* findBuiltin(const std::string& name) {
    for (const auto& b : kBuiltins)
        if (name == b.name) return &b;
    return nullptr;
}

// Native constructors
using Ctor = std::function<std::unique_ptr<Module>(const std::string& source)>;
const std::map<std::string, Ctor>& nativeCtors() {
    static const std::map<std::string, Ctor> m = {
        {"Resolution",     [](const std::string&) { return std::make_unique<ResolutionModule>(); }},
        {"DepthTest",      [](const std::string&) { return std::make_unique<DepthTestModule>(); }},
        {"Lissajous",      [](const std::string&) { return std::make_unique<GeometryModule>(GeometryType::Lissajous, "Lissajous"); }},
        {"Array",          [](const std::string&) { return std::make_unique<ArrayModule>(); }},
        {"ColorHSB",       [](const std::string&) { return std::make_unique<ColorModule>(true); }},
        {"ColorRGB",       [](const std::string&) { return std::make_unique<ColorModule>(false); }},
        {"Antialias",      [](const std::string&) { return std::make_unique<AntialiasModule>(); }},
        {"Model",          [](const std::string&) { return std::make_unique<ModelModule>(); }},
        {"Polygon",        [](const std::string&) { return std::make_unique<GeometryModule>(GeometryType::Polygon, "Polygon"); }},
        {"SineWave",       [](const std::string&) { return std::make_unique<GeometryModule>(GeometryType::SineWave, "SineWave"); }},
        {"Spectrum",       [](const std::string&) { return std::make_unique<GeometryModule>(GeometryType::Spectrum, "Spectrum"); }},
        {"GeoSpectrum",    [](const std::string&) { return std::make_unique<GeometryModule>(GeometryType::Spectrum, "Spectrum"); }},
        {"Starfield",      [](const std::string&) { return std::make_unique<StarfieldModule>(); }},
        {"Waveform",       [](const std::string&) { return std::make_unique<GeometryModule>(GeometryType::Waveform, "Waveform"); }},
        {"InputSelector",  [](const std::string&) { return std::make_unique<InputSelectorModule>(); }},
        {"Null",           [](const std::string&) { return std::make_unique<NullModule>(); }},
        {"MultiMix",       [](const std::string&) { return std::make_unique<MultiMixModule>(); }},
        {"Output",          [](const std::string&) { return std::make_unique<OutputModule>(); }},
        {"ImageFile",      [](const std::string& s) { return std::make_unique<ImageFileModule>(s); }},
        {"ImageFolder",    [](const std::string& s) { return std::make_unique<ImageFolderModule>(false, s); }},
        {"JpegFolder",     [](const std::string& s) { return std::make_unique<ImageFolderModule>(true, s); }},
        {"VideoCapture",   [](const std::string& s) { return std::make_unique<VideoCaptureModule>(false, s); }},
        {"VideoCaptureDS", [](const std::string& s) { return std::make_unique<VideoCaptureModule>(true, s); }},
        {"VideoFile",      [](const std::string& s) { return std::make_unique<VideoFileModule>(s); }},
        {"VideoFolder",    [](const std::string& s) { return std::make_unique<VideoFolderModule>(s); }},
        {"VideoStream",    [](const std::string& s) { return std::make_unique<StreamModule>(s, "VideoStream"); }},
        {"Stream",         [](const std::string& s) { return std::make_unique<StreamModule>(s, "VideoStream"); }},   // legacy id
        {"Fractal",        [](const std::string&) { return std::make_unique<FractalModule>(); }},
        {"GLSLShader",     [](const std::string& s) { return std::make_unique<GLSLShaderModule>(s); }},
        {"ISFShader",      [](const std::string& s) { return std::make_unique<ISFShaderModule>(s); }},
        {"Iterator",       [](const std::string&) { return std::make_unique<IteratorModule>(); }},
        {"OSCSender",      [](const std::string&) { return std::make_unique<OSCSenderModule>(); }},
        {"MidiSender",     [](const std::string&) { return std::make_unique<MidiSenderModule>(); }},
        {"SerialSender",   [](const std::string&) { return std::make_unique<SerialSenderModule>(); }},
        {"ArtNetSender",   [](const std::string&) { return std::make_unique<ArtNetSenderModule>(); }},
        {"Restart",        [](const std::string&) { return std::make_unique<RestartModule>(); }},
        {"SpoutReceiver",  [](const std::string&) { return std::make_unique<SpoutReceiverModule>(); }},
        {"SpoutSender",    [](const std::string&) { return std::make_unique<SpoutSenderModule>(); }},
        {"Feedback",       [](const std::string&) { return std::make_unique<FeedbackModule>(); }},
        {"Fluid",          [](const std::string&) { return std::make_unique<FluidModule>(); }},
        {"ReactionDiffusion", [](const std::string&) { return std::make_unique<ReactionDiffusionModule>(); }},
        {"OpticalFlow",    [](const std::string&) { return std::make_unique<OpticalFlowModule>(); }},
        {"Curves",         [](const std::string&) { return std::make_unique<CurvesModule>(); }},
        {"LUT",            [](const std::string&) { return std::make_unique<LUTModule>(); }},
        {"ImageAnalyze",   [](const std::string&) { return std::make_unique<ImageAnalyzeModule>(); }},
        {"Palette",        [](const std::string&) { return std::make_unique<PaletteModule>(); }},
        {"AudioTexture",   [](const std::string&) { return std::make_unique<AudioTextureModule>(); }},
        {"AudioMeter",     [](const std::string&) { return std::make_unique<AudioMeterModule>(); }},
        {"AudioRibbon",    [](const std::string&) { return std::make_unique<AudioRibbonModule>(); }},
        {"ParticleSystem", [](const std::string&) { return std::make_unique<ParticleSystemModule>(); }},
        {"ProximityLines", [](const std::string&) { return std::make_unique<ProximityLinesModule>(); }},
        {"Primitives3D",   [](const std::string&) { return std::make_unique<Primitives3DModule>(); }},
        {"Ocean",          [](const std::string&) { return std::make_unique<OceanModule>(); }},
        {"BeamStrobe",       [](const std::string&) { return std::make_unique<BeamStrobeModule>(); }},
        {"LaserScope",       [](const std::string&) { return std::make_unique<LaserScopeModule>(); }},
        {"StrangeAttractor", [](const std::string&) { return std::make_unique<StrangeAttractorModule>(); }},
        {"ParametricMath",   [](const std::string&) { return std::make_unique<ParametricMathModule>(); }},
        {"Cymatics",         [](const std::string&) { return std::make_unique<CymaticsModule>(); }},
        {"FourierEpicycles", [](const std::string&) { return std::make_unique<FourierEpicyclesModule>(); }},
        {"MilkWarp",         [](const std::string&) { return std::make_unique<MilkWarpModule>(); }},
        {"Formula",        [](const std::string&) { return std::make_unique<FormulaModule>(); }},
        {"PaintCanvas",    [](const std::string&) { return std::make_unique<PaintCanvasModule>(); }},
        {"Comment",        [](const std::string&) { return std::make_unique<CommentModule>(); }},
        {"Text",           [](const std::string&) { return std::make_unique<TextModule>(false); }},
        {"TextFile",       [](const std::string& s) { return std::make_unique<TextModule>(true, s); }},
        {"RotateAxis",     [](const std::string&) { return std::make_unique<TransformModule>(TransformType::RotateAxis); }},
        {"RotateVector",   [](const std::string&) { return std::make_unique<TransformModule>(TransformType::RotateVector); }},
        {"Scale",          [](const std::string&) { return std::make_unique<TransformModule>(TransformType::Scale); }},
        {"Translate",      [](const std::string&) { return std::make_unique<TransformModule>(TransformType::Translate); }},
        {"Scene",          [](const std::string& s) { return std::make_unique<SceneModule>(s); }},
        {"SceneInput",     [](const std::string&) { return std::make_unique<SceneInputModule>(); }},
    };
    return m;
}

} // namespace

const std::vector<std::string>& ModuleFactory::builtinMenus() {
    static const std::vector<std::string> menus = {
        "Color", "Effects2D", "Geometry", "Layers", "Media", "Special", "Transforms"};
    return menus;
}

std::string ModuleFactory::builtinShaderDir() {
    return Platform::resolvePath("Builtin");
}

std::vector<ModuleRegistryEntry> ModuleFactory::getBuiltins() {
    std::vector<ModuleRegistryEntry> out;
    for (const auto& b : kBuiltins) {
        ModuleRegistryEntry e;
        e.name = b.name;
        e.category = b.menu;
        e.typeId = b.name;
        e.description = b.description;
        e.builtin = true;
        out.push_back(e);
    }
    return out;
}

std::vector<ModuleRegistryEntry> ModuleFactory::scanISFModules(const std::vector<std::string>& searchPaths) {
    std::vector<ModuleRegistryEntry> entries;
    std::vector<std::string> seenDirs;
    for (const auto& basePath : searchPaths) {
        std::error_code ec;
        fs::path base = fs::u8path(basePath);
        if (!fs::is_directory(base, ec)) continue;
        std::string canon = fs::weakly_canonical(base, ec).u8string();
        if (std::find(seenDirs.begin(), seenDirs.end(), canon) != seenDirs.end()) continue;
        seenDirs.push_back(canon);

        for (const auto& data : ISFShaderLoader::scanDirectory(basePath)) {
            ModuleRegistryEntry e;
            fs::path p = fs::u8path(data.path);
            e.name = p.stem().u8string();
            e.typeId = "ISF";
            e.path = data.path;
            e.description = data.description;

            fs::path rel = fs::relative(p, base, ec);
            e.category = (!ec && rel.has_parent_path()) ? rel.parent_path().generic_u8string() : "ISF";
            entries.push_back(e);
        }
    }
    return entries;
}

std::unique_ptr<Module> ModuleFactory::create(const ModuleRegistryEntry& entry) {
    if (entry.typeId == "ISF") return create("ISF", entry.path);
    return create(entry.typeId, entry.path);
}

static std::unique_ptr<Module> createISF(const std::string& path, const std::string& typeName,
                                         const std::string& displayName, bool forceCategory,
                                         ModuleCategory category) {
    ISFShaderLoader probe;
    if (!probe.loadFromFile(path)) return nullptr;
    const int images = probe.getData().countInputs(ISFInputType::Image);

    std::unique_ptr<ISFModule> m;
    if (forceCategory)    m = std::make_unique<ISFModule>(displayName, category);
    else if (images == 0) m = std::make_unique<GeneratorModule>(displayName);
    else if (images == 1) m = std::make_unique<EffectModule>(displayName);
    else                  m = std::make_unique<LayerModule>(displayName);

    if (!m->loadFromISF(path)) return nullptr;
    m->setTypeName(typeName);
    return m;
}

std::unique_ptr<Module> ModuleFactory::create(const std::string& typeId, const std::string& source) {
    // Native built-ins
    const auto& ctors = nativeCtors();
    auto it = ctors.find(typeId);
    if (it != ctors.end()) {
        auto m = it->second(source);
        if (m && m->getTypeName().empty()) m->setTypeName(typeId);
        if (m) m->setTypeName(typeId == "Stream" ? "VideoStream" : typeId);
        return m;
    }

    // Shader built-ins
    if (const BuiltinDef* b = findBuiltin(typeId)) {
        if (b->shader) {
            std::string path = (fs::u8path(builtinShaderDir()) / b->menu / (std::string(b->name) + ".fs")).u8string();
            auto m = createISF(path, typeId, typeId, true, menuCategory(b->menu));
            if (!m) std::cerr << "[ModuleFactory] Built-in shader missing or broken: " << path << std::endl;
            else m->setSource("");   // recreated from the type id, not the path
            return m;
        }
    }

    // ISF library / any ISF file
    if (typeId == "ISF") {
        return createISF(source, "ISF", fs::u8path(source).stem().u8string(), false, ModuleCategory::Effect);
    }

    std::cerr << "[ModuleFactory] Unknown module type: " << typeId << std::endl;
    return nullptr;
}

} // namespace Fractal
