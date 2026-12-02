/*{
    "DESCRIPTION": "Uses the second input's brightness as the first input's alpha",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Color Effect"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image",
            "LABEL": "Image"
        },
        {
            "NAME": "maskImage",
            "TYPE": "image",
            "LABEL": "Mask"
        },
        {
            "NAME": "Mask size mode",
            "TYPE": "long",
            "DEFAULT": 0,
            "VALUES": [
                0,
                1,
                2
            ],
            "LABELS": [
                "Fit",
                "Fill",
                "Stretch"
            ]
        },
        {
            "NAME": "Bright",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": -1.0,
            "MAX": 1.0
        },
        {
            "NAME": "Contrast",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 4.0
        },
        {
            "NAME": "Alpha Mode",
            "TYPE": "long",
            "DEFAULT": 0,
            "VALUES": [
                0,
                1,
                2
            ],
            "LABELS": [
                "Replace",
                "Multiply",
                "Add"
            ]
        },
        {
            "NAME": "ApplyAlpha",
            "TYPE": "bool",
            "DEFAULT": false
        }
    ]
}*/
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

vec2 maskUV(vec2 uv) {
    vec2 ms = max(_maskImage_imgSize, vec2(1.0));
    float ia = RENDERSIZE.x / RENDERSIZE.y, ma = ms.x / ms.y;
    if (Mask_size_mode == 2) return uv;
    bool wide = ma > ia;
    vec2 s = (Mask_size_mode == 0) == wide ? vec2(1.0, ia / ma) : vec2(ma / ia, 1.0);
    return (uv - 0.5) / s + 0.5;
}
void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    vec2 muv = maskUV(isf_FragNormCoord);
    float m = 0.0;
    if (all(greaterThanEqual(muv, vec2(0.0))) && all(lessThanEqual(muv, vec2(1.0))))
        m = clamp((luma(IMG_NORM_PIXEL(maskImage, muv).rgb) - 0.5) * Contrast + 0.5 + Bright, 0.0, 1.0);
    float a = Alpha_Mode == 0 ? m : (Alpha_Mode == 1 ? c.a * m : clamp(c.a + m, 0.0, 1.0));
    gl_FragColor = ApplyAlpha ? vec4(c.rgb * a, 1.0) : vec4(c.rgb, a);
}
