/*{
    "DESCRIPTION": "Engraving-style line screen",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Halftone Effect"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Sharpness",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Offset",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Angle",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Scale",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.1,
            "MAX": 10.0
        },
        {
            "NAME": "Colorize",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Fill",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        }
    ]
}*/
mat2 rot(float a) { float c = cos(a), s = sin(a); return mat2(c, -s, s, c); }

float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    vec2 p = rot(Angle * 3.14159265) * gl_FragCoord.xy / (6.0 * Scale);
    float wave = 0.5 + 0.5 * cos((p.y + Offset) * 6.2831853);
    float l = clamp(luma(c.rgb) + Fill, 0.0, 1.0);
    float w = mix(0.5, 0.01, Sharpness);
    float v = smoothstep(wave - w, wave + w, l);
    gl_FragColor = vec4(mix(vec3(v), c.rgb * v, Colorize), c.a);
}
