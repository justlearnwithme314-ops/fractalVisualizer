/*{
    "DESCRIPTION": "Delays each channel by its own amount (Buffer R/G/B/A = 0..1 of the history)",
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
            "TYPE": "color",
            "DEFAULT": [
                0.0,
                0.0,
                0.0,
                0.0
            ]
        },
        {
            "NAME": "Buffer Lag",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 1.0,
            "MAX": 30.0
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

    gl_FragColor = vec4(histAt(Buffer.r, uv).r, histAt(Buffer.g, uv).g, histAt(Buffer.b, uv).b, histAt(Buffer.a, uv).a);
}
