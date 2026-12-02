/*{
    "DESCRIPTION": "Masks the image with an accumulating trail of the mask input's bright areas",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Masking"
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
            "NAME": "RGB_mode",
            "TYPE": "bool",
            "DEFAULT": true
        }
    ],
    "PASSES": [
        {
            "TARGET": "trail",
            "PERSISTENT": true,
            "FLOAT": true
        },
        {}
    ]
}*/
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

void main() {
    vec2 uv = isf_FragNormCoord;
    if (PASSINDEX == 0) {
        vec4 m = IMG_NORM_PIXEL(maskImage, uv);
        vec3 v = clamp((m.rgb - 0.5) * Contrast + 0.5 + Bright, 0.0, 1.0);
        vec4 prev = IMG_THIS_PIXEL(trail) * 0.96;
        gl_FragColor = max(prev, vec4(RGB_mode ? v : vec3(luma(v)), 1.0));
    } else {
        vec4 c = IMG_THIS_PIXEL(inputImage);
        vec3 m = IMG_THIS_PIXEL(trail).rgb;
        gl_FragColor = RGB_mode ? vec4(c.rgb * m, c.a * max(m.r, max(m.g, m.b))) : vec4(c.rgb, c.a * m.r);
    }
}
