/*{
    "DESCRIPTION": "RGB misconvergence (shaky color fringes)",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Glitch"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Horizontal_magnitude",
            "TYPE": "float",
            "DEFAULT": 0.125,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Vertical_magnitude",
            "TYPE": "float",
            "DEFAULT": 0.125,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Color_magnitude",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 2.0
        },
        {
            "NAME": "Mode",
            "TYPE": "long",
            "DEFAULT": 0,
            "VALUES": [
                0,
                1,
                2
            ],
            "LABELS": [
                "Add",
                "Subtract",
                "Blend"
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

void main() {
    vec2 uv = isf_FragNormCoord;
    float t = TIME * Speed;
    vec2 o = vec2((vnoise(vec2(t * 3.0, 1.0)) - 0.5) * Horizontal_magnitude, (vnoise(vec2(2.0, t * 3.0)) - 0.5) * Vertical_magnitude) * 0.1;
    vec4 c = IMG_NORM_PIXEL(inputImage, uv);
    float r = IMG_NORM_PIXEL(inputImage, uv + o).r;
    float b = IMG_NORM_PIXEL(inputImage, uv - o).b;
    vec3 shifted = vec3(r, c.g, b);
    vec3 res = Mode == 0 ? max(c.rgb, shifted) : (Mode == 1 ? min(c.rgb, shifted) : mix(c.rgb, shifted, 0.5));
    gl_FragColor = vec4(mix(c.rgb, res, clamp(Color_magnitude, 0.0, 2.0)), c.a);
}
