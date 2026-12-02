/*{
    "DESCRIPTION": "Embossed relief",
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
            "DEFAULT": 2.0,
            "MIN": 0.0,
            "MAX": 10.0
        },
        {
            "NAME": "Colorize",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Brightness",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        }
    ]
}*/
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

void main() {
    vec2 uv = isf_FragNormCoord;
    vec2 px = 1.0 / RENDERSIZE;
    vec4 c = IMG_THIS_PIXEL(inputImage);
    float d = luma(IMG_NORM_PIXEL(inputImage, uv - px).rgb) - luma(IMG_NORM_PIXEL(inputImage, uv + px).rgb);
    float e = Brightness + d * Intensity;
    gl_FragColor = vec4(clamp(mix(vec3(e), c.rgb * e * 2.0, Colorize), 0.0, 1.0), c.a);
}
