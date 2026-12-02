/*{
    "DESCRIPTION": "Classic unsharp mask",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Sharpen"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Intensity",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 10.0
        }
    ]
}*/
void main() {
    vec2 uv = isf_FragNormCoord;
    vec2 px = 2.0 / RENDERSIZE;
    vec4 blur = vec4(0.0);
    for (int y = -2; y <= 2; y++)
        for (int x = -2; x <= 2; x++) blur += IMG_NORM_PIXEL(inputImage, uv + vec2(x, y) * px);
    blur /= 25.0;
    vec4 c = IMG_THIS_PIXEL(inputImage);
    gl_FragColor = vec4(clamp(c.rgb + (c.rgb - blur.rgb) * Intensity, 0.0, 1.0), c.a);
}
