/*{
    "DESCRIPTION": "Wraps the image around a circle (polar mapping)",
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
            "NAME": "InputAngle",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "InputRadius",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 4.0
        },
        {
            "NAME": "InputCenter",
            "TYPE": "point2D",
            "DEFAULT": [
                0.0,
                0.0
            ],
            "MIN": [
                -1.0,
                -1.0
            ],
            "MAX": [
                1.0,
                1.0
            ]
        },
        {
            "NAME": "Mirror",
            "TYPE": "bool",
            "DEFAULT": false
        },
        {
            "NAME": "CorrectAspect",
            "TYPE": "bool",
            "DEFAULT": true
        }
    ]
}*/
void main() {
    vec2 p = (isf_FragNormCoord - 0.5) * 2.0 - InputCenter;
    if (CorrectAspect) p.x *= RENDERSIZE.x / RENDERSIZE.y;
    float a = atan(p.y, p.x) / 6.2831853 + 0.5 + InputAngle;
    float r = length(p) / max(InputRadius, 0.001);
    vec2 uv = vec2(fract(a), r);
    if (Mirror) uv.x = 1.0 - abs(uv.x * 2.0 - 1.0);
    gl_FragColor = r > 1.0 ? vec4(0.0) : IMG_NORM_PIXEL(inputImage, uv);
}
