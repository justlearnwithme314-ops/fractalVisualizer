/*{
    "DESCRIPTION": "Green night-vision goggles",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Stylize"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "LuminanceThreshold",
            "TYPE": "float",
            "DEFAULT": 0.2,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "ColorAmplification",
            "TYPE": "float",
            "DEFAULT": 4.0,
            "MIN": 0.0,
            "MAX": 10.0
        },
        {
            "NAME": "NoiseLevel",
            "TYPE": "float",
            "DEFAULT": 0.1,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "VisionColor",
            "TYPE": "color",
            "DEFAULT": [
                0.1,
                0.95,
                0.2,
                1.0
            ]
        },
        {
            "NAME": "Speed",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 10.0
        }
    ]
}*/
float hash12(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.x + p3.y) * p3.z); }
vec2 hash22(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * vec3(0.1031, 0.1030, 0.0973)); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.xx + p3.yz) * p3.zy); }
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash12(i), hash12(i + vec2(1, 0)), u.x), mix(hash12(i + vec2(0, 1)), hash12(i + vec2(1, 1)), u.x), u.y);
}

float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

void main() {
    vec2 uv = isf_FragNormCoord;
    vec4 c = IMG_THIS_PIXEL(inputImage);
    float n = hash12(gl_FragCoord.xy + floor(TIME * Speed * 30.0) * 13.0);
    float l = luma(c.rgb);
    if (l < LuminanceThreshold) l *= ColorAmplification;
    vec3 col = (vec3(l) + (n - 0.5) * NoiseLevel) * VisionColor.rgb;
    float v = 1.0 - smoothstep(0.35, 0.5, length(uv - 0.5));
    gl_FragColor = vec4(clamp(col * v * 1.2, 0.0, 1.0), c.a);
}
