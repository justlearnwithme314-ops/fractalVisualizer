/*{
    "DESCRIPTION": "Shows only what moves against a learned background",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Masking"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Threshold",
            "TYPE": "float",
            "DEFAULT": 0.25,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Persistence",
            "TYPE": "float",
            "DEFAULT": 0.95,
            "MIN": 0.0,
            "MAX": 0.999
        },
        {
            "NAME": "Reset BG",
            "TYPE": "event"
        },
        {
            "NAME": "Dilate",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 10.0
        },
        {
            "NAME": "Blur",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 10.0
        },
        {
            "NAME": "Output Mask",
            "TYPE": "bool",
            "DEFAULT": false
        },
        {
            "NAME": "Hard Cutoff",
            "TYPE": "bool",
            "DEFAULT": true
        }
    ],
    "PASSES": [
        {
            "TARGET": "background",
            "PERSISTENT": true,
            "FLOAT": true
        },
        {}
    ]
}*/
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

float diffAt(vec2 uv) { return abs(luma(IMG_NORM_PIXEL(inputImage, uv).rgb) - luma(IMG_NORM_PIXEL(background, uv).rgb)); }
void main() {
    vec2 uv = isf_FragNormCoord;
    vec4 c = IMG_THIS_PIXEL(inputImage);
    if (PASSINDEX == 0) {
        vec4 bg = IMG_THIS_PIXEL(background);
        gl_FragColor = (Reset_BG || FRAMEINDEX < 2) ? c : mix(c, bg, Persistence);
    } else {
        float d = diffAt(uv);
        vec2 px = 1.0 / RENDERSIZE;
        for (int i = 0; i < 8; i++) {
            float a = float(i) * 0.785398;
            d = max(d, diffAt(uv + vec2(cos(a), sin(a)) * px * Dilate));
            d = mix(d, diffAt(uv + vec2(cos(a), sin(a)) * px * Blur), Blur > 0.0 ? 0.1 : 0.0);
        }
        float m = Hard_Cutoff ? step(Threshold * 0.5, d) : smoothstep(0.0, Threshold * 0.5 + 0.001, d);
        gl_FragColor = Output_Mask ? vec4(vec3(m), 1.0) : vec4(c.rgb, c.a * m);
    }
}
