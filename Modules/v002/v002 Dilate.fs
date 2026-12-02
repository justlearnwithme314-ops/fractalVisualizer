/*{
    "DESCRIPTION": "Grows bright areas",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "v002"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Amount",
            "TYPE": "float",
            "DEFAULT": 0.01,
            "MIN": 0.0,
            "MAX": 0.1
        }
    ]
}*/
void main() {
    vec2 uv = isf_FragNormCoord;
    vec4 m = IMG_NORM_PIXEL(inputImage, uv);
    for (int i = 0; i < 12; i++) {
        float a = float(i) * 0.5235988;
        m = max(m, IMG_NORM_PIXEL(inputImage, uv + vec2(cos(a), sin(a)) * Amount * vec2(RENDERSIZE.y / RENDERSIZE.x, 1.0)));
    }
    gl_FragColor = m;
}
