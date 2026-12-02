/*{
    "DESCRIPTION": "Wide multi-level glow",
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
    ],
    "PASSES": [
        {
            "TARGET": "g1",
            "WIDTH": "floor($WIDTH/4.0)",
            "HEIGHT": "floor($HEIGHT/4.0)"
        },
        {
            "TARGET": "g2",
            "WIDTH": "floor($WIDTH/4.0)",
            "HEIGHT": "floor($HEIGHT/4.0)"
        },
        {
            "TARGET": "g3",
            "WIDTH": "floor($WIDTH/16.0)",
            "HEIGHT": "floor($HEIGHT/16.0)"
        },
        {
            "TARGET": "g4",
            "WIDTH": "floor($WIDTH/16.0)",
            "HEIGHT": "floor($HEIGHT/16.0)"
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
    if (PASSINDEX == 0) { gl_FragColor = blur9(inputImage, uv, vec2(2.0 / RENDERSIZE.x, 0.0)); return; }
    if (PASSINDEX == 1) { gl_FragColor = blur9(g1, uv, vec2(0.0, 2.0 / RENDERSIZE.y)); return; }
    if (PASSINDEX == 2) { gl_FragColor = blur9(g2, uv, vec2(2.0 / RENDERSIZE.x, 0.0)); return; }
    if (PASSINDEX == 3) { gl_FragColor = blur9(g3, uv, vec2(0.0, 2.0 / RENDERSIZE.y)); return; }
    vec4 c = IMG_THIS_PIXEL(inputImage);
    vec3 glow = IMG_NORM_PIXEL(g2, uv).rgb * 0.5 + IMG_NORM_PIXEL(g4, uv).rgb * 0.5;
    gl_FragColor = vec4(clamp(c.rgb + glow * Intensity * 0.5, 0.0, 1.0), c.a);
}
