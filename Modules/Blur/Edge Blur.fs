/*{
    "DESCRIPTION": "Blurs along edges (Invert_map: blurs flat areas instead)",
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
            "NAME": "Intensity",
            "TYPE": "float",
            "DEFAULT": 5.0,
            "MIN": 0.0,
            "MAX": 20.0
        },
        {
            "NAME": "BlurAmount",
            "TYPE": "float",
            "DEFAULT": 10.0,
            "MIN": 0.0,
            "MAX": 50.0
        },
        {
            "NAME": "Invert_map",
            "TYPE": "bool",
            "DEFAULT": false
        }
    ]
}*/
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

void main() {
    vec2 uv = isf_FragNormCoord;
    vec2 px = 1.0 / RENDERSIZE;
    float gx = luma(IMG_NORM_PIXEL(inputImage, uv + vec2(px.x, 0.0)).rgb) - luma(IMG_NORM_PIXEL(inputImage, uv - vec2(px.x, 0.0)).rgb);
    float gy = luma(IMG_NORM_PIXEL(inputImage, uv + vec2(0.0, px.y)).rgb) - luma(IMG_NORM_PIXEL(inputImage, uv - vec2(0.0, px.y)).rgb);
    float edge = clamp(length(vec2(gx, gy)) * Intensity, 0.0, 1.0);
    if (Invert_map) edge = 1.0 - edge;
    vec4 acc = vec4(0.0);
    float r = BlurAmount * edge;
    for (int i = 0; i < 12; i++) {
        float a = float(i) * 0.5235988;
        acc += IMG_NORM_PIXEL(inputImage, uv + vec2(cos(a), sin(a)) * r * px);
    }
    gl_FragColor = mix(IMG_THIS_PIXEL(inputImage), acc / 12.0, edge);
}
