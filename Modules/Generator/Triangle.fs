/*{
    "DESCRIPTION": "Triangle from three points",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Generator"
    ],
    "INPUTS": [
        {
            "NAME": "Pt1",
            "TYPE": "point2D",
            "DEFAULT": [
                0.0,
                0.0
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
            "NAME": "Pt2",
            "TYPE": "point2D",
            "DEFAULT": [
                0.5,
                1.0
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
            "NAME": "Pt3",
            "TYPE": "point2D",
            "DEFAULT": [
                1.0,
                0.0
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
            "NAME": "FillColor",
            "TYPE": "color",
            "DEFAULT": [
                1,
                1,
                1,
                1
            ]
        },
        {
            "NAME": "BgColor",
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
float side(vec2 p, vec2 a, vec2 b) { return (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x); }
void main() {
    vec2 p = isf_FragNormCoord;
    float d1 = side(p, Pt1, Pt2), d2 = side(p, Pt2, Pt3), d3 = side(p, Pt3, Pt1);
    bool neg = d1 < 0.0 || d2 < 0.0 || d3 < 0.0, pos = d1 > 0.0 || d2 > 0.0 || d3 > 0.0;
    gl_FragColor = !(neg && pos) ? FillColor : BgColor;
}
