/*{
    "DESCRIPTION": "Darkening glow (inverse bloom)",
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
            "NAME": "BlurAmount",
            "TYPE": "float",
            "DEFAULT": 12.0,
            "MIN": 0.0,
            "MAX": 100.0
        },
        {
            "NAME": "Intensity",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 4.0
        }
    ],
    "PASSES": [
        {
            "TARGET": "blurH",
            "WIDTH": "floor($WIDTH/4.0)",
            "HEIGHT": "floor($HEIGHT/4.0)"
        },
        {
            "TARGET": "blurV",
            "WIDTH": "floor($WIDTH/4.0)",
            "HEIGHT": "floor($HEIGHT/4.0)"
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

float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

void main() {
    vec2 uv = isf_FragNormCoord;
    float s = BlurAmount / 12.0;
    if (PASSINDEX == 0) { gl_FragColor = blur9(inputImage, uv, vec2(s / RENDERSIZE.x, 0.0)); return; }
    if (PASSINDEX == 1) { gl_FragColor = blur9(blurH, uv, vec2(0.0, s / RENDERSIZE.y)); return; }
    vec4 c = IMG_THIS_PIXEL(inputImage);
    vec4 b = IMG_NORM_PIXEL(blurV, uv);
    vec3 dark = min(b.rgb, c.rgb);
    gl_FragColor = vec4(clamp(mix(c.rgb, dark * dark, clamp(Intensity, 0.0, 1.0)), 0.0, 1.0), c.a);
}
