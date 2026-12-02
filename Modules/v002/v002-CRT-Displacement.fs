/*{
    "DESCRIPTION": "CRT tube curvature",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "v002"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Amount",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        }
    ]
}*/
void main() {
    vec2 p = isf_FragNormCoord * 2.0 - 1.0;
    vec2 off = abs(p.yx) / vec2(6.0, 4.0);
    p = p + p * off * off * Amount * 4.0;
    vec2 uv = p * 0.5 + 0.5;
    gl_FragColor = any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0))) ? vec4(0.0, 0.0, 0.0, 1.0) : IMG_NORM_PIXEL(inputImage, uv);
}
