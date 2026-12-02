/*{
    "DESCRIPTION": "Checkerboard pattern",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Generator"
    ],
    "INPUTS": [
        {
            "NAME": "Width",
            "TYPE": "float",
            "DEFAULT": 0.25,
            "MIN": 0.001,
            "MAX": 1.0
        },
        {
            "NAME": "Offset",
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
            "NAME": "Color1",
            "TYPE": "color",
            "DEFAULT": [
                1,
                1,
                1,
                1
            ]
        },
        {
            "NAME": "Color2",
            "TYPE": "color",
            "DEFAULT": [
                0,
                0,
                0,
                1
            ]
        }
    ]
}*/
void main() {
    vec2 p = (isf_FragNormCoord * vec2(RENDERSIZE.x / RENDERSIZE.y, 1.0) + Offset) / Width;
    float k = mod(floor(p.x) + floor(p.y), 2.0);
    gl_FragColor = k < 0.5 ? Color1 : Color2;
}
