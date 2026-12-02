/*{
    "DESCRIPTION": "Sharpen each channel",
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
            "NAME": "IntensityR",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 10.0
        },
        {
            "NAME": "IntensityG",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 10.0
        },
        {
            "NAME": "IntensityB",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 10.0
        }
    ]
}*/
vec4 laplace(vec2 uv) {
    vec2 px = 1.0 / RENDERSIZE;
    vec4 c = IMG_NORM_PIXEL(inputImage, uv);
    vec4 n = IMG_NORM_PIXEL(inputImage, uv + vec2(0.0, px.y)) + IMG_NORM_PIXEL(inputImage, uv - vec2(0.0, px.y)) +
             IMG_NORM_PIXEL(inputImage, uv + vec2(px.x, 0.0)) + IMG_NORM_PIXEL(inputImage, uv - vec2(px.x, 0.0));
    return c * 4.0 - n;
}

void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    vec3 d = laplace(isf_FragNormCoord).rgb * vec3(IntensityR, IntensityG, IntensityB);
    gl_FragColor = vec4(clamp(c.rgb + d, 0.0, 1.0), c.a);
}
