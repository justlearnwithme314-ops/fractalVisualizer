/*{
    "DESCRIPTION": "Image as text characters",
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
            "NAME": "Size",
            "TYPE": "float",
            "DEFAULT": 0.1,
            "MIN": 0.01,
            "MAX": 1.0
        },
        {
            "NAME": "Gamma",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.1,
            "MAX": 4.0
        },
        {
            "NAME": "Tint",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "TintColor",
            "TYPE": "color",
            "DEFAULT": [
                0.0,
                1.0,
                0.0,
                1.0
            ]
        },
        {
            "NAME": "AlphaMode",
            "TYPE": "bool",
            "DEFAULT": false
        }
    ]
}*/
float glyph(int idx, vec2 p) {
    int g[10] = int[10](0, 4096, 4198400, 4329604, 11512810, 15255086, 15252014, 32641183, 32635823, 33554431);
    ivec2 q = ivec2(floor(p * vec2(5.0, 5.0)));
    if (q.x < 0 || q.y < 0 || q.x > 4 || q.y > 4) return 0.0;
    int bit = q.x + q.y * 5;
    return float((g[idx] >> bit) & 1);
}

float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

void main() {
    float cell = max(4.0, Size * 80.0);
    vec2 c0 = floor(gl_FragCoord.xy / cell);
    vec2 f = fract(gl_FragCoord.xy / cell);
    vec4 src = IMG_NORM_PIXEL(inputImage, (c0 + 0.5) * cell / RENDERSIZE);
    float l = pow(luma(src.rgb), Gamma);
    int idx = int(clamp(l, 0.0, 0.999) * 10.0);
    float on = glyph(idx, f);
    vec3 col = mix(src.rgb, TintColor.rgb, Tint) * on;
    gl_FragColor = AlphaMode ? vec4(col, on * src.a) : vec4(col, 1.0);
}
