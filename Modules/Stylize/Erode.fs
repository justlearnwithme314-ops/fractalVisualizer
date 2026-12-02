/*{
    "DESCRIPTION": "Spreads dark areas (smooth)",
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
            "NAME": "Intensity",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "BleedRadius",
            "TYPE": "float",
            "DEFAULT": 2.0,
            "MIN": 0.0,
            "MAX": 30.0
        }
    ]
}*/
vec4 morph(vec2 uv, float radius, bool dilate, int taps) {
    vec4 m = IMG_NORM_PIXEL(inputImage, uv);
    vec2 px = radius / RENDERSIZE;
    for (int i = 0; i < 16; i++) {
        if (i >= taps) break;
        float a = float(i) * 6.2831853 / float(taps);
        vec4 s = IMG_NORM_PIXEL(inputImage, uv + vec2(cos(a), sin(a)) * px);
        m = dilate ? max(m, s) : min(m, s);
    }
    return m;
}

void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    vec4 m = min(morph(isf_FragNormCoord, BleedRadius, false, 16), morph(isf_FragNormCoord, BleedRadius * 0.5, false, 8));
    gl_FragColor = mix(c, m, Intensity);
}
