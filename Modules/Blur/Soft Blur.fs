/*{
    "DESCRIPTION": "Soft focus: blurred copy mixed over the original",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Blur"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Softness",
            "TYPE": "float",
            "DEFAULT": 0.9,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Depth",
            "TYPE": "float",
            "DEFAULT": 10.0,
            "MIN": 0.0,
            "MAX": 50.0
        }
    ]
}*/
void main() {
    vec2 uv = isf_FragNormCoord;
    vec2 px = Depth / RENDERSIZE;
    vec4 acc = vec4(0.0);
    float w = 0.0;
    for (int y = -3; y <= 3; y++)
        for (int x = -3; x <= 3; x++) {
            float k = exp(-float(x * x + y * y) / 8.0);
            acc += IMG_NORM_PIXEL(inputImage, uv + vec2(x, y) * px / 3.0) * k;
            w += k;
        }
    vec4 c = IMG_THIS_PIXEL(inputImage);
    gl_FragColor = mix(c, max(c, acc / w), Softness);
}
