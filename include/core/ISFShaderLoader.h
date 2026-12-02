// ISFShaderLoader.h - Interactive Shader Format parser and loader

#pragma once

#include <string>
#include <vector>
#include <memory>
#include <functional>

namespace Fractal {

class ShaderProgram;

// ISF input parameter types
enum class ISFInputType {
    Float,
    Long,
    Bool,
    Color,
    Point2D,
    Image,
    Audio,
    AudioFFT,
    Event
};

// ISF input parameter definition
struct ISFInput {
    std::string name;
    std::string label;
    ISFInputType type = ISFInputType::Float;

    // Numeric ranges (float / long / bool)
    float defaultValue = 0.0f;
    float minValue = 0.0f;
    float maxValue = 1.0f;
    bool hasRange = false;

    // Long: optional VALUES / LABELS (shown as a dropdown)
    std::vector<int> values;
    std::vector<std::string> labels;

    // Color default (RGBA)
    float colorDefault[4] = {1.0f, 1.0f, 1.0f, 1.0f};

    // Point2D default and range
    float pointDefault[2] = {0.0f, 0.0f};
    float pointMin[2] = {0.0f, 0.0f};
    float pointMax[2] = {1.0f, 1.0f};
};

// ISF render pass definition
struct ISFPass {
    std::string target;            // Empty = render to module output
    bool persistent = false;       // Keep contents between frames
    bool useFloat = false;         // 32-bit float target
    std::string widthExpression;   // Not evaluated yet (passes use RENDERSIZE)
    std::string heightExpression;
};

// ISF IMPORTED image
struct ISFImport {
    std::string name;
    std::string path;    // resolved relative to the shader file
};

// Parsed ISF shader data
struct ISFShaderData {
    std::string path;
    bool isISF = false;
    std::string description;
    std::string credit;
    std::vector<std::string> categories;
    std::vector<ISFInput> inputs;
    std::vector<ISFPass> passes;
    std::vector<ISFImport> imports;
    std::string fragmentSource;
    std::string vertexSource;          // Optional .vs file next to the .fs
    bool hasCustomVertexShader = false;
    bool noUnpremult = false;          // fractal_no_unpremult directive

    int countInputs(ISFInputType type) const;
};

class ISFShaderLoader {
public:
    ISFShaderLoader();
    ~ISFShaderLoader();

    // Load an ISF shader from a .fs file. Also picks up a matching .vs file.
    bool loadFromFile(const std::string& filepath);

    const ISFShaderData& getData() const { return m_data; }

    // Compile into a ShaderProgram (requires a current GL context)
    std::unique_ptr<ShaderProgram> compile();

    // Recursively scan a directory for .fs files (parses headers only, no GL)
    static std::vector<ISFShaderData> scanDirectory(const std::string& directory);

    // Evaluate an ISF size expression such as "floor($WIDTH*0.25)".
    // Supports + - * / % ( ), numbers, $VARS and floor/ceil/round/min/max/abs/sqrt/pow.
    static float evaluateExpression(const std::string& expr,
                                    const std::function<float(const std::string&)>& lookup,
                                    bool* ok = nullptr);

private:
    void parseISFHeader(const std::string& jsonText);
    static ISFInputType parseInputType(const std::string& typeStr);
    static std::string preprocessBody(const std::string& source);

    ISFShaderData m_data;
};

} // namespace Fractal
