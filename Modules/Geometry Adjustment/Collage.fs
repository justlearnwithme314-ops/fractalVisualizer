/*{
    "DESCRIPTION": "Random tiles from the image",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Geometry Adjustment"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Seed",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Cell_size",
            "TYPE": "float",
            "DEFAULT": 0.125,
            "MIN": 0.01,
            "MAX": 1.0
        },
        {
            "NAME": "Allow_flips_h",
            "TYPE": "bool",
            "DEFAULT": true
        },
        {
            "NAME": "Allow_flips_v",
            "TYPE": "bool",
            "DEFAULT": false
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
    vec2 grid = vec2(RENDERSIZE.x / RENDERSIZE.y, 1.0) / Cell_size;
    vec2 cell = floor(isf_FragNormCoord * grid);
    vec2 f = fract(isf_FragNormCoord * grid);
    vec2 r = hash22(cell + Seed * 97.0);
    if (Allow_flips_h && hash12(cell + 3.1) > 0.5) f.x = 1.0 - f.x;
    if (Allow_flips_v && hash12(cell + 7.7) > 0.5) f.y = 1.0 - f.y;
    vec2 src = (floor(r * grid) + f) / grid;
    gl_FragColor = IMG_NORM_PIXEL(inputImage, src);
}
