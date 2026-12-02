/*{
    "DESCRIPTION": "Edge detection",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Stylize"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Intensity",
            "TYPE": "float",
            "DEFAULT": 50.0,
            "MIN": 0.0,
            "MAX": 100.0
        },
        {
            "NAME": "Threshold",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Sobel",
            "TYPE": "bool",
            "DEFAULT": true
        },
        {
            "NAME": "Opaque",
            "TYPE": "bool",
            "DEFAULT": true
        }
    ]
}*/
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

float sobel(vec2 uv, vec2 px) {
    float tl = luma(IMG_NORM_PIXEL(inputImage, uv + vec2(-px.x, px.y)).rgb), t = luma(IMG_NORM_PIXEL(inputImage, uv + vec2(0.0, px.y)).rgb);
    float tr = luma(IMG_NORM_PIXEL(inputImage, uv + px).rgb), l = luma(IMG_NORM_PIXEL(inputImage, uv - vec2(px.x, 0.0)).rgb);
    float r = luma(IMG_NORM_PIXEL(inputImage, uv + vec2(px.x, 0.0)).rgb), bl = luma(IMG_NORM_PIXEL(inputImage, uv - px).rgb);
    float b = luma(IMG_NORM_PIXEL(inputImage, uv - vec2(0.0, px.y)).rgb), br = luma(IMG_NORM_PIXEL(inputImage, uv + vec2(px.x, -px.y)).rgb);
    float gx = -tl - 2.0 * l - bl + tr + 2.0 * r + br;
    float gy = -tl - 2.0 * t - tr + bl + 2.0 * b + br;
    return length(vec2(gx, gy));
}

void main() {
    vec2 uv = isf_FragNormCoord;
    vec2 px = 1.0 / RENDERSIZE;
    float e;
    if (Sobel) e = sobel(uv, px);
    else e = abs(luma(IMG_NORM_PIXEL(inputImage, uv + px).rgb) - luma(IMG_NORM_PIXEL(inputImage, uv - px).rgb));
    e = max(e * Intensity * 0.05 - Threshold, 0.0);
    vec4 c = IMG_THIS_PIXEL(inputImage);
    vec3 col = clamp(c.rgb * e, 0.0, 1.0);
    gl_FragColor = Opaque ? vec4(col, 1.0) : vec4(col, clamp(e, 0.0, 1.0));
}
