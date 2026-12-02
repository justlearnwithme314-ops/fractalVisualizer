/*{
    "DESCRIPTION": "Cartoon: posterized colors with dark outlines",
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
            "NAME": "NormalEdgeThreshold",
            "TYPE": "float",
            "DEFAULT": 0.03,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "QLevel",
            "TYPE": "float",
            "DEFAULT": 32.0,
            "MIN": 2.0,
            "MAX": 64.0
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
    vec4 c = IMG_THIS_PIXEL(inputImage);
    float e = sobel(uv, 1.0 / RENDERSIZE);
    vec3 q = floor(c.rgb * QLevel * 0.25 + 0.5) / (QLevel * 0.25);
    gl_FragColor = vec4(e > NormalEdgeThreshold * 10.0 ? vec3(0.0) : q, c.a);
}
