/*{
    "DESCRIPTION": "Pushes pixels along the image's edges",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Distortion Effect"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Intensity",
            "TYPE": "float",
            "DEFAULT": 0.2,
            "MIN": 0.0,
            "MAX": 2.0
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
    vec2 px = 2.0 / RENDERSIZE;
    float gx = luma(IMG_NORM_PIXEL(inputImage, uv + vec2(px.x, 0.0)).rgb) - luma(IMG_NORM_PIXEL(inputImage, uv - vec2(px.x, 0.0)).rgb);
    float gy = luma(IMG_NORM_PIXEL(inputImage, uv + vec2(0.0, px.y)).rgb) - luma(IMG_NORM_PIXEL(inputImage, uv - vec2(0.0, px.y)).rgb);
    vec2 d = vec2(gx, gy) * (Invert_map ? -1.0 : 1.0);
    gl_FragColor = IMG_NORM_PIXEL(inputImage, uv + d * Intensity * 0.1);
}
