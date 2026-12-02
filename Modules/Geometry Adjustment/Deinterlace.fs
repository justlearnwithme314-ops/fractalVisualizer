/*{
    "DESCRIPTION": "Blends line pairs to remove interlacing combs",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Geometry Adjustment"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        }
    ]
}*/
void main() {
    vec2 uv = isf_FragNormCoord;
    float dy = 1.0 / RENDERSIZE.y;
    gl_FragColor = 0.5 * IMG_NORM_PIXEL(inputImage, uv) + 0.25 * (IMG_NORM_PIXEL(inputImage, uv + vec2(0.0, dy)) + IMG_NORM_PIXEL(inputImage, uv - vec2(0.0, dy)));
}
