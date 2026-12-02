/*{
    "DESCRIPTION": "Heart shape",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Generator"
    ],
    "INPUTS": [
        {
            "NAME": "Size",
            "TYPE": "float",
            "DEFAULT": 0.25,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Fill Color",
            "TYPE": "color",
            "DEFAULT": [
                1.0,
                0.0,
                0.0,
                1.0
            ]
        }
    ]
}*/
void main() {
    vec2 p = (isf_FragNormCoord - vec2(0.5, 0.45)) * vec2(RENDERSIZE.x / RENDERSIZE.y, 1.0) / max(Size, 0.001);
    p.y -= sqrt(abs(p.x)) * 0.35;
    float d = length(p) - 0.45;
    float a = 1.0 - smoothstep(-0.01, 0.01, d);
    gl_FragColor = vec4(Fill_Color.rgb, Fill_Color.a * a);
}
