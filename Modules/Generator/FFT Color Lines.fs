/*{
    "DESCRIPTION": "Audio spectrum as colored lines, with the waveform on top",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Generator"
    ],
    "INPUTS": [
        {
            "NAME": "fftImage",
            "TYPE": "audioFFT",
            "LABEL": "FFT"
        },
        {
            "NAME": "waveImage",
            "TYPE": "audio",
            "LABEL": "Wave"
        },
        {
            "NAME": "GainFFT",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 8.0
        },
        {
            "NAME": "RangeFFT",
            "TYPE": "float",
            "DEFAULT": 0.9,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "WaveSize",
            "TYPE": "float",
            "DEFAULT": 0.05,
            "MIN": 0.0,
            "MAX": 0.5
        },
        {
            "NAME": "Vertical",
            "TYPE": "bool",
            "DEFAULT": true
        },
        {
            "NAME": "Stereo",
            "TYPE": "bool",
            "DEFAULT": true
        },
        {
            "NAME": "Color1",
            "TYPE": "color",
            "DEFAULT": [
                0.2087,
                0.9861,
                0.1871,
                1.0
            ]
        },
        {
            "NAME": "Color2",
            "TYPE": "color",
            "DEFAULT": [
                0.0,
                0.5,
                1.0,
                1.0
            ]
        },
        {
            "NAME": "Color3",
            "TYPE": "color",
            "DEFAULT": [
                0.0,
                1.0,
                0.0,
                1.0
            ]
        },
        {
            "NAME": "Wavecolor",
            "TYPE": "color",
            "DEFAULT": [
                1.0,
                1.0,
                1.0,
                1.0
            ]
        },
        {
            "NAME": "Overwrite",
            "TYPE": "bool",
            "DEFAULT": true
        }
    ]
}*/
void main() {
    vec2 uv = isf_FragNormCoord;
    vec2 q = Vertical ? uv : uv.yx;
    float x = q.x;
    if (Stereo) x = abs(x - 0.5) * 2.0;
    float f = clamp(IMG_NORM_PIXEL(fftImage, vec2(x * RangeFFT, 0.5)).r * GainFFT, 0.0, 1.0);
    vec4 col = f < 0.5 ? mix(Color1, Color2, f * 2.0) : mix(Color2, Color3, f * 2.0 - 1.0);
    col *= step(1.0 - f, q.y) + 0.15;
    float w = IMG_NORM_PIXEL(waveImage, vec2(q.x, 0.5)).r - 0.5;
    float line = 1.0 - smoothstep(0.0, 0.004 + WaveSize * 0.02, abs(q.y - 0.5 - w * WaveSize * 8.0));
    gl_FragColor = Overwrite ? mix(col, Wavecolor, line * Wavecolor.a) : col + Wavecolor * line;
}
