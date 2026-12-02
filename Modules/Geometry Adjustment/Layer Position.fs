/*{
    "DESCRIPTION": "Moves the image (0.5, 0.5 = centered)",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Geometry Adjustment"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Offset",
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
            "NAME": "RepeatImage",
            "TYPE": "bool",
            "DEFAULT": false
        }
    ]
}*/
void main() {
    vec2 uv = isf_FragNormCoord - (Offset - 0.5);
    if (RepeatImage) uv = fract(uv);
    gl_FragColor = any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0))) ? vec4(0.0) : IMG_NORM_PIXEL(inputImage, uv);
}
