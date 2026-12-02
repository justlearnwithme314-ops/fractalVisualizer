/*{
    "DESCRIPTION": "Scrolling spectrogram (time left to right)",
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
            "NAME": "Clear",
            "TYPE": "event"
        },
        {
            "NAME": "Gain",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 8.0
        },
        {
            "NAME": "Range",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.05,
            "MAX": 1.0
        },
        {
            "NAME": "Axis_scale",
            "TYPE": "float",
            "DEFAULT": 1.25,
            "MIN": 0.5,
            "MAX": 4.0
        },
        {
            "NAME": "LumaMode",
            "TYPE": "bool",
            "DEFAULT": false
        },
        {
            "NAME": "Color1",
            "TYPE": "color",
            "DEFAULT": [
                0.0,
                0.5,
                1.0,
                1.0
            ]
        },
        {
            "NAME": "Color2",
            "TYPE": "color",
            "DEFAULT": [
                1.0,
                0.0,
                0.0,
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
        }
    ],
    "PASSES": [
        {
            "TARGET": "history",
            "PERSISTENT": true,
            "FLOAT": true
        },
        {}
    ]
}*/
void main() {
    vec2 uv = isf_FragNormCoord;
    if (PASSINDEX == 0) {
        if (Clear) { gl_FragColor = vec4(0.0); return; }
        vec2 px = 1.0 / RENDERSIZE;
        if (uv.x > 1.0 - px.x) {
            float y = pow(uv.y, Axis_scale) * Range;
            float f = clamp(IMG_NORM_PIXEL(fftImage, vec2(y, 0.5)).r * Gain, 0.0, 1.0);
            gl_FragColor = vec4(f, 0.0, 0.0, 1.0);
        } else {
            gl_FragColor = IMG_NORM_PIXEL(history, uv + vec2(px.x, 0.0));
        }
    } else {
        float f = IMG_THIS_PIXEL(history).r;
        vec4 col = LumaMode ? vec4(vec3(f), 1.0) : (f < 0.5 ? mix(Color1 * f * 2.0, Color2, f * 2.0) : mix(Color2, Color3, f * 2.0 - 1.0));
        gl_FragColor = col;
    }
}
