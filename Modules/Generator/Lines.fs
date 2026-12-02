/*{
    "DESCRIPTION": "Parallel lines",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Generator"
    ],
    "INPUTS": [
        {
            "NAME": "Spacing",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.001,
            "MAX": 1.0
        },
        {
            "NAME": "Line_width",
            "TYPE": "float",
            "DEFAULT": 0.05,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Angle",
            "TYPE": "float",
            "DEFAULT": 0.25,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Shift",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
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
                0
            ]
        }
    ]
}*/
mat2 rot(float a) { float c = cos(a), s = sin(a); return mat2(c, -s, s, c); }

void main() {
    vec2 p = rot(Angle * 3.14159265) * ((isf_FragNormCoord - 0.5) * vec2(RENDERSIZE.x / RENDERSIZE.y, 1.0));
    float d = fract(p.x / (Spacing * 0.25) + Shift);
    float w = Line_width / max(Spacing, 0.001);
    gl_FragColor = d < w ? Color1 : Color2;
}
