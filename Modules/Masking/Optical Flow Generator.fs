/*{
    "DESCRIPTION": "Outputs the image's motion as colors (R = x, G = y, 0.5 = still)",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Masking"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Scale",
            "TYPE": "float",
            "DEFAULT": 10.0,
            "MIN": 0.5,
            "MAX": 50.0
        },
        {
            "NAME": "Offset",
            "TYPE": "float",
            "DEFAULT": 0.01,
            "MIN": 0.0001,
            "MAX": 1.0
        },
        {
            "NAME": "Noise Removal",
            "TYPE": "float",
            "DEFAULT": 0.2,
            "MIN": 0.0,
            "MAX": 1.0
        }
    ],
    "PASSES": [
        {
            "TARGET": "flowOut"
        },
        {
            "TARGET": "lastFrame",
            "PERSISTENT": true,
            "FLOAT": false
        },
        {}
    ]
}*/
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

vec2 flowAt(vec2 uv) {
    vec2 px = Scale / RENDERSIZE;
    float dx = luma(IMG_NORM_PIXEL(inputImage, uv + vec2(px.x, 0.0)).rgb) - luma(IMG_NORM_PIXEL(inputImage, uv - vec2(px.x, 0.0)).rgb);
    float dy = luma(IMG_NORM_PIXEL(inputImage, uv + vec2(0.0, px.y)).rgb) - luma(IMG_NORM_PIXEL(inputImage, uv - vec2(0.0, px.y)).rgb);
    float dt = luma(IMG_NORM_PIXEL(inputImage, uv).rgb) - luma(IMG_NORM_PIXEL(lastFrame, uv).rgb);
    vec2 grad = vec2(dx, dy);
    return -dt * grad / (dot(grad, grad) + Offset);
}
void main() {
    vec2 uv = isf_FragNormCoord;
    if (PASSINDEX == 0) {
        vec2 f = flowAt(uv);
        if (length(f) < Noise_Removal * 0.1) f = vec2(0.0);
        gl_FragColor = vec4(clamp(f * 0.5 + 0.5, 0.0, 1.0), 0.5, 1.0);
    } else if (PASSINDEX == 1) {
        gl_FragColor = IMG_THIS_PIXEL(inputImage);
    } else {
        gl_FragColor = IMG_THIS_PIXEL(flowOut);
    }
}
