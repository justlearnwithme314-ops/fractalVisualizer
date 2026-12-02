/*{
    "DESCRIPTION": "High quality gaussian blur in several passes",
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
            "NAME": "BlurAmount",
            "TYPE": "float",
            "DEFAULT": 24.0,
            "MIN": 0.0,
            "MAX": 100.0
        }
    ],
    "PASSES": [
        {
            "TARGET": "halfH",
            "WIDTH": "floor($WIDTH/2.0)",
            "HEIGHT": "floor($HEIGHT/2.0)"
        },
        {
            "TARGET": "halfV",
            "WIDTH": "floor($WIDTH/2.0)",
            "HEIGHT": "floor($HEIGHT/2.0)"
        },
        {
            "TARGET": "fullH"
        },
        {
            "TARGET": "fullV"
        },
        {}
    ]
}*/
vec4 blur9(sampler2D tex, vec2 uv, vec2 dir) {
    vec4 c = texture(tex, uv) * 0.2270270270;
    c += texture(tex, uv + dir * 1.3846153846) * 0.3162162162;
    c += texture(tex, uv - dir * 1.3846153846) * 0.3162162162;
    c += texture(tex, uv + dir * 3.2307692308) * 0.0702702703;
    c += texture(tex, uv - dir * 3.2307692308) * 0.0702702703;
    return c;
}

void main() {
    vec2 uv = isf_FragNormCoord;
    float s = BlurAmount / 24.0;
    if (PASSINDEX == 0) gl_FragColor = blur9(inputImage, uv, vec2(2.0 * s / RENDERSIZE.x, 0.0));
    else if (PASSINDEX == 1) gl_FragColor = blur9(halfH, uv, vec2(0.0, 2.0 * s / RENDERSIZE.y));
    else if (PASSINDEX == 2) gl_FragColor = blur9(halfV, uv, vec2(s / RENDERSIZE.x, 0.0));
    else if (PASSINDEX == 3) gl_FragColor = blur9(fullH, uv, vec2(0.0, s / RENDERSIZE.y));
    else gl_FragColor = BlurAmount < 0.01 ? IMG_THIS_PIXEL(inputImage) : IMG_NORM_PIXEL(fullV, uv);
}
