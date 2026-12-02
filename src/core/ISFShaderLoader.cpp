// ISFShaderLoader.cpp - ISF shader format parser and compiler

#include "core/ISFShaderLoader.h"
#include "core/ShaderProgram.h"
#include "core/Platform.h"

#include <nlohmann/json.hpp>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <iostream>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace Fractal {

int ISFShaderData::countInputs(ISFInputType type) const {
    return static_cast<int>(std::count_if(inputs.begin(), inputs.end(),
        [type](const ISFInput& in) { return in.type == type; }));
}

// "Blur Radius" -> "Blur_Radius", "Z/X" -> "Z_X": readable names are kept as labels
static std::string toIdentifier(const std::string& name) {
    std::string out;
    for (char c : name) out += (std::isalnum(static_cast<unsigned char>(c)) || c == '_') ? c : '_';
    if (out.empty() || std::isdigit(static_cast<unsigned char>(out[0]))) out = "_" + out;
    return out;
}

ISFShaderLoader::ISFShaderLoader() = default;
ISFShaderLoader::~ISFShaderLoader() = default;

// ISF JSON is loosely typed (bools as 0/1, ints as floats...) - be forgiving.
static float jsonNumber(const json& j, const char* key, float def) {
    if (!j.contains(key)) return def;
    const json& v = j[key];
    if (v.is_number()) return v.get<float>();
    if (v.is_boolean()) return v.get<bool>() ? 1.0f : 0.0f;
    return def;
}

static bool readFile(const fs::path& path, std::string& out) {
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) return false;
    std::stringstream buffer;
    buffer << file.rdbuf();
    out = buffer.str();
    return true;
}

bool ISFShaderLoader::loadFromFile(const std::string& path) {
    std::string source;
    if (!readFile(fs::u8path(Platform::resolvePath(path)), source)) {
        std::cerr << "[ISF] Cannot open: " << path << std::endl;
        return false;
    }

    m_data = ISFShaderData();
    m_data.path = Platform::resolvePath(path);

    // The ISF JSON header lives in the first /*{ ... }*/ comment block
    size_t jsonStart = source.find("/*");
    size_t jsonEnd = (jsonStart != std::string::npos) ? source.find("*/", jsonStart) : std::string::npos;
    bool hasHeader = false;
    if (jsonStart != std::string::npos && jsonEnd != std::string::npos) {
        std::string block = source.substr(jsonStart + 2, jsonEnd - jsonStart - 2);
        size_t brace = block.find_first_not_of(" \t\r\n");
        if (brace != std::string::npos && block[brace] == '{') {
            hasHeader = true;
            try {
                parseISFHeader(block);
            } catch (const std::exception& e) {
                std::cerr << "[ISF] JSON header error in " << path << ": " << e.what() << std::endl;
            }
            m_data.fragmentSource = source.substr(jsonEnd + 2);
        }
    }
    if (!hasHeader) {
        m_data.fragmentSource = source;   // plain GLSL
        m_data.isISF = false;
    }

    // Matching vertex shader (.vs next to the .fs)
    fs::path vsPath = fs::u8path(m_data.path);
    vsPath.replace_extension(".vs");
    std::string vsSource;
    if (fs::exists(vsPath) && readFile(vsPath, vsSource)) {
        size_t s = vsSource.find("/*{");
        size_t e = (s != std::string::npos) ? vsSource.find("}*/", s) : std::string::npos;
        m_data.vertexSource = (e != std::string::npos) ? vsSource.substr(e + 3) : vsSource;
        m_data.hasCustomVertexShader = true;
    }

    m_data.noUnpremult = m_data.fragmentSource.find("fractal_no_unpremult") != std::string::npos;
    return true;
}

void ISFShaderLoader::parseISFHeader(const std::string& jsonText) {
    json isf = json::parse(jsonText, nullptr, true, /*ignore_comments=*/true);
    m_data.isISF = true;

    if (isf.contains("DESCRIPTION") && isf["DESCRIPTION"].is_string())
        m_data.description = isf["DESCRIPTION"].get<std::string>();
    if (isf.contains("CREDIT") && isf["CREDIT"].is_string())
        m_data.credit = isf["CREDIT"].get<std::string>();

    if (isf.contains("CATEGORIES") && isf["CATEGORIES"].is_array()) {
        for (const auto& cat : isf["CATEGORIES"])
            if (cat.is_string()) m_data.categories.push_back(cat.get<std::string>());
    }

    if (isf.contains("INPUTS") && isf["INPUTS"].is_array()) {
        for (const auto& input : isf["INPUTS"]) {
            ISFInput in;
            const std::string rawName = input.value("NAME", "");
            if (rawName.empty()) continue;
            in.name = toIdentifier(rawName);
            in.label = input.value("LABEL", rawName);
            in.type = parseInputType(input.value("TYPE", "float"));

            switch (in.type) {
                case ISFInputType::Float:
                    in.defaultValue = jsonNumber(input, "DEFAULT", 0.0f);
                    in.minValue = jsonNumber(input, "MIN", 0.0f);
                    in.maxValue = jsonNumber(input, "MAX", 1.0f);
                    in.hasRange = input.contains("MIN") || input.contains("MAX");
                    break;

                case ISFInputType::Long:
                    in.defaultValue = jsonNumber(input, "DEFAULT", 0.0f);
                    in.minValue = jsonNumber(input, "MIN", 0.0f);
                    in.maxValue = jsonNumber(input, "MAX", 10.0f);
                    if (input.contains("VALUES") && input["VALUES"].is_array())
                        for (const auto& v : input["VALUES"])
                            if (v.is_number()) in.values.push_back(v.get<int>());
                    if (input.contains("LABELS") && input["LABELS"].is_array())
                        for (const auto& l : input["LABELS"])
                            if (l.is_string()) in.labels.push_back(l.get<std::string>());
                    if (!in.values.empty()) {
                        in.minValue = static_cast<float>(*std::min_element(in.values.begin(), in.values.end()));
                        in.maxValue = static_cast<float>(*std::max_element(in.values.begin(), in.values.end()));
                    }
                    break;

                case ISFInputType::Bool:
                    in.defaultValue = jsonNumber(input, "DEFAULT", 0.0f);
                    break;

                case ISFInputType::Color:
                    if (input.contains("DEFAULT") && input["DEFAULT"].is_array()) {
                        const auto& def = input["DEFAULT"];
                        for (size_t i = 0; i < std::min(def.size(), size_t(4)); i++)
                            if (def[i].is_number()) in.colorDefault[i] = def[i].get<float>();
                    }
                    break;

                case ISFInputType::Point2D: {
                    auto readVec2 = [&](const char* key, float out[2]) {
                        if (input.contains(key) && input[key].is_array() && input[key].size() >= 2) {
                            out[0] = input[key][0].get<float>();
                            out[1] = input[key][1].get<float>();
                            return true;
                        }
                        return false;
                    };
                    readVec2("DEFAULT", in.pointDefault);
                    bool hasMin = readVec2("MIN", in.pointMin);
                    bool hasMax = readVec2("MAX", in.pointMax);
                    in.hasRange = hasMin && hasMax;
                    break;
                }

                case ISFInputType::Image:
                case ISFInputType::Audio:
                case ISFInputType::AudioFFT:
                case ISFInputType::Event:
                    break;
            }

            m_data.inputs.push_back(in);
        }
    }

    if (isf.contains("PASSES") && isf["PASSES"].is_array()) {
        for (const auto& pass : isf["PASSES"]) {
            ISFPass p;
            p.target = toIdentifier(pass.value("TARGET", std::string("_")));
            if (p.target == "_") p.target.clear();
            p.persistent = jsonNumber(pass, "PERSISTENT", 0.0f) > 0.5f;
            p.useFloat = jsonNumber(pass, "FLOAT", 0.0f) > 0.5f;
            if (pass.contains("WIDTH"))
                p.widthExpression = pass["WIDTH"].is_string() ? pass["WIDTH"].get<std::string>() : pass["WIDTH"].dump();
            if (pass.contains("HEIGHT"))
                p.heightExpression = pass["HEIGHT"].is_string() ? pass["HEIGHT"].get<std::string>() : pass["HEIGHT"].dump();
            m_data.passes.push_back(p);
        }
    }

    // IMPORTED: { "name": { "PATH": "file.png" } }  or  [ { "NAME": "...", "PATH": "..." } ]
    if (isf.contains("IMPORTED")) {
        const auto& imp = isf["IMPORTED"];
        fs::path base = fs::u8path(m_data.path).parent_path();
        auto add = [&](const std::string& name, const json& j) {
            if (!j.is_object() || !j.contains("PATH") || !j["PATH"].is_string()) return;
            ISFImport im;
            im.name = name;
            im.path = (base / fs::u8path(j["PATH"].get<std::string>())).u8string();
            m_data.imports.push_back(im);
        };
        if (imp.is_object()) {
            for (auto it = imp.begin(); it != imp.end(); ++it) add(it.key(), it.value());
        } else if (imp.is_array()) {
            for (const auto& j : imp) if (j.is_object()) add(j.value("NAME", ""), j);
        }
    }

    // ISF v1 "PERSISTENT_BUFFERS": ["name", ...]
    if (isf.contains("PERSISTENT_BUFFERS")) {
        const auto& pb = isf["PERSISTENT_BUFFERS"];
        auto markPersistent = [&](const std::string& name) {
            for (auto& p : m_data.passes)
                if (p.target == name) p.persistent = true;
        };
        if (pb.is_array()) {
            for (const auto& n : pb) if (n.is_string()) markPersistent(n.get<std::string>());
        } else if (pb.is_object()) {
            for (auto it = pb.begin(); it != pb.end(); ++it) markPersistent(it.key());
        }
    }
}

ISFInputType ISFShaderLoader::parseInputType(const std::string& typeStr) {
    if (typeStr == "float") return ISFInputType::Float;
    if (typeStr == "long") return ISFInputType::Long;
    if (typeStr == "bool") return ISFInputType::Bool;
    if (typeStr == "color") return ISFInputType::Color;
    if (typeStr == "point2D") return ISFInputType::Point2D;
    if (typeStr == "image") return ISFInputType::Image;
    if (typeStr == "audio") return ISFInputType::Audio;
    if (typeStr == "audioFFT") return ISFInputType::AudioFFT;
    if (typeStr == "event") return ISFInputType::Event;

    std::cerr << "[ISF] Unknown input type: " << typeStr << " (treated as float)" << std::endl;
    return ISFInputType::Float;
}

static void replaceAll(std::string& s, const std::string& from, const std::string& to) {
    size_t pos = 0;
    while ((pos = s.find(from, pos)) != std::string::npos) {
        s.replace(pos, from.size(), to);
        pos += to.size();
    }
}

std::string ISFShaderLoader::preprocessBody(const std::string& source) {
    std::string out;
    out.reserve(source.size());
    // Drop any #version line - the preamble provides it
    std::istringstream in(source);
    std::string line;
    while (std::getline(in, line)) {
        size_t first = line.find_first_not_of(" \t");
        if (first != std::string::npos && line.compare(first, 8, "#version") == 0) {
            out += "\n";
            continue;
        }
        out += line;
        out += "\n";
    }
    replaceAll(out, "gl_FragColor", "isf_FragColor");
    return out;
}

std::unique_ptr<ShaderProgram> ISFShaderLoader::compile() {
    auto shader = std::make_unique<ShaderProgram>();

    // Vertex shader
    std::string vertexSrc;
    if (m_data.hasCustomVertexShader) {
        vertexSrc = ShaderProgram::getISFVertexPreamble() + "\n#line 1\n" + preprocessBody(m_data.vertexSource);
    } else {
        vertexSrc = ShaderProgram::getDefaultISFVertexShader();
    }

    // Fragment shader: preamble + uniforms for each input + body
    std::string fragmentSrc = ShaderProgram::getISFFragmentPreamble() + "\n";
    for (const auto& input : m_data.inputs) {
        switch (input.type) {
            case ISFInputType::Float:
                fragmentSrc += "uniform float " + input.name + ";\n"; break;
            case ISFInputType::Long:
                fragmentSrc += "uniform int " + input.name + ";\n"; break;
            case ISFInputType::Bool:
            case ISFInputType::Event:
                fragmentSrc += "uniform bool " + input.name + ";\n"; break;
            case ISFInputType::Color:
                fragmentSrc += "uniform vec4 " + input.name + ";\n"; break;
            case ISFInputType::Point2D:
                fragmentSrc += "uniform vec2 " + input.name + ";\n"; break;
            case ISFInputType::Image:
            case ISFInputType::Audio:
            case ISFInputType::AudioFFT:
                fragmentSrc += "uniform sampler2D " + input.name + ";\n"; break;
        }
    }
    // Pass targets become samplers (declared once even if used by several passes)
    std::vector<std::string> declared;
    for (const auto& pass : m_data.passes) {
        if (!pass.target.empty() &&
            std::find(declared.begin(), declared.end(), pass.target) == declared.end()) {
            fragmentSrc += "uniform sampler2D " + pass.target + ";\n";
            declared.push_back(pass.target);
        }
    }
    for (const auto& im : m_data.imports) {
        if (std::find(declared.begin(), declared.end(), im.name) == declared.end()) {
            fragmentSrc += "uniform sampler2D " + im.name + ";\n";
            declared.push_back(im.name);
        }
    }
    // _NAME_imgSize / _NAME_imgRect / _NAME_flip for every image-like sampler
    std::vector<std::string> images = declared;
    for (const auto& in : m_data.inputs)
        if (in.type == ISFInputType::Image || in.type == ISFInputType::Audio || in.type == ISFInputType::AudioFFT)
            images.push_back(in.name);
    for (const auto& n : images) {
        fragmentSrc += "uniform vec2 _" + n + "_imgSize;\nuniform vec4 _" + n + "_imgRect;\nuniform bool _" + n + "_flip;\n";
    }
    fragmentSrc += "\n#line 1\n" + preprocessBody(m_data.fragmentSource);

    if (!shader->compileFromSource(vertexSrc, fragmentSrc)) {
        std::cerr << "[ISF] Compilation failed for: " << m_data.path << std::endl;
        return nullptr;
    }
    return shader;
}

namespace {
struct ExprParser {
    const std::string& s;
    size_t i = 0;
    const std::function<float(const std::string&)>& lookup;
    bool ok = true;

    void ws() { while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) i++; }
    bool eat(char c) { ws(); if (i < s.size() && s[i] == c) { i++; return true; } return false; }

    float expr() {
        float v = term();
        for (;;) {
            if (eat('+')) v += term();
            else if (eat('-')) v -= term();
            else return v;
        }
    }
    float term() {
        float v = unary();
        for (;;) {
            if (eat('*')) v *= unary();
            else if (eat('/')) { float d = unary(); v = d != 0.0f ? v / d : 0.0f; }
            else if (eat('%')) { float d = unary(); v = d != 0.0f ? std::fmod(v, d) : 0.0f; }
            else return v;
        }
    }
    float unary() {
        if (eat('-')) return -unary();
        if (eat('+')) return unary();
        return primary();
    }
    float primary() {
        ws();
        if (eat('(')) { float v = expr(); if (!eat(')')) ok = false; return v; }
        if (i < s.size() && (std::isdigit(static_cast<unsigned char>(s[i])) || s[i] == '.')) {
            size_t start = i;
            while (i < s.size() && (std::isdigit(static_cast<unsigned char>(s[i])) || s[i] == '.' || s[i] == 'e' || s[i] == 'E')) i++;
            return std::strtof(s.substr(start, i - start).c_str(), nullptr);
        }
        bool isVar = (i < s.size() && s[i] == '$');
        if (isVar) i++;
        size_t start = i;
        while (i < s.size() && (std::isalnum(static_cast<unsigned char>(s[i])) || s[i] == '_')) i++;
        std::string name = s.substr(start, i - start);
        if (name.empty()) { ok = false; return 0.0f; }
        if (isVar) return lookup(name);
        // function call
        std::vector<float> args;
        if (eat('(')) {
            if (!eat(')')) {
                do { args.push_back(expr()); } while (eat(','));
                if (!eat(')')) ok = false;
            }
        }
        auto a = [&](size_t k) { return k < args.size() ? args[k] : 0.0f; };
        if (name == "floor") return std::floor(a(0));
        if (name == "ceil") return std::ceil(a(0));
        if (name == "round") return std::round(a(0));
        if (name == "abs") return std::fabs(a(0));
        if (name == "sqrt") return std::sqrt(std::max(0.0f, a(0)));
        if (name == "min") return std::min(a(0), a(1));
        if (name == "max") return std::max(a(0), a(1));
        if (name == "pow") return std::pow(a(0), a(1));
        // bare identifier: treat as a variable too
        return lookup(name);
    }
};
} // namespace

float ISFShaderLoader::evaluateExpression(const std::string& expr,
                                          const std::function<float(const std::string&)>& lookup,
                                          bool* ok) {
    ExprParser p{expr, 0, lookup};
    float v = p.expr();
    p.ws();
    if (p.i != expr.size()) p.ok = false;
    if (ok) *ok = p.ok;
    return v;
}

std::vector<ISFShaderData> ISFShaderLoader::scanDirectory(const std::string& directory) {
    std::vector<ISFShaderData> results;

    std::error_code ec;
    fs::path dir = fs::u8path(directory);
    if (!fs::is_directory(dir, ec)) return results;

    for (auto it = fs::recursive_directory_iterator(dir, fs::directory_options::skip_permission_denied, ec);
         it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (ec) break;
        if (it->is_regular_file(ec) && it->path().extension() == ".fs") {
            ISFShaderLoader loader;
            if (loader.loadFromFile(it->path().u8string())) {
                results.push_back(loader.getData());
            }
        }
    }

    std::sort(results.begin(), results.end(),
              [](const ISFShaderData& a, const ISFShaderData& b) { return a.path < b.path; });

    std::cout << "[ISF] Scanned " << directory << ": found " << results.size() << " shaders" << std::endl;
    return results;
}

} // namespace Fractal
