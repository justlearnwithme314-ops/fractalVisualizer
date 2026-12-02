/*{
    "DESCRIPTION": "Pencil sketch",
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
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 4.0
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
    float e = sobel(uv, 1.0 / RENDERSIZE) * Intensity;
    float l = luma(IMG_THIS_PIXEL(inputImage).rgb);
    float hatch = step(0.5, fract((gl_FragCoord.x + gl_FragCoord.y) / 6.0)) * (1.0 - l) * 0.3;
    gl_FragColor = vec4(vec3(clamp(1.0 - e - hatch, 0.0, 1.0)), 1.0);
}
