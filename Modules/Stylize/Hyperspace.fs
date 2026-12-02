/*{
    "DESCRIPTION": "Stretches the image into streaks flying past",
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
            "NAME": "CenterX",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "ScrollAmount",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "RightScrollOffset",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "MidHeight",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Seamless",
            "TYPE": "bool",
            "DEFAULT": true
        }
    ]
}*/
void main() {
    vec2 uv = isf_FragNormCoord;
    bool right = uv.x > CenterX;
    float x = right ? (uv.x - CenterX) / max(1.0 - CenterX, 0.001) : (CenterX - uv.x) / max(CenterX, 0.001);
    float depth = 1.0 / max(x, 0.02);
    float scroll = ScrollAmount + (right ? RightScrollOffset : 0.0);
    float u = fract(depth * 0.1 + scroll);
    if (Seamless) u = abs(u * 2.0 - 1.0);
    float v = (uv.y - MidHeight) * depth * 0.1 + 0.5;
    vec4 c = IMG_NORM_PIXEL(inputImage, vec2(u, fract(v)));
    gl_FragColor = vec4(c.rgb * clamp(x * 1.5, 0.0, 1.0), c.a);
}
