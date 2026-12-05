// StageVisualModules.cpp - Stage visualizers & MilkDrop-compatible feedback modules

#include "modules/StageVisualModules.h"
#include "core/GL.h"
#include "core/Platform.h"
#include "core/RenderTarget.h"
#include "core/Renderer.h"
#include "core/ShaderProgram.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>

namespace fs = std::filesystem;

namespace Fractal {

namespace {

const char* s_milkWarpVert = R"(#version 330 core
layout(location = 0) in vec2 position;
layout(location = 1) in vec2 texCoord;
out vec2 vUV;
void main() {
    vUV = texCoord;
    gl_Position = vec4(position, 0.0, 1.0);
}
)";

const char* s_milkWarpFrag = R"(#version 330 core
uniform sampler2D uPrev;
uniform sampler2D uInput;
uniform sampler2D uWaveTex;
uniform sampler2D uFftTex;
uniform int uHasInput;
uniform int uHasWaveTex;
uniform int uHasFftTex;

uniform float uTime;
uniform vec2 uResolution;
uniform float uZoom;
uniform float uZoomExp;
uniform float uRotation;
uniform float uWarp;
uniform float uWarpScale;
uniform float uDecay;
uniform vec2 uCenter;
uniform vec2 uShift;
uniform vec2 uStretch;
uniform float uSwirl;
uniform int uWaveMode;
uniform float uWaveGain;
uniform float uHueShift;
uniform float uWaveHue;
uniform int uUseMilkRgb;
uniform vec3 uWaveRGB;
uniform float uWaveAlpha;
uniform vec2 uWavePos;
uniform float uWaveMystery;
uniform int uColorStyle;
uniform int uSymmetry;
uniform float uChromatic;
uniform vec4 uObColor;
uniform float uObSize;
uniform vec4 uIbColor;
uniform float uIbSize;
uniform float uAudioDrive;
uniform float uBass;
uniform float uMid;
uniform float uHigh;
uniform float uVolume;
uniform float uOnset;
uniform float uBeat;

in vec2 vUV;
out vec4 fragColor;

const float kPi = 3.14159265359;
const float kTau = 6.28318530718;

vec3 hsv2rgb(vec3 c) {
    vec3 p = abs(fract(c.xxx + vec3(1.0, 2.0 / 3.0, 1.0 / 3.0)) * 6.0 - 3.0);
    return c.z * mix(vec3(1.0), clamp(p - 1.0, 0.0, 1.0), c.y);
}

vec3 hueShift3(vec3 col, float shift) {
    const vec3 k = vec3(0.57735027);
    float a = shift * kTau;
    float c = cos(a);
    float s = sin(a);
    return col * c + cross(k, col) * s + k * dot(k, col) * (1.0 - c);
}

vec2 mirrorUV(vec2 uv) {
    vec2 m = mod(uv, 2.0);
    return 1.0 - abs(m - 1.0);
}

vec3 stylePalette(int style, float p, float baseHue) {
    float t = fract(p);
    if (style == 1) {
        // Cyber Neon: deep indigo -> electric cyan -> hot magenta -> cyan
        vec3 c0 = vec3(0.10, 0.04, 0.42);
        vec3 c1 = vec3(0.02, 0.90, 1.00);
        vec3 c2 = vec3(1.00, 0.14, 0.68);
        if (t < 0.333) return mix(c0, c1, t * 3.0);
        if (t < 0.666) return mix(c1, c2, (t - 0.333) * 3.0);
        return mix(c2, c0, (t - 0.666) * 3.0);
    } else if (style == 2) {
        // Acid Prism: toxic lime -> turquoise -> ultraviolet
        vec3 c0 = vec3(0.45, 1.00, 0.12);
        vec3 c1 = vec3(0.00, 0.88, 0.85);
        vec3 c2 = vec3(0.58, 0.10, 1.00);
        if (t < 0.333) return mix(c0, c1, t * 3.0);
        if (t < 0.666) return mix(c1, c2, (t - 0.333) * 3.0);
        return mix(c2, c0, (t - 0.666) * 3.0);
    } else if (style == 3) {
        // Molten Gold: ember crimson -> blazing gold -> amber
        vec3 c0 = vec3(0.85, 0.08, 0.12);
        vec3 c1 = vec3(1.00, 0.65, 0.08);
        vec3 c2 = vec3(1.00, 0.95, 0.55);
        if (t < 0.333) return mix(c0, c1, t * 3.0);
        if (t < 0.666) return mix(c1, c2, (t - 0.333) * 3.0);
        return mix(c2, c0, (t - 0.666) * 3.0);
    } else if (style == 4) {
        // Deep Biolume: abyssal blue -> bioluminescent teal -> seafoam
        vec3 c0 = vec3(0.03, 0.16, 0.68);
        vec3 c1 = vec3(0.00, 0.88, 0.72);
        vec3 c2 = vec3(0.55, 1.00, 0.82);
        if (t < 0.333) return mix(c0, c1, t * 3.0);
        if (t < 0.666) return mix(c1, c2, (t - 0.333) * 3.0);
        return mix(c2, c0, (t - 0.666) * 3.0);
    } else if (style == 5) {
        // Ultraviolet: royal purple -> neon orchid -> icy lavender
        vec3 c0 = vec3(0.28, 0.04, 0.65);
        vec3 c1 = vec3(0.86, 0.22, 1.00);
        vec3 c2 = vec3(0.58, 0.82, 1.00);
        if (t < 0.333) return mix(c0, c1, t * 3.0);
        if (t < 0.666) return mix(c1, c2, (t - 0.333) * 3.0);
        return mix(c2, c0, (t - 0.666) * 3.0);
    }
    return hsv2rgb(vec3(fract(baseHue + p * 0.22), 0.90, 1.0));
}

float sampleFft(float t) {
    if (uHasFftTex != 1) return 0.0;
    return texture(uFftTex, vec2(clamp(t, 0.0, 1.0), 0.5)).r;
}

float sampleWave(float t) {
    float u = fract(t);
    float w = 0.0;
    if (uHasWaveTex == 1) {
        w = texture(uWaveTex, vec2(u, 0.5)).r * 2.0 - 1.0;
    }
    float carrier = 0.20 * (sin(u * kTau * 3.0 + uTime * 2.2) * 0.65
                          + cos(u * kTau * 7.0 - uTime * 1.6) * 0.35);
    float silenceMix = (uHasWaveTex == 1) ? smoothstep(0.018, 0.003, uVolume) : 1.0;
    float reactive = w * (2.4 + uAudioDrive * (1.8 + uVolume * 2.0 + uBass * 1.4));
    return mix(reactive, carrier, silenceMix) * uWaveGain;
}

void main() {
    float aspect = uResolution.x / max(1.0, uResolution.y);
    vec2 rel = vUV - uCenter;
    vec2 pa = vec2(rel.x * aspect, rel.y);

    // Optional kaleidoscope symmetry folding
    if (uSymmetry > 1) {
        float seg = kTau / float(uSymmetry);
        float a0 = atan(pa.y, pa.x);
        float r0 = length(pa);
        float af = mod(a0 + seg * 0.5, seg) - seg * 0.5;
        af = abs(af);
        pa = vec2(cos(af), sin(af)) * r0;
    }

    float r = length(pa);
    float ang = (r > 1e-5) ? atan(pa.y, pa.x) : 0.0;

    // Audio-driven radial zoom with MilkDrop zoomExp + rotation + swirl + stretch
    float kick = uBass * 0.75 + uOnset * 0.65 + uBeat * 0.35;
    float baseZoom = max(0.25, uZoom * (1.0 + kick * uAudioDrive * 0.075));
    float zoomPow = pow(2.0, clamp(-r * (uZoomExp - 1.0), -3.0, 3.0));
    float effZoom = clamp(pow(baseZoom, zoomPow), 0.55, 1.85);
    float effRot = uRotation + (uHigh - uMid * 0.5) * uAudioDrive * 0.075;
    float effSwirl = uSwirl * (1.0 + kick * uAudioDrive * 0.75);
    float theta = effRot + effSwirl * exp(-r * 1.6);

    float cs = cos(theta);
    float sn = sin(theta);
    vec2 stretchedPa = pa / max(vec2(0.5), uStretch);
    vec2 rotPa = mat2(cs, -sn, sn, cs) * (stretchedPa / effZoom);

    // Multi-octave trig turbulence warp field
    vec2 wp = pa * uWarpScale;
    vec2 warpVec = vec2(
        sin(wp.y * 2.1 + uTime * 1.3 + cos(wp.x * 1.7 - uTime * 0.9)),
        cos(wp.x * 2.1 - uTime * 1.1 + sin(wp.y * 1.9 + uTime * 0.8))
    );
    warpVec += 0.5 * vec2(
        sin(wp.x * 3.7 - wp.y * 2.9 + uTime * 1.8),
        cos(wp.y * 3.5 + wp.x * 2.7 - uTime * 1.5)
    );
    float warpAmt = uWarp * 0.016 * (1.0 + (uBass + uOnset * 0.8) * uAudioDrive * 0.9);

    vec2 warpedUV = vec2(rotPa.x / aspect, rotPa.y) + uCenter - uShift + warpVec * warpAmt;

    // Chromatic feedback dispersion
    vec3 prevCol;
    if (uChromatic > 0.001) {
        vec2 dir = normalize(rel + vec2(1e-5)) * (uChromatic * 0.0055 * (0.5 + r));
        prevCol.r = texture(uPrev, mirrorUV(warpedUV + dir)).r;
        prevCol.g = texture(uPrev, mirrorUV(warpedUV)).g;
        prevCol.b = texture(uPrev, mirrorUV(warpedUV - dir)).b;
    } else {
        prevCol = texture(uPrev, mirrorUV(warpedUV)).rgb;
    }

    // Decay with black-floor subtraction so trails never lock at white or mud-gray
    float safeDecay = clamp(uDecay, 0.70, 0.982);
    prevCol = max(vec3(0.0), hueShift3(prevCol, uHueShift) * safeDecay - vec3(0.0025));

    // Wave coordinates relative to configurable MilkDrop wave center
    vec2 wRel = vUV - uWavePos;
    vec2 wPa = vec2(wRel.x * aspect, wRel.y);
    float wr = length(wPa);
    float wang = (wr > 1e-5) ? atan(wPa.y, wPa.x) : 0.0;

    float waveGlow = 0.0;
    float waveParam = 0.0;

    if (uWaveMode == 0) {
        // Ring
        float t = wang / kTau + 0.5;
        float w = sampleWave(t);
        float fft = sampleFft(abs(t - 0.5) * 1.4);
        float targetR = 0.25 + 0.07 * uWaveMystery + 0.14 * w + (0.06 * fft + 0.08 * uBass) * uAudioDrive;
        float d = abs(wr - targetR);
        waveGlow = smoothstep(0.020, 0.002, d) + 0.35 * exp(-d * 52.0);
        waveParam = t;
    } else if (uWaveMode == 1) {
        // Horizontal oscilloscope + FFT energy
        float t = vUV.x;
        float w = sampleWave(t);
        float fft = sampleFft(t * 0.75);
        float targetY = uWavePos.y + 0.22 * w + 0.06 * (fft - 0.35) * uAudioDrive;
        float d = abs(vUV.y - targetY);
        waveGlow = smoothstep(0.018, 0.002, d) + 0.35 * exp(-d * 54.0);
        waveParam = t;
    } else if (uWaveMode == 2) {
        // Radial Burst
        float t = fract((wang / kTau + 0.5) * 3.0);
        float w = sampleWave(t);
        float fft = sampleFft(fract(t * 0.5));
        float spokes = abs(sin(wang * 8.0 + uTime * 1.4 + w * 2.5));
        float spokeLine = smoothstep(0.16, 0.0, spokes) * smoothstep(0.75, 0.04, wr);
        float ringD = abs(wr - (0.19 + 0.14 * abs(w) + (0.07 * uHigh + 0.06 * fft) * uAudioDrive));
        float ringGlow = smoothstep(0.018, 0.002, ringD) + 0.35 * exp(-ringD * 48.0);
        waveGlow = max(ringGlow, spokeLine * (0.45 + 0.8 * (uVolume + uOnset) * uAudioDrive));
        waveParam = wang / kTau + 0.5;
    } else if (uWaveMode == 3) {
        // Spiral
        float turns = 3.5 + uWaveMystery * 1.5;
        float spiralArg = wr * turns * kTau - wang - uTime * 1.6;
        float w = sampleWave(fract(wr * 1.5 + wang / kTau));
        float d = abs(sin((spiralArg + w * 2.2) * 0.5)) * (0.14 + wr * 0.35);
        float envelope = smoothstep(0.85, 0.02, wr);
        waveGlow = (smoothstep(0.028, 0.003, d) + 0.35 * exp(-d * 38.0)) * envelope;
        waveParam = wr;
    } else if (uWaveMode == 4) {
        // Dual Lissajous ribbon
        float t = wang / kTau + 0.5;
        float w = sampleWave(t);
        float r1 = 0.23 + 0.11 * sin(wang * 2.0 + uTime * 1.4 + uWaveMystery) + 0.12 * w;
        float r2 = 0.23 + 0.11 * cos(wang * 3.0 - uTime * 1.1) - 0.12 * w;
        float d = min(abs(wr - r1), abs(wr - r2));
        waveGlow = smoothstep(0.018, 0.002, d) + 0.38 * exp(-d * 54.0);
        waveParam = t + 0.25;
    } else if (uWaveMode == 5) {
        // Star Mandala
        float petals = 5.0 + floor(abs(uWaveMystery) * 5.0);
        float t = fract((wang / kTau + 0.5) * 2.0);
        float w = sampleWave(t);
        float starR = 0.23 + (0.10 + 0.08 * uMid * uAudioDrive) * cos(wang * petals + uTime * 0.8) + 0.11 * w + 0.06 * uBass * uAudioDrive;
        float d = abs(wr - starR);
        float inner = abs(wr - starR * 0.52);
        waveGlow = smoothstep(0.020, 0.002, min(d, inner)) + 0.35 * exp(-min(d, inner) * 50.0);
        waveParam = wang / kTau + 0.5;
    } else {
        // Plasma Ribbon (audio-sculpted by live waveform + FFT + bass)
        float t = vUV.x;
        float w = sampleWave(t);
        float fft = sampleFft(abs(t - 0.5) * 1.6);
        float bassAmp = (0.03 + 0.16 * uBass * uAudioDrive);
        float y1 = uWavePos.y + bassAmp * sin(t * kTau * 1.5 + uTime * 2.0) + 0.24 * w + 0.12 * (fft - 0.25) * uAudioDrive;
        float y2 = uWavePos.y - bassAmp * sin(t * kTau * 1.5 - uTime * 1.7) - 0.20 * w - 0.10 * (fft - 0.25) * uAudioDrive;
        float d = min(abs(vUV.y - y1), abs(vUV.y - y2));
        waveGlow = smoothstep(0.020, 0.002, d) + 0.36 * exp(-d * 50.0);
        waveParam = t;
    }

    vec3 waveCol;
    if (uColorStyle == 0 && uUseMilkRgb == 1) {
        vec3 shifted = hueShift3(uWaveRGB, waveParam * 0.18 + uTime * 0.03 + uHigh * uAudioDrive * 0.10);
        waveCol = clamp(shifted, 0.0, 1.0);
    } else {
        float colPhase = fract(waveParam * 0.5 + uTime * 0.04 + uHigh * uAudioDrive * 0.14);
        waveCol = stylePalette(uColorStyle, colPhase, uWaveHue);
    }
    float energy = clamp(0.45 + uVolume * 0.85 + uOnset * 0.55 + uBeat * 0.30, 0.35, 1.65);
    vec3 waveRGB = (waveCol * waveGlow * 0.85 + vec3(1.0) * (waveGlow * waveGlow * 0.22))
                 * clamp(uWaveAlpha, 0.1, 1.15) * energy;

    // Optional video input blend into the feedback loop
    vec3 col = prevCol;
    if (uHasInput == 1) {
        vec4 inp = texture(uInput, vUV);
        vec3 inVis = inp.rgb * inp.a;
        col = mix(col, max(col * 0.85, inVis), clamp(inp.a * 0.45, 0.0, 1.0));
    }

    // Saturated wave merge so colors never wash out to white in feedback
    vec3 blended = max(col, waveRGB);
    col = clamp(mix(blended, col + waveRGB * 0.32, 0.35), 0.0, 1.0);

    // Subtle outer & inner borders
    float edgeDist = min(min(vUV.x, 1.0 - vUV.x), min(vUV.y, 1.0 - vUV.y));
    if (uObSize > 0.001 && edgeDist < uObSize * 0.5) {
        col = mix(col, uObColor.rgb, clamp(uObColor.a * 0.45, 0.0, 0.45));
    }
    if (uIbSize > 0.001) {
        float ibStart = uObSize * 0.5;
        if (edgeDist >= ibStart && edgeDist < ibStart + uIbSize * 0.5) {
            col = mix(col, uIbColor.rgb, clamp(uIbColor.a * 0.45, 0.0, 0.45));
        }
    }

    fragColor = vec4(clamp(col, 0.0, 1.0), 1.0);
}
)";

// Display-only composite pass (never feeds back into ping-pong buffer!)
const char* s_milkCompFrag = R"(#version 330 core
uniform sampler2D uTex;
uniform float uEchoAlpha;
uniform float uEchoZoom;
uniform int uEchoOrient;
uniform vec4 uPostFlags; // invert, solarize, brighten, darken
uniform float uOnset;
uniform float uExposure;
uniform int uAutoBalance;

in vec2 vUV;
out vec4 fragColor;

vec2 mirrorUV(vec2 uv) {
    vec2 m = mod(uv, 2.0);
    return 1.0 - abs(m - 1.0);
}

void main() {
    vec3 col = texture(uTex, vUV).rgb;

    if (uEchoAlpha > 0.001) {
        vec2 echoUV = (vUV - 0.5) / max(0.35, uEchoZoom) + 0.5;
        if ((uEchoOrient & 1) != 0) echoUV.x = 1.0 - echoUV.x;
        if ((uEchoOrient & 2) != 0) echoUV.y = 1.0 - echoUV.y;
        vec3 echoCol = texture(uTex, mirrorUV(echoUV)).rgb;
        col = mix(col, max(col, echoCol), clamp(uEchoAlpha, 0.0, 0.65));
    }

    if (uPostFlags.z > 0.5) {
        col = pow(clamp(col, 0.0, 1.0), vec3(0.86)); // bBrighten
    }
    if (uPostFlags.w > 0.5) {
        col = pow(clamp(col, 0.0, 1.0), vec3(uAutoBalance == 1 ? 1.06 : 1.22)); // bDarken
    }
    if (uPostFlags.y > 0.5) {
        vec3 sol = abs(col - 0.5) * 2.0; // bSolarize
        if (uAutoBalance == 1) {
            float lum = dot(col, vec3(0.299, 0.587, 0.114));
            col = mix(col, sol, smoothstep(0.10, 0.38, lum));
        } else {
            col = sol;
        }
    }
    if (uPostFlags.x > 0.5) {
        if (uAutoBalance == 1) {
            float lum = dot(col, vec3(0.299, 0.587, 0.114));
            col = mix(col, 1.0 - col, smoothstep(0.06, 0.32, lum) * 0.65);
        } else {
            col = 1.0 - col; // bInvert
        }
    }

    col *= uExposure * (1.0 + clamp(uOnset, 0.0, 1.0) * 0.14);
    if (uAutoBalance == 1) {
        // Filmic highlight rolloff so overly bright presets never clip solid white
        col = col / (vec3(1.0) + col * 0.28) * 1.24;
    }

    fragColor = vec4(clamp(col, 0.0, 1.0), 1.0);
}
)";

std::string trimCopy(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

std::string toLowerCopy(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

bool parseFloatSafe(const std::string& s, float& outVal) {
    if (s.empty()) return false;
    char* endPtr = nullptr;
    const float v = std::strtof(s.c_str(), &endPtr);
    if (endPtr == s.c_str() || !std::isfinite(v)) return false;
    outVal = v;
    return true;
}

bool parseIntSafe(const std::string& s, int& outVal) {
    if (s.empty()) return false;
    char* endPtr = nullptr;
    const long v = std::strtol(s.c_str(), &endPtr, 10);
    if (endPtr == s.c_str()) return false;
    outVal = static_cast<int>(v);
    return true;
}

float rgbToHue(float r, float g, float b, float fallbackHue) {
    r = std::clamp(r, 0.0f, 1.0f);
    g = std::clamp(g, 0.0f, 1.0f);
    b = std::clamp(b, 0.0f, 1.0f);
    const float mx = std::max({r, g, b});
    const float mn = std::min({r, g, b});
    const float delta = mx - mn;
    if (delta < 1e-4f) return fallbackHue;

    float h = 0.0f;
    if (mx == r) {
        h = std::fmod((g - b) / delta, 6.0f);
    } else if (mx == g) {
        h = (b - r) / delta + 2.0f;
    } else {
        h = (r - g) / delta + 4.0f;
    }
    h /= 6.0f;
    if (h < 0.0f) h += 1.0f;
    return std::clamp(h, 0.0f, 1.0f);
}

// ===========================================================================
// Lightweight MilkDrop EEL2-subset recursive descent evaluator
// ===========================================================================

enum class MilkTokKind {
    End, Number, Ident,
    Plus, Minus, Star, Slash, Percent, Caret, Bang,
    LT, LE, GT, GE, EQ, NE, And, Or,
    LParen, RParen, Comma
};

struct MilkTok {
    MilkTokKind kind = MilkTokKind::End;
    double num = 0.0;
    std::string text;
};

bool tokenizeMilkExpr(const std::string& src, std::vector<MilkTok>& out) {
    out.clear();
    size_t i = 0;
    while (i < src.size()) {
        const unsigned char c = static_cast<unsigned char>(src[i]);
        if (std::isspace(c)) {
            ++i;
            continue;
        }
        if (std::isdigit(c) || (c == '.' && i + 1 < src.size() && std::isdigit(static_cast<unsigned char>(src[i + 1])))) {
            const size_t start = i;
            bool dot = false;
            while (i < src.size()) {
                const unsigned char ch = static_cast<unsigned char>(src[i]);
                if (std::isdigit(ch)) {
                    ++i;
                } else if (ch == '.' && !dot) {
                    dot = true;
                    ++i;
                } else {
                    break;
                }
            }
            if (i < src.size() && (src[i] == 'e' || src[i] == 'E')) {
                ++i;
                if (i < src.size() && (src[i] == '+' || src[i] == '-')) ++i;
                while (i < src.size() && std::isdigit(static_cast<unsigned char>(src[i]))) ++i;
            }
            MilkTok tok;
            tok.kind = MilkTokKind::Number;
            try {
                tok.num = std::stod(src.substr(start, i - start));
            } catch (...) {
                return false;
            }
            out.push_back(std::move(tok));
            continue;
        }
        if (std::isalpha(c) || c == '_') {
            const size_t start = i;
            while (i < src.size() && (std::isalnum(static_cast<unsigned char>(src[i])) || src[i] == '_')) {
                ++i;
            }
            MilkTok tok;
            tok.kind = MilkTokKind::Ident;
            tok.text = toLowerCopy(src.substr(start, i - start));
            out.push_back(std::move(tok));
            continue;
        }
        auto two = [&](char nxt) { return i + 1 < src.size() && src[i + 1] == nxt; };
        MilkTok tok;
        switch (c) {
            case '+': tok.kind = MilkTokKind::Plus; ++i; break;
            case '-': tok.kind = MilkTokKind::Minus; ++i; break;
            case '*': tok.kind = MilkTokKind::Star; ++i; break;
            case '/': tok.kind = MilkTokKind::Slash; ++i; break;
            case '%': tok.kind = MilkTokKind::Percent; ++i; break;
            case '^': tok.kind = MilkTokKind::Caret; ++i; break;
            case '(': tok.kind = MilkTokKind::LParen; ++i; break;
            case ')': tok.kind = MilkTokKind::RParen; ++i; break;
            case ',': tok.kind = MilkTokKind::Comma; ++i; break;
            case '!':
                if (two('=')) { tok.kind = MilkTokKind::NE; i += 2; }
                else { tok.kind = MilkTokKind::Bang; ++i; }
                break;
            case '<':
                if (two('=')) { tok.kind = MilkTokKind::LE; i += 2; }
                else { tok.kind = MilkTokKind::LT; ++i; }
                break;
            case '>':
                if (two('=')) { tok.kind = MilkTokKind::GE; i += 2; }
                else { tok.kind = MilkTokKind::GT; ++i; }
                break;
            case '=':
                if (two('=')) { tok.kind = MilkTokKind::EQ; i += 2; }
                else { return false; }
                break;
            case '&':
                tok.kind = MilkTokKind::And;
                i += two('&') ? 2 : 1;
                break;
            case '|':
                tok.kind = MilkTokKind::Or;
                i += two('|') ? 2 : 1;
                break;
            default:
                return false;
        }
        out.push_back(std::move(tok));
    }
    out.push_back(MilkTok{MilkTokKind::End, 0.0, ""});
    return true;
}

class MilkExprParser {
public:
    MilkExprParser(const std::vector<MilkTok>& toks,
                   std::unordered_map<std::string, double>& vars,
                   unsigned& rng)
        : m_toks(toks), m_vars(vars), m_rng(rng) {}

    bool eval(double& outVal) {
        m_ok = true;
        outVal = parseOr();
        if (!m_ok || peek().kind != MilkTokKind::End || !std::isfinite(outVal)) {
            return false;
        }
        return true;
    }

private:
    const std::vector<MilkTok>& m_toks;
    std::unordered_map<std::string, double>& m_vars;
    unsigned& m_rng;
    size_t m_pos = 0;
    bool m_ok = true;

    const MilkTok& peek() const {
        return m_toks[std::min(m_pos, m_toks.size() - 1)];
    }
    const MilkTok& advance() {
        const MilkTok& t = peek();
        if (m_pos + 1 < m_toks.size()) ++m_pos;
        return t;
    }
    bool match(MilkTokKind k) {
        if (peek().kind == k) {
            advance();
            return true;
        }
        return false;
    }

    double nextRand() {
        m_rng = m_rng * 1664525u + 1013904223u;
        return static_cast<double>(m_rng >> 8) / static_cast<double>(1u << 24);
    }

    double parseOr() {
        double v = parseAnd();
        while (match(MilkTokKind::Or)) {
            const double r = parseAnd();
            v = ((v != 0.0) || (r != 0.0)) ? 1.0 : 0.0;
        }
        return v;
    }

    double parseAnd() {
        double v = parseEq();
        while (match(MilkTokKind::And)) {
            const double r = parseEq();
            v = ((v != 0.0) && (r != 0.0)) ? 1.0 : 0.0;
        }
        return v;
    }

    double parseEq() {
        double v = parseCmp();
        while (peek().kind == MilkTokKind::EQ || peek().kind == MilkTokKind::NE) {
            const MilkTokKind op = advance().kind;
            const double r = parseCmp();
            v = (op == MilkTokKind::EQ) ? (std::fabs(v - r) < 1e-7 ? 1.0 : 0.0)
                                        : (std::fabs(v - r) >= 1e-7 ? 1.0 : 0.0);
        }
        return v;
    }

    double parseCmp() {
        double v = parseAdd();
        while (peek().kind == MilkTokKind::LT || peek().kind == MilkTokKind::LE ||
               peek().kind == MilkTokKind::GT || peek().kind == MilkTokKind::GE) {
            const MilkTokKind op = advance().kind;
            const double r = parseAdd();
            if (op == MilkTokKind::LT) v = (v < r) ? 1.0 : 0.0;
            else if (op == MilkTokKind::LE) v = (v <= r) ? 1.0 : 0.0;
            else if (op == MilkTokKind::GT) v = (v > r) ? 1.0 : 0.0;
            else v = (v >= r) ? 1.0 : 0.0;
        }
        return v;
    }

    double parseAdd() {
        double v = parseMul();
        while (peek().kind == MilkTokKind::Plus || peek().kind == MilkTokKind::Minus) {
            const MilkTokKind op = advance().kind;
            const double r = parseMul();
            v = (op == MilkTokKind::Plus) ? (v + r) : (v - r);
        }
        return v;
    }

    double parseMul() {
        double v = parseUnary();
        while (peek().kind == MilkTokKind::Star || peek().kind == MilkTokKind::Slash ||
               peek().kind == MilkTokKind::Percent) {
            const MilkTokKind op = advance().kind;
            const double r = parseUnary();
            if (op == MilkTokKind::Star) {
                v *= r;
            } else if (op == MilkTokKind::Slash) {
                v = (std::fabs(r) < 1e-9) ? 0.0 : (v / r);
            } else {
                const long long ib = static_cast<long long>(std::llround(r));
                v = (ib == 0) ? 0.0 : static_cast<double>(static_cast<long long>(std::llround(v)) % ib);
            }
        }
        return v;
    }

    double parseUnary() {
        if (match(MilkTokKind::Plus)) return parseUnary();
        if (match(MilkTokKind::Minus)) return -parseUnary();
        if (match(MilkTokKind::Bang)) return (parseUnary() == 0.0) ? 1.0 : 0.0;
        return parsePow();
    }

    double parsePow() {
        const double v = parsePrimary();
        if (match(MilkTokKind::Caret)) {
            const double e = parseUnary();
            const double p = std::pow(v, e);
            return std::isfinite(p) ? p : 0.0;
        }
        return v;
    }

    double callFn(const std::string& fn, const std::vector<double>& args) {
        auto a = [&](size_t idx) -> double { return idx < args.size() ? args[idx] : 0.0; };
        if (fn == "sin") return std::sin(a(0));
        if (fn == "cos") return std::cos(a(0));
        if (fn == "tan") {
            const double v = std::tan(a(0));
            return std::isfinite(v) ? std::clamp(v, -1e4, 1e4) : 0.0;
        }
        if (fn == "asin") return std::asin(std::clamp(a(0), -1.0, 1.0));
        if (fn == "acos") return std::acos(std::clamp(a(0), -1.0, 1.0));
        if (fn == "atan") return std::atan(a(0));
        if (fn == "atan2") return std::atan2(a(0), a(1));
        if (fn == "sinh") return std::sinh(std::clamp(a(0), -10.0, 10.0));
        if (fn == "cosh") return std::cosh(std::clamp(a(0), -10.0, 10.0));
        if (fn == "tanh") return std::tanh(a(0));
        if (fn == "abs") return std::fabs(a(0));
        if (fn == "sqrt") return std::sqrt(std::max(0.0, a(0)));
        if (fn == "sqr") return a(0) * a(0);
        if (fn == "pow") {
            const double p = std::pow(a(0), a(1));
            return std::isfinite(p) ? p : 0.0;
        }
        if (fn == "exp") {
            const double e = std::exp(std::clamp(a(0), -20.0, 20.0));
            return std::isfinite(e) ? e : 0.0;
        }
        if (fn == "log") return std::log(std::max(1e-9, a(0)));
        if (fn == "log10") return std::log10(std::max(1e-9, a(0)));
        if (fn == "floor") return std::floor(a(0));
        if (fn == "ceil") return std::ceil(a(0));
        if (fn == "int") return (a(0) >= 0.0) ? std::floor(a(0)) : std::ceil(a(0));
        if (fn == "sign") return (a(0) > 0.0) ? 1.0 : ((a(0) < 0.0) ? -1.0 : 0.0);
        if (fn == "min") return std::min(a(0), a(1));
        if (fn == "max") return std::max(a(0), a(1));
        if (fn == "clamp") {
            const double lo = std::min(a(1), a(2));
            const double hi = std::max(a(1), a(2));
            return std::clamp(a(0), lo, hi);
        }
        if (fn == "if") return (a(0) != 0.0) ? a(1) : a(2);
        if (fn == "above") return (a(0) > a(1)) ? 1.0 : 0.0;
        if (fn == "below") return (a(0) < a(1)) ? 1.0 : 0.0;
        if (fn == "equal") return (std::fabs(a(0) - a(1)) < 1e-6) ? 1.0 : 0.0;
        if (fn == "bnot") return (a(0) == 0.0) ? 1.0 : 0.0;
        if (fn == "band") return (a(0) != 0.0 && a(1) != 0.0) ? 1.0 : 0.0;
        if (fn == "bor") return (a(0) != 0.0 || a(1) != 0.0) ? 1.0 : 0.0;
        if (fn == "sigmoid") {
            const double x = std::clamp(a(0) * (args.size() > 1 ? a(1) : 1.0), -20.0, 20.0);
            return 1.0 / (1.0 + std::exp(-x));
        }
        if (fn == "rand") {
            const double n = a(0);
            if (n <= 0.0) return nextRand();
            if (n <= 1.0) return nextRand() * n;
            return std::floor(nextRand() * n);
        }
        return 0.0;
    }

    double parsePrimary() {
        const MilkTok& t = peek();
        if (t.kind == MilkTokKind::Number) {
            advance();
            return t.num;
        }
        if (t.kind == MilkTokKind::Ident) {
            const std::string name = advance().text;
            if (match(MilkTokKind::LParen)) {
                std::vector<double> args;
                if (peek().kind != MilkTokKind::RParen) {
                    args.push_back(parseOr());
                    while (match(MilkTokKind::Comma)) {
                        args.push_back(parseOr());
                    }
                }
                if (!match(MilkTokKind::RParen)) {
                    m_ok = false;
                    return 0.0;
                }
                return callFn(name, args);
            }
            if (name == "pi") return 3.14159265358979323846;
            if (name == "e") return 2.71828182845904523536;
            const auto it = m_vars.find(name);
            return (it != m_vars.end()) ? it->second : 0.0;
        }
        if (match(MilkTokKind::LParen)) {
            const double v = parseOr();
            if (!match(MilkTokKind::RParen)) {
                m_ok = false;
                return 0.0;
            }
            return v;
        }
        m_ok = false;
        return 0.0;
    }
};

bool evalMilkExpr(const std::string& expr,
                  std::unordered_map<std::string, double>& vars,
                  unsigned& rng,
                  double& outVal) {
    std::vector<MilkTok> toks;
    if (!tokenizeMilkExpr(expr, toks)) return false;
    MilkExprParser parser(toks, vars, rng);
    return parser.eval(outVal);
}

std::string stripLineComment(const std::string& s) {
    const size_t cPos = s.find("//");
    return (cPos == std::string::npos) ? s : s.substr(0, cPos);
}

int parseIndexedKeySuffix(const std::string& key, const std::string& prefix) {
    if (key.rfind(prefix, 0) != 0) return -1;
    int idx = -1;
    if (!parseIntSafe(key.substr(prefix.size()), idx) || idx < 0) return -1;
    return idx;
}

std::string resolveRelativeMilkPath(const std::string& path) {
    std::string resolved = Platform::resolvePath(path);
    std::error_code ec;
    if (fs::exists(fs::u8path(resolved), ec)) return resolved;
    fs::path pExe = fs::u8path(Platform::executableDir()) / "Presets" / fs::u8path(path).filename();
    if (fs::exists(pExe, ec)) return pExe.u8string();
    return resolved;
}

} // namespace

MilkWarpModule::MilkWarpModule()
    : Module("MilkWarp", ModuleCategory::Effect) {
    m_description = "MilkDrop feedback warp synthesizer (.milk scalars + per_frame EEL2 scripts, folder auto-cycle, echo & waves)";
    setInputCount(1);
    m_inputNames = {"Video (Optional)"};

    addFile("Milk Preset", "MilkDrop Preset (*.milk)|*.milk|All files|*.*");
    addFolder("Milk Folder");
    addEvent("Reload");
    addEvent("Prev Preset");
    addEvent("Next Preset");
    addEvent("Random Preset");
    addFloat("Auto Cycle (s)", 0.0f, 0.0f, 120.0f);
    addBool("Run Milk Scripts", true);
    addFloat("Zoom", 1.03f, 0.85f, 1.20f);
    addFloat("Rotation", 0.02f, -0.35f, 0.35f);
    addFloat("Warp", 0.35f, 0.0f, 2.5f);
    addFloat("Warp Scale", 2.5f, 0.5f, 8.0f);
    addFloat("Decay", 0.96f, 0.75f, 0.998f);
    addFloat("Center X", 0.5f, 0.0f, 1.0f);
    addFloat("Center Y", 0.5f, 0.0f, 1.0f);
    addFloat("Shift X", 0.0f, -0.08f, 0.08f);
    addFloat("Shift Y", 0.0f, -0.08f, 0.08f);
    addFloat("Swirl", 0.15f, -1.5f, 1.5f);
    addEnum("Wave Mode", 0, {"Ring", "Horizontal", "Radial Burst", "Spiral", "Dual Lissajous", "Star Mandala", "Plasma Ribbon"});
    addFloat("Wave Gain", 1.0f, 0.0f, 4.0f);
    addFloat("Hue Shift", 0.008f, -0.08f, 0.08f);
    addFloat("Wave Hue", 0.55f, 0.0f, 1.0f);
    addEnum("Color Style", 0, {"Preset / Hue", "Cyber Neon", "Acid Prism", "Molten Gold", "Deep Biolume", "Ultraviolet"});
    addInt("Symmetry", 1, 1, 12);
    addFloat("Chromatic Split", 0.12f, 0.0f, 1.0f);
    addFloat("Echo Alpha", 0.0f, 0.0f, 0.75f);
    addFloat("Echo Zoom", 1.0f, 0.5f, 2.0f);
    addFloat("Audio Drive", 0.6f, 0.0f, 2.5f);
    addBool("Auto Balance", true);
    addFloat("Exposure", 1.0f, 0.25f, 3.0f);
}

bool MilkWarpModule::initialize(int width, int height) {
    if (!Module::initialize(width, height)) return false;

    m_shader = std::make_unique<ShaderProgram>();
    if (!m_shader->compileFromSource(s_milkWarpVert, s_milkWarpFrag)) {
        m_shader.reset();
        Module::shutdown();
        return false;
    }

    m_compShader = std::make_unique<ShaderProgram>();
    if (!m_compShader->compileFromSource(s_milkWarpVert, s_milkCompFrag)) {
        m_compShader.reset();
        m_shader.reset();
        Module::shutdown();
        return false;
    }

    for (int i = 0; i < 2; ++i) {
        m_ping[i] = std::make_unique<RenderTarget>();
        if (!m_ping[i]->create(width, height)) {
            shutdown();
            return false;
        }
        m_ping[i]->clear(0.0f, 0.0f, 0.0f, 1.0f);
    }
    m_writeIdx = 0;

    const std::string folder = getString("Milk Folder");
    const std::string preset = getString("Milk Preset");

    m_loadedFolderPath = folder;
    if (!folder.empty()) {
        scanMilkFolder(folder);
    } else if (!preset.empty()) {
        std::error_code ec;
        fs::path parent = fs::u8path(resolveRelativeMilkPath(preset)).parent_path();
        if (fs::is_directory(parent, ec)) {
            scanMilkFolder(parent.u8string());
        }
    }

    m_loadedPresetPath = preset;
    if (!preset.empty()) {
        loadMilkPreset(preset);
    } else if (!m_playlist.empty()) {
        if (auto* p = getParameter("Milk Preset")) {
            p->stringValue = m_playlist[0];
        }
        m_loadedPresetPath = m_playlist[0];
        m_playlistIndex = 0;
        loadMilkPreset(m_playlist[0]);
    }
    return true;
}

void MilkWarpModule::shutdown() {
    m_compShader.reset();
    m_ping[0].reset();
    m_ping[1].reset();
    m_writeIdx = 0;
    Module::shutdown();
}

void MilkWarpModule::scanMilkFolder(const std::string& folderPath) {
    m_playlist.clear();
    m_playlistIndex = -1;
    if (folderPath.empty()) return;

    const std::string resolved = Platform::resolvePath(folderPath);
    std::error_code ec;
    fs::path dir = fs::u8path(resolved);
    if (!fs::is_directory(dir, ec)) return;

    for (auto it = fs::recursive_directory_iterator(dir, fs::directory_options::skip_permission_denied, ec);
         !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (!it->is_regular_file(ec)) continue;
        if (toLowerCopy(it->path().extension().u8string()) == ".milk") {
            m_playlist.push_back(it->path().u8string());
        }
    }
    std::sort(m_playlist.begin(), m_playlist.end());

    if (!m_loadedPresetPath.empty() && !m_playlist.empty()) {
        const std::string curCanon = fs::weakly_canonical(fs::u8path(resolveRelativeMilkPath(m_loadedPresetPath)), ec).u8string();
        for (size_t i = 0; i < m_playlist.size(); ++i) {
            if (fs::weakly_canonical(fs::u8path(m_playlist[i]), ec).u8string() == curCanon) {
                m_playlistIndex = static_cast<int>(i);
                break;
            }
        }
    }
}

bool MilkWarpModule::stepMilkPreset(int delta, bool randomPick) {
    if (m_playlist.empty()) return false;
    const int n = static_cast<int>(m_playlist.size());
    int nextIdx = 0;
    if (randomPick && n > 1) {
        m_rngState = m_rngState * 1664525u + 1013904223u;
        nextIdx = static_cast<int>((m_rngState >> 8) % static_cast<unsigned>(n));
        if (nextIdx == m_playlistIndex) {
            nextIdx = (nextIdx + 1) % n;
        }
    } else {
        const int base = (m_playlistIndex >= 0) ? m_playlistIndex : 0;
        nextIdx = ((base + delta) % n + n) % n;
    }

    m_playlistIndex = nextIdx;
    const std::string& targetPath = m_playlist[static_cast<size_t>(nextIdx)];
    if (auto* p = getParameter("Milk Preset")) {
        p->stringValue = targetPath;
    }
    m_loadedPresetPath = targetPath;
    return loadMilkPreset(targetPath);
}

bool MilkWarpModule::loadMilkPreset(const std::string& path) {
    if (path.empty()) return false;

    const std::string resolved = resolveRelativeMilkPath(path);
    std::ifstream file(fs::u8path(resolved), std::ios::binary);
    if (!file || !file.is_open()) return false;

    auto setClampedFloat = [this](const std::string& paramName, float value) {
        if (auto* p = getParameter(paramName)) {
            p->floatValue = std::clamp(value, p->minValue, p->maxValue);
        }
    };

    // Reset preset-derived state to MilkDrop defaults
    m_initStmts.clear();
    m_perFrameStmts.clear();
    m_milkVars.clear();
    m_frameCount = 0;
    m_hasMilkPreset = false;
    m_hasMilkRgb = false;
    m_milkZoomExp = 1.0f;
    m_milkSx = 1.0f;
    m_milkSy = 1.0f;
    m_milkWaveR = 1.0f;
    m_milkWaveG = 1.0f;
    m_milkWaveB = 1.0f;
    m_milkWaveA = 0.9f;
    m_milkWaveX = 0.5f;
    m_milkWaveY = 0.5f;
    m_milkWaveMystery = 0.0f;
    m_milkEchoOrient = 0;
    m_milkInvert = false;
    m_milkSolarize = false;
    m_milkBrighten = false;
    m_milkDarken = false;
    m_milkObSize = 0.0f; m_milkObR = 0.0f; m_milkObG = 0.0f; m_milkObB = 0.0f; m_milkObA = 0.0f;
    m_milkIbSize = 0.0f; m_milkIbR = 0.0f; m_milkIbG = 0.0f; m_milkIbB = 0.0f; m_milkIbA = 0.0f;

    setClampedFloat("Echo Alpha", 0.0f);
    setClampedFloat("Echo Zoom", 1.0f);

    std::map<int, std::string> initLines;
    std::map<int, std::string> perFrameLines;

    bool sawSection = false;
    bool inPreset00 = false;
    bool anyRecognized = false;

    std::string line;
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const std::string trimmed = trimCopy(line);
        if (trimmed.empty() || trimmed[0] == ';' || trimmed[0] == '#' ||
            trimmed.rfind("//", 0) == 0) {
            continue;
        }

        if (trimmed.front() == '[' && trimmed.back() == ']') {
            sawSection = true;
            inPreset00 = (toLowerCopy(trimmed) == "[preset00]");
            continue;
        }

        if (sawSection && !inPreset00) continue;

        const size_t eqPos = trimmed.find('=');
        if (eqPos == std::string::npos) continue;

        const std::string key = toLowerCopy(trimCopy(trimmed.substr(0, eqPos)));
        const std::string val = trimCopy(trimmed.substr(eqPos + 1));

        const int initIdx = parseIndexedKeySuffix(key, "per_frame_init_");
        if (initIdx >= 0) {
            initLines[initIdx] = stripLineComment(val);
            anyRecognized = true;
            continue;
        }
        const int pfIdx = parseIndexedKeySuffix(key, "per_frame_");
        if (pfIdx >= 0) {
            perFrameLines[pfIdx] = stripLineComment(val);
            anyRecognized = true;
            continue;
        }

        float fVal = 0.0f;
        int iVal = 0;

        if (key == "zoom" && parseFloatSafe(val, fVal)) {
            setClampedFloat("Zoom", fVal);
            anyRecognized = true;
        } else if ((key == "zoomexp" || key == "fzoomexp") && parseFloatSafe(val, fVal)) {
            m_milkZoomExp = std::clamp(fVal, 0.2f, 4.0f);
            anyRecognized = true;
        } else if (key == "rot" && parseFloatSafe(val, fVal)) {
            setClampedFloat("Rotation", fVal);
            anyRecognized = true;
        } else if (key == "warp" && parseFloatSafe(val, fVal)) {
            setClampedFloat("Warp", fVal);
            anyRecognized = true;
        } else if ((key == "fwarpscale" || key == "warpscale") && parseFloatSafe(val, fVal)) {
            setClampedFloat("Warp Scale", fVal);
            anyRecognized = true;
        } else if ((key == "decay" || key == "fdecay") && parseFloatSafe(val, fVal)) {
            setClampedFloat("Decay", std::min(fVal, 0.982f));
            anyRecognized = true;
        } else if (key == "cx" && parseFloatSafe(val, fVal)) {
            setClampedFloat("Center X", fVal);
            anyRecognized = true;
        } else if (key == "cy" && parseFloatSafe(val, fVal)) {
            setClampedFloat("Center Y", fVal);
            anyRecognized = true;
        } else if (key == "dx" && parseFloatSafe(val, fVal)) {
            setClampedFloat("Shift X", fVal);
            anyRecognized = true;
        } else if (key == "dy" && parseFloatSafe(val, fVal)) {
            setClampedFloat("Shift Y", fVal);
            anyRecognized = true;
        } else if (key == "sx" && parseFloatSafe(val, fVal)) {
            m_milkSx = std::clamp(fVal, 0.85f, 1.18f);
            anyRecognized = true;
        } else if (key == "sy" && parseFloatSafe(val, fVal)) {
            m_milkSy = std::clamp(fVal, 0.85f, 1.18f);
            anyRecognized = true;
        } else if ((key == "wave_mode" || key == "nwavemode") && parseIntSafe(val, iVal)) {
            if (auto* p = getParameter("Wave Mode")) {
                const int count = static_cast<int>(p->enumValues.size());
                if (count > 0) {
                    const int idx = ((iVal % count) + count) % count;
                    p->intValue = p->enumValues[static_cast<size_t>(idx)];
                }
            }
            anyRecognized = true;
        } else if (key == "wave_r" && parseFloatSafe(val, fVal)) {
            m_milkWaveR = std::clamp(fVal, 0.0f, 1.0f);
            m_hasMilkRgb = true;
            anyRecognized = true;
        } else if (key == "wave_g" && parseFloatSafe(val, fVal)) {
            m_milkWaveG = std::clamp(fVal, 0.0f, 1.0f);
            m_hasMilkRgb = true;
            anyRecognized = true;
        } else if (key == "wave_b" && parseFloatSafe(val, fVal)) {
            m_milkWaveB = std::clamp(fVal, 0.0f, 1.0f);
            m_hasMilkRgb = true;
            anyRecognized = true;
        } else if ((key == "wave_a" || key == "fwavealpha") && parseFloatSafe(val, fVal)) {
            m_milkWaveA = std::clamp(fVal, 0.0f, 1.5f);
            anyRecognized = true;
        } else if (key == "wave_x" && parseFloatSafe(val, fVal)) {
            m_milkWaveX = std::clamp(fVal, 0.0f, 1.0f);
            anyRecognized = true;
        } else if (key == "wave_y" && parseFloatSafe(val, fVal)) {
            m_milkWaveY = std::clamp(fVal, 0.0f, 1.0f);
            anyRecognized = true;
        } else if ((key == "wave_mystery" || key == "fwaveparam") && parseFloatSafe(val, fVal)) {
            m_milkWaveMystery = std::clamp(fVal, -2.0f, 2.0f);
            anyRecognized = true;
        } else if (key == "fvideoechoalpha" && parseFloatSafe(val, fVal)) {
            setClampedFloat("Echo Alpha", fVal);
            anyRecognized = true;
        } else if (key == "fvideoechozoom" && parseFloatSafe(val, fVal)) {
            setClampedFloat("Echo Zoom", fVal);
            anyRecognized = true;
        } else if (key == "nvideoechoorientation" && parseIntSafe(val, iVal)) {
            m_milkEchoOrient = ((iVal % 4) + 4) % 4;
            anyRecognized = true;
        } else if (key == "binvert" && parseIntSafe(val, iVal)) {
            m_milkInvert = (iVal != 0);
            anyRecognized = true;
        } else if (key == "bsolarize" && parseIntSafe(val, iVal)) {
            m_milkSolarize = (iVal != 0);
            anyRecognized = true;
        } else if (key == "bbrighten" && parseIntSafe(val, iVal)) {
            m_milkBrighten = (iVal != 0);
            anyRecognized = true;
        } else if (key == "bdarken" && parseIntSafe(val, iVal)) {
            m_milkDarken = (iVal != 0);
            anyRecognized = true;
        } else if (key == "ob_size" && parseFloatSafe(val, fVal)) {
            m_milkObSize = std::clamp(fVal, 0.0f, 0.2f);
            anyRecognized = true;
        } else if (key == "ob_r" && parseFloatSafe(val, fVal)) {
            m_milkObR = std::clamp(fVal, 0.0f, 1.0f);
        } else if (key == "ob_g" && parseFloatSafe(val, fVal)) {
            m_milkObG = std::clamp(fVal, 0.0f, 1.0f);
        } else if (key == "ob_b" && parseFloatSafe(val, fVal)) {
            m_milkObB = std::clamp(fVal, 0.0f, 1.0f);
        } else if (key == "ob_a" && parseFloatSafe(val, fVal)) {
            m_milkObA = std::clamp(fVal, 0.0f, 1.0f);
        } else if (key == "ib_size" && parseFloatSafe(val, fVal)) {
            m_milkIbSize = std::clamp(fVal, 0.0f, 0.2f);
            anyRecognized = true;
        } else if (key == "ib_r" && parseFloatSafe(val, fVal)) {
            m_milkIbR = std::clamp(fVal, 0.0f, 1.0f);
        } else if (key == "ib_g" && parseFloatSafe(val, fVal)) {
            m_milkIbG = std::clamp(fVal, 0.0f, 1.0f);
        } else if (key == "ib_b" && parseFloatSafe(val, fVal)) {
            m_milkIbB = std::clamp(fVal, 0.0f, 1.0f);
        } else if (key == "ib_a" && parseFloatSafe(val, fVal)) {
            m_milkIbA = std::clamp(fVal, 0.0f, 1.0f);
        }
    }

    uint32_t nameHash = 2166136261u;
    for (unsigned char ch : fs::u8path(resolved).filename().u8string()) {
        nameHash ^= ch;
        nameHash *= 16777619u;
    }

    if (getBool("Auto Balance")) {
        // Normalize HLSL-only / custom-wave presets whose scalar defaults make them invisible
        if (m_milkWaveA < 0.45f) {
            m_milkWaveA = 0.88f;
        }
        if (getFloat("Decay") < 0.88f) {
            setClampedFloat("Decay", 0.945f);
        }
        if (m_hasMilkRgb) {
            const float mx = std::max({m_milkWaveR, m_milkWaveG, m_milkWaveB});
            const float mn = std::min({m_milkWaveR, m_milkWaveG, m_milkWaveB});
            if (mx < 0.25f || (mx - mn) < 0.08f) {
                // Monochrome or near-black base wave RGB -> promote to vivid preset-hashed palette hue
                m_hasMilkRgb = false;
                setClampedFloat("Wave Hue", static_cast<float>(nameHash % 360u) / 360.0f);
            }
        }
        if (getFloat("Warp") < 0.08f && std::fabs(getFloat("Zoom") - 1.0f) < 0.008f && std::fabs(getFloat("Rotation")) < 0.003f) {
            setClampedFloat("Zoom", 1.028f + static_cast<float>((nameHash >> 3) % 25u) * 0.001f);
            setClampedFloat("Warp", 0.30f + static_cast<float>((nameHash >> 8) % 35u) * 0.01f);
            const float sign = (nameHash & 1u) ? 1.0f : -1.0f;
            setClampedFloat("Rotation", sign * (0.010f + static_cast<float>((nameHash >> 12) % 16u) * 0.001f));
        }
    }

    if (m_hasMilkRgb) {
        const float hue = rgbToHue(m_milkWaveR, m_milkWaveG, m_milkWaveB, getFloat("Wave Hue", 0.55f));
        setClampedFloat("Wave Hue", hue);
    }

    auto parseStatements = [](const std::map<int, std::string>& lines, std::vector<MilkScriptStmt>& out) {
        std::string combined;
        for (const auto& kv : lines) {
            combined += kv.second;
            combined.push_back(';');
        }
        size_t pos = 0;
        while (pos < combined.size()) {
            size_t semi = combined.find(';', pos);
            if (semi == std::string::npos) semi = combined.size();
            const std::string stmt = trimCopy(combined.substr(pos, semi - pos));
            pos = semi + 1;
            if (stmt.empty()) continue;

            // Find first assignment '=' (skip '==', '!=', '<=', '>=')
            size_t eq = std::string::npos;
            for (size_t i = 0; i < stmt.size(); ++i) {
                if (stmt[i] == '=') {
                    const char prev = (i > 0) ? stmt[i - 1] : '\0';
                    const char nxt = (i + 1 < stmt.size()) ? stmt[i + 1] : '\0';
                    if (prev != '!' && prev != '<' && prev != '>' && prev != '=' && nxt != '=') {
                        eq = i;
                        break;
                    }
                }
            }
            if (eq == std::string::npos) continue;
            const std::string lhs = toLowerCopy(trimCopy(stmt.substr(0, eq)));
            const std::string rhs = trimCopy(stmt.substr(eq + 1));
            if (!lhs.empty() && !rhs.empty()) {
                out.push_back(MilkScriptStmt{lhs, rhs});
            }
        }
    };

    parseStatements(initLines, m_initStmts);
    parseStatements(perFrameLines, m_perFrameStmts);

    // Seed script environment with base scalars and execute per_frame_init
    m_milkVars["zoom"] = getFloat("Zoom");
    m_milkVars["zoomexp"] = m_milkZoomExp;
    m_milkVars["rot"] = getFloat("Rotation");
    m_milkVars["warp"] = getFloat("Warp");
    m_milkVars["decay"] = getFloat("Decay");
    m_milkVars["cx"] = getFloat("Center X");
    m_milkVars["cy"] = getFloat("Center Y");
    m_milkVars["dx"] = getFloat("Shift X");
    m_milkVars["dy"] = getFloat("Shift Y");
    m_milkVars["sx"] = m_milkSx;
    m_milkVars["sy"] = m_milkSy;
    m_milkVars["wave_r"] = m_milkWaveR;
    m_milkVars["wave_g"] = m_milkWaveG;
    m_milkVars["wave_b"] = m_milkWaveB;
    m_milkVars["wave_a"] = m_milkWaveA;
    m_milkVars["wave_x"] = m_milkWaveX;
    m_milkVars["wave_y"] = m_milkWaveY;
    m_milkVars["wave_mystery"] = m_milkWaveMystery;
    m_milkVars["ob_size"] = m_milkObSize;
    m_milkVars["ob_r"] = m_milkObR; m_milkVars["ob_g"] = m_milkObG; m_milkVars["ob_b"] = m_milkObB; m_milkVars["ob_a"] = m_milkObA;
    m_milkVars["ib_size"] = m_milkIbSize;
    m_milkVars["ib_r"] = m_milkIbR; m_milkVars["ib_g"] = m_milkIbG; m_milkVars["ib_b"] = m_milkIbB; m_milkVars["ib_a"] = m_milkIbA;

    for (const auto& st : m_initStmts) {
        double v = 0.0;
        if (evalMilkExpr(st.rhs, m_milkVars, m_rngState, v) && std::isfinite(v)) {
            m_milkVars[st.lhs] = v;
        }
    }

    m_hasMilkPreset = anyRecognized;
    return anyRecognized;
}

void MilkWarpModule::render(Renderer* renderer, float time) {
    if (!renderer || !m_outputTarget || !m_shader || !m_compShader || !m_ping[0] || !m_ping[1]) return;

    const float dt = std::clamp(renderer->getDeltaTime(), 0.001f, 0.1f);
    const std::string folder = getString("Milk Folder");
    const std::string preset = getString("Milk Preset");
    const bool reloadTriggered = getBool("Reload");
    const bool prevTriggered = getBool("Prev Preset");
    const bool nextTriggered = getBool("Next Preset");
    const bool randTriggered = getBool("Random Preset");
    resetEvents();

    if (folder != m_loadedFolderPath) {
        m_loadedFolderPath = folder;
        scanMilkFolder(folder);
        if (preset.empty() && !m_playlist.empty()) {
            if (auto* p = getParameter("Milk Preset")) {
                p->stringValue = m_playlist[0];
            }
            m_playlistIndex = 0;
            m_loadedPresetPath = m_playlist[0];
            loadMilkPreset(m_playlist[0]);
        }
    }

    const std::string curPreset = getString("Milk Preset");
    if (reloadTriggered || curPreset != m_loadedPresetPath) {
        m_loadedPresetPath = curPreset;
        if (!curPreset.empty()) {
            loadMilkPreset(curPreset);
            if (m_playlist.empty()) {
                std::error_code ec;
                fs::path parent = fs::u8path(resolveRelativeMilkPath(curPreset)).parent_path();
                if (fs::is_directory(parent, ec)) {
                    scanMilkFolder(parent.u8string());
                }
            }
        }
    }

    if (prevTriggered) {
        m_cycleTimer = 0.0f;
        stepMilkPreset(-1, false);
    } else if (nextTriggered) {
        m_cycleTimer = 0.0f;
        stepMilkPreset(1, false);
    } else if (randTriggered) {
        m_cycleTimer = 0.0f;
        stepMilkPreset(0, true);
    }

    const float autoCycleSec = getFloat("Auto Cycle (s)");
    if (autoCycleSec >= 0.5f && m_playlist.size() > 1) {
        m_cycleTimer += dt;
        if (m_cycleTimer >= autoCycleSec) {
            m_cycleTimer = 0.0f;
            stepMilkPreset(1, false);
        }
    } else {
        m_cycleTimer = 0.0f;
    }

    // Update MilkDrop-style smoothed audio levels
    const float bNow = std::clamp(m_audio.bass * 2.2f, 0.0f, 3.0f);
    const float mNow = std::clamp(m_audio.mid * 2.2f, 0.0f, 3.0f);
    const float tNow = std::clamp(m_audio.high * 2.2f, 0.0f, 3.0f);
    m_bassAtt = m_bassAtt * 0.96f + bNow * 0.04f;
    m_midAtt = m_midAtt * 0.96f + mNow * 0.04f;
    m_trebAtt = m_trebAtt * 0.96f + tNow * 0.04f;

    // Effective per-frame values (base parameters optionally modulated by .milk EEL2 scripts)
    float effZoom = getFloat("Zoom");
    float effZoomExp = m_hasMilkPreset ? m_milkZoomExp : 1.0f;
    float effRot = getFloat("Rotation");
    float effWarp = getFloat("Warp");
    float effDecay = getFloat("Decay");
    float effCx = getFloat("Center X");
    float effCy = getFloat("Center Y");
    float effDx = getFloat("Shift X");
    float effDy = getFloat("Shift Y");
    float effSx = m_hasMilkPreset ? m_milkSx : 1.0f;
    float effSy = m_hasMilkPreset ? m_milkSy : 1.0f;
    float effWaveR = m_milkWaveR, effWaveG = m_milkWaveG, effWaveB = m_milkWaveB, effWaveA = m_milkWaveA;
    float effWaveX = m_milkWaveX, effWaveY = m_milkWaveY, effWaveMystery = m_milkWaveMystery;
    float effObSize = m_milkObSize, effObR = m_milkObR, effObG = m_milkObG, effObB = m_milkObB, effObA = m_milkObA;
    float effIbSize = m_milkIbSize, effIbR = m_milkIbR, effIbG = m_milkIbG, effIbB = m_milkIbB, effIbA = m_milkIbA;

    if (m_hasMilkPreset && getBool("Run Milk Scripts") && !m_perFrameStmts.empty()) {
        m_milkVars["time"] = static_cast<double>(time);
        m_milkVars["frame"] = static_cast<double>(m_frameCount);
        m_milkVars["fps"] = static_cast<double>(1.0f / dt);
        m_milkVars["bass"] = static_cast<double>(bNow);
        m_milkVars["mid"] = static_cast<double>(mNow);
        m_milkVars["treb"] = static_cast<double>(tNow);
        m_milkVars["bass_att"] = static_cast<double>(m_bassAtt);
        m_milkVars["mid_att"] = static_cast<double>(m_midAtt);
        m_milkVars["treb_att"] = static_cast<double>(m_trebAtt);

        m_milkVars["zoom"] = effZoom;
        m_milkVars["zoomexp"] = effZoomExp;
        m_milkVars["rot"] = effRot;
        m_milkVars["warp"] = effWarp;
        m_milkVars["decay"] = effDecay;
        m_milkVars["cx"] = effCx;
        m_milkVars["cy"] = effCy;
        m_milkVars["dx"] = effDx;
        m_milkVars["dy"] = effDy;
        m_milkVars["sx"] = effSx;
        m_milkVars["sy"] = effSy;
        m_milkVars["wave_r"] = effWaveR;
        m_milkVars["wave_g"] = effWaveG;
        m_milkVars["wave_b"] = effWaveB;
        m_milkVars["wave_a"] = effWaveA;
        m_milkVars["wave_x"] = effWaveX;
        m_milkVars["wave_y"] = effWaveY;
        m_milkVars["wave_mystery"] = effWaveMystery;
        m_milkVars["ob_size"] = effObSize;
        m_milkVars["ob_r"] = effObR; m_milkVars["ob_g"] = effObG; m_milkVars["ob_b"] = effObB; m_milkVars["ob_a"] = effObA;
        m_milkVars["ib_size"] = effIbSize;
        m_milkVars["ib_r"] = effIbR; m_milkVars["ib_g"] = effIbG; m_milkVars["ib_b"] = effIbB; m_milkVars["ib_a"] = effIbA;

        for (const auto& st : m_perFrameStmts) {
            double v = 0.0;
            if (evalMilkExpr(st.rhs, m_milkVars, m_rngState, v) && std::isfinite(v)) {
                m_milkVars[st.lhs] = v;
            }
        }

        auto rd = [&](const char* k, float def, float lo, float hi) {
            const auto it = m_milkVars.find(k);
            if (it == m_milkVars.end() || !std::isfinite(it->second)) return def;
            return std::clamp(static_cast<float>(it->second), lo, hi);
        };

        effZoom = rd("zoom", effZoom, 0.80f, 1.25f);
        effZoomExp = rd("zoomexp", effZoomExp, 0.2f, 4.0f);
        effRot = rd("rot", effRot, -0.5f, 0.5f);
        effWarp = rd("warp", effWarp, 0.0f, 3.0f);
        effDecay = rd("decay", effDecay, 0.70f, 0.998f);
        effCx = rd("cx", effCx, 0.05f, 0.95f);
        effCy = rd("cy", effCy, 0.05f, 0.95f);
        effDx = rd("dx", effDx, -0.12f, 0.12f);
        effDy = rd("dy", effDy, -0.12f, 0.12f);
        effSx = rd("sx", effSx, 0.85f, 1.18f);
        effSy = rd("sy", effSy, 0.85f, 1.18f);
        effWaveR = rd("wave_r", effWaveR, 0.0f, 1.0f);
        effWaveG = rd("wave_g", effWaveG, 0.0f, 1.0f);
        effWaveB = rd("wave_b", effWaveB, 0.0f, 1.0f);
        effWaveA = rd("wave_a", effWaveA, 0.05f, 1.5f);
        effWaveX = rd("wave_x", effWaveX, 0.05f, 0.95f);
        effWaveY = rd("wave_y", effWaveY, 0.05f, 0.95f);
        effWaveMystery = rd("wave_mystery", effWaveMystery, -2.0f, 2.0f);
        effObSize = rd("ob_size", effObSize, 0.0f, 0.2f);
        effObR = rd("ob_r", effObR, 0.0f, 1.0f);
        effObG = rd("ob_g", effObG, 0.0f, 1.0f);
        effObB = rd("ob_b", effObB, 0.0f, 1.0f);
        effObA = rd("ob_a", effObA, 0.0f, 1.0f);
        effIbSize = rd("ib_size", effIbSize, 0.0f, 0.2f);
        effIbR = rd("ib_r", effIbR, 0.0f, 1.0f);
        effIbG = rd("ib_g", effIbG, 0.0f, 1.0f);
        effIbB = rd("ib_b", effIbB, 0.0f, 1.0f);
        effIbA = rd("ib_a", effIbA, 0.0f, 1.0f);
    }

    if (getBool("Auto Balance")) {
        effDecay = std::clamp(effDecay, 0.88f, 0.978f);
        effWaveA = std::clamp(effWaveA, 0.55f, 1.10f);
        const float rgbSum = effWaveR + effWaveG + effWaveB;
        if (rgbSum < 0.35f) {
            const float boost = (rgbSum > 0.01f) ? (0.85f / rgbSum) : 1.0f;
            effWaveR = (rgbSum > 0.01f) ? std::clamp(effWaveR * boost, 0.0f, 1.0f) : 0.45f;
            effWaveG = (rgbSum > 0.01f) ? std::clamp(effWaveG * boost, 0.0f, 1.0f) : 0.82f;
            effWaveB = (rgbSum > 0.01f) ? std::clamp(effWaveB * boost, 0.0f, 1.0f) : 1.00f;
        }
    }

    ++m_frameCount;

    const int w = m_outputTarget->getWidth();
    const int h = m_outputTarget->getHeight();
    RenderTarget* dst = m_ping[m_writeIdx].get();
    RenderTarget* prev = m_ping[1 - m_writeIdx].get();

    const uint32_t inputTex = getInputTexture(0);
    const uint32_t waveTex = m_audio.waveTexture;
    const uint32_t fftTex = m_audio.fftTexture;

    glDisable(GL_BLEND);

    // Pass 1: warped feedback + wave synthesis into m_ping[m_writeIdx]
    dst->bind();
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    m_shader->bind();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, prev->getTextureID());
    m_shader->setInt("uPrev", 0);

    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, inputTex ? inputTex : renderer->getBlackTexture());
    m_shader->setInt("uInput", 1);

    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, waveTex ? waveTex : renderer->getBlackTexture());
    m_shader->setInt("uWaveTex", 2);

    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, fftTex ? fftTex : renderer->getBlackTexture());
    m_shader->setInt("uFftTex", 3);

    m_shader->setInt("uHasInput", inputTex ? 1 : 0);
    m_shader->setInt("uHasWaveTex", waveTex ? 1 : 0);
    m_shader->setInt("uHasFftTex", fftTex ? 1 : 0);
    m_shader->setFloat("uTime", time);
    m_shader->setVec2("uResolution", static_cast<float>(w), static_cast<float>(h));
    m_shader->setFloat("uZoom", effZoom);
    m_shader->setFloat("uZoomExp", effZoomExp);
    m_shader->setFloat("uRotation", effRot);
    m_shader->setFloat("uWarp", effWarp);
    m_shader->setFloat("uWarpScale", getFloat("Warp Scale"));
    m_shader->setFloat("uDecay", effDecay);
    m_shader->setVec2("uCenter", effCx, effCy);
    m_shader->setVec2("uShift", effDx, effDy);
    m_shader->setVec2("uStretch", effSx, effSy);
    m_shader->setFloat("uSwirl", getFloat("Swirl"));
    m_shader->setInt("uWaveMode", getInt("Wave Mode"));
    m_shader->setFloat("uWaveGain", getFloat("Wave Gain"));
    m_shader->setFloat("uHueShift", getFloat("Hue Shift"));
    m_shader->setFloat("uWaveHue", getFloat("Wave Hue"));
    m_shader->setInt("uUseMilkRgb", (m_hasMilkPreset && m_hasMilkRgb) ? 1 : 0);
    m_shader->setVec3("uWaveRGB", effWaveR, effWaveG, effWaveB);
    m_shader->setFloat("uWaveAlpha", effWaveA);
    m_shader->setVec2("uWavePos", effWaveX, effWaveY);
    m_shader->setFloat("uWaveMystery", effWaveMystery);
    m_shader->setInt("uColorStyle", getInt("Color Style"));
    m_shader->setInt("uSymmetry", std::clamp(getInt("Symmetry"), 1, 12));
    m_shader->setFloat("uChromatic", getFloat("Chromatic Split"));
    m_shader->setVec4("uObColor", effObR, effObG, effObB, effObA);
    m_shader->setFloat("uObSize", effObSize);
    m_shader->setVec4("uIbColor", effIbR, effIbG, effIbB, effIbA);
    m_shader->setFloat("uIbSize", effIbSize);
    m_shader->setFloat("uAudioDrive", getFloat("Audio Drive"));
    m_shader->setFloat("uBass", m_audio.bass);
    m_shader->setFloat("uMid", m_audio.mid);
    m_shader->setFloat("uHigh", m_audio.high);
    m_shader->setFloat("uVolume", m_audio.volume);
    m_shader->setFloat("uOnset", m_audio.onset);
    m_shader->setFloat("uBeat", m_audio.beat ? 1.0f : 0.0f);

    renderer->drawFullscreenQuad();
    m_shader->unbind();

    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);

    // Pass 2: display-only composite (video echo + global post flags) into m_outputTarget
    m_outputTarget->bind();
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    m_compShader->bind();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, dst->getTextureID());
    m_compShader->setInt("uTex", 0);
    m_compShader->setFloat("uEchoAlpha", getFloat("Echo Alpha"));
    m_compShader->setFloat("uEchoZoom", getFloat("Echo Zoom"));
    m_compShader->setInt("uEchoOrient", m_milkEchoOrient);
    m_compShader->setVec4("uPostFlags",
                          m_milkInvert ? 1.0f : 0.0f,
                          m_milkSolarize ? 1.0f : 0.0f,
                          m_milkBrighten ? 1.0f : 0.0f,
                          m_milkDarken ? 1.0f : 0.0f);
    m_compShader->setFloat("uOnset", m_audio.onset);
    m_compShader->setFloat("uExposure", getFloat("Exposure"));
    m_compShader->setInt("uAutoBalance", getBool("Auto Balance") ? 1 : 0);
    renderer->drawFullscreenQuad();
    m_compShader->unbind();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
    RenderTarget::unbind();
    glBindVertexArray(0);

    m_writeIdx = 1 - m_writeIdx;
}

} // namespace Fractal
