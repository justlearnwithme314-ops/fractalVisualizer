/*{
    "DESCRIPTION": "Mixes delayed copies of the image",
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
            "NAME": "Buffer",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Buffer 2",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Buffer 3",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Buffer Lag",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 1.0,
            "MAX": 30.0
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
                "Single",
                "Mix",
                "Difference"
            ]
        }
    ],
    "PASSES": [
        {
            "TARGET": "h3",
            "PERSISTENT": true,
            "FLOAT": false
        },
        {
            "TARGET": "h2",
            "PERSISTENT": true,
            "FLOAT": false
        },
        {
            "TARGET": "h1",
            "PERSISTENT": true,
            "FLOAT": false
        },
        {
            "TARGET": "h0",
            "PERSISTENT": true,
            "FLOAT": false
        },
        {}
    ]
}*/
vec4 histAt(float k, vec2 uv) {
    float i = clamp(k * 4.0, 0.0, 4.0);
    if (i < 1.0) return mix(IMG_NORM_PIXEL(inputImage, uv), IMG_NORM_PIXEL(h0, uv), i);
    if (i < 2.0) return mix(IMG_NORM_PIXEL(h0, uv), IMG_NORM_PIXEL(h1, uv), i - 1.0);
    if (i < 3.0) return mix(IMG_NORM_PIXEL(h1, uv), IMG_NORM_PIXEL(h2, uv), i - 2.0);
    return mix(IMG_NORM_PIXEL(h2, uv), IMG_NORM_PIXEL(h3, uv), min(i - 3.0, 1.0));
}

void main() {
    vec2 uv = isf_FragNormCoord;
    bool step_ = mod(float(FRAMEINDEX), max(1.0, floor(Buffer_Lag))) < 0.5;
    if (PASSINDEX == 0) { gl_FragColor = step_ ? IMG_THIS_PIXEL(h2) : IMG_THIS_PIXEL(h3); return; }
    if (PASSINDEX == 1) { gl_FragColor = step_ ? IMG_THIS_PIXEL(h1) : IMG_THIS_PIXEL(h2); return; }
    if (PASSINDEX == 2) { gl_FragColor = step_ ? IMG_THIS_PIXEL(h0) : IMG_THIS_PIXEL(h1); return; }
    if (PASSINDEX == 3) { gl_FragColor = step_ ? IMG_THIS_PIXEL(inputImage) : IMG_THIS_PIXEL(h0); return; }

    vec4 a = histAt(Buffer, uv), b = histAt(Buffer_2, uv), c = histAt(Buffer_3, uv);
    if (Mode == 0) gl_FragColor = a;
    else if (Mode == 1) gl_FragColor = (a + b + c) / 3.0;
    else gl_FragColor = vec4(abs(a.rgb - b.rgb) + abs(b.rgb - c.rgb), a.a);
}
