/*{
    "DESCRIPTION": "Slides each channel sideways (Reflection mirrors instead of wrapping)",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Color Effect"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Slide amount",
            "TYPE": "color",
            "DEFAULT": [
                0.0,
                0.0,
                0.0,
                0.0
            ]
        },
        {
            "NAME": "Reflection",
            "TYPE": "bool",
            "DEFAULT": false
        }
    ]
}*/
vec2 edge(vec2 uv) { return Reflection ? abs(mod(uv + 1.0, 2.0) - 1.0) : fract(uv); }
void main() {
    vec2 uv = isf_FragNormCoord;
    float r = IMG_NORM_PIXEL(inputImage, edge(uv + vec2(Slide_amount.r, 0.0))).r;
    float gch = IMG_NORM_PIXEL(inputImage, edge(uv + vec2(Slide_amount.g, 0.0))).g;
    float b = IMG_NORM_PIXEL(inputImage, edge(uv + vec2(Slide_amount.b, 0.0))).b;
    float a = IMG_NORM_PIXEL(inputImage, edge(uv + vec2(Slide_amount.a, 0.0))).a;
    gl_FragColor = vec4(r, gch, b, a);
}
