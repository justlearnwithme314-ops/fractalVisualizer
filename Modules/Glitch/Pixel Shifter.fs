/*{
    "DESCRIPTION": "Shifts rows/columns by sine or random amounts",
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
            "NAME": "Horizontal Phase",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Horizontal Frequency",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 50.0
        },
        {
            "NAME": "Horizontal Random",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Vertical Phase",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Vertical Frequency",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 50.0
        },
        {
            "NAME": "Vertical Random",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Sinusoidal",
            "TYPE": "bool",
            "DEFAULT": true
        },
        {
            "NAME": "Mirror",
            "TYPE": "bool",
            "DEFAULT": true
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
    float hx = Sinusoidal ? sin((uv.y * Horizontal_Frequency + Horizontal_Phase + t * 0.1) * 6.2831853) * 0.05 * min(Horizontal_Frequency, 1.0) : 0.0;
    float vy = Sinusoidal ? sin((uv.x * Vertical_Frequency + Vertical_Phase + t * 0.1) * 6.2831853) * 0.05 * min(Vertical_Frequency, 1.0) : 0.0;
    hx += (hash12(vec2(floor(uv.y * RENDERSIZE.y / 4.0), floor(t * 10.0))) - 0.5) * Horizontal_Random * 0.2;
    vy += (hash12(vec2(floor(uv.x * RENDERSIZE.x / 4.0), floor(t * 10.0) + 7.0)) - 0.5) * Vertical_Random * 0.2;
    vec2 q = uv + vec2(hx, vy);
    q = Mirror ? abs(mod(q + 1.0, 2.0) - 1.0) : fract(q);
    gl_FragColor = IMG_NORM_PIXEL(inputImage, q);
}
