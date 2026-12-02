/*{
    "DESCRIPTION": "Water ripples from the center",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Distortion Effect"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Level",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 4.0
        },
        {
            "NAME": "Offset",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "X_smear",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Y_smear",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Center",
            "TYPE": "point2D",
            "DEFAULT": [
                0.5,
                0.5
            ],
            "MIN": [
                0.0,
                0.0
            ],
            "MAX": [
                1.0,
                1.0
            ]
        },
        {
            "NAME": "Mode",
            "TYPE": "long",
            "DEFAULT": 0,
            "VALUES": [
                0,
                1
            ],
            "LABELS": [
                "Single",
                "Multiple"
            ]
        }
    ]
}*/
vec2 toAspect(vec2 uv) { return vec2(uv.x * RENDERSIZE.x / RENDERSIZE.y, uv.y); }
vec2 fromAspect(vec2 p) { return vec2(p.x * RENDERSIZE.y / RENDERSIZE.x, p.y); }

void main() {
    vec2 uv = isf_FragNormCoord;
    vec2 p = toAspect(uv - Center);
    float r = length(p);
    float phase = (r * 40.0 - Offset * 6.2831853 - TIME * 2.0);
    float w = sin(phase) * Level * 0.01 / (1.0 + r * 4.0);
    if (Mode == 1) w += sin(toAspect(uv).x * 30.0 + TIME) * Level * 0.004 + sin(toAspect(uv).y * 37.0 - TIME * 1.3) * Level * 0.004;
    vec2 d = r > 0.0 ? fromAspect(p / r) * w : vec2(0.0);
    d += vec2(X_smear, Y_smear) * w * 4.0;
    gl_FragColor = IMG_NORM_PIXEL(inputImage, uv + d);
}
