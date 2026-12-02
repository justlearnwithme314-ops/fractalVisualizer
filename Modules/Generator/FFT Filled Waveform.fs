/*{
    "DESCRIPTION": "Audio spectrum drawn as a filled shape with a stroke",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Generator"
    ],
    "INPUTS": [
        {
            "NAME": "fftImage",
            "TYPE": "audioFFT",
            "LABEL": "Source"
        },
        {
            "NAME": "StrokeSize",
            "TYPE": "float",
            "DEFAULT": 0.1,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Gain",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 8.0
        },
        {
            "NAME": "MinRange",
            "TYPE": "float",
            "DEFAULT": 0.1,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "MaxRange",
            "TYPE": "float",
            "DEFAULT": 0.9,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "TopColor",
            "TYPE": "color",
            "DEFAULT": [
                0.0,
                0.0,
                0.0,
                0.0
            ]
        },
        {
            "NAME": "BottomColor",
            "TYPE": "color",
            "DEFAULT": [
                0.0,
                0.5,
                0.9,
                1.0
            ]
        },
        {
            "NAME": "StrokeColor",
            "TYPE": "color",
            "DEFAULT": [
                0.25,
                0.25,
                0.25,
                1.0
            ]
        }
    ]
}*/
void main() {
    vec2 uv = isf_FragNormCoord;
    float x = mix(MinRange, MaxRange, uv.x);
    float f = clamp(IMG_NORM_PIXEL(fftImage, vec2(x, 0.5)).r * Gain, 0.0, 1.0);
    float stroke = StrokeSize * 0.05;
    if (abs(uv.y - f) < stroke) gl_FragColor = StrokeColor;
    else gl_FragColor = uv.y < f ? BottomColor : TopColor;
}
