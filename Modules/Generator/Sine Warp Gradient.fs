/*{
    "DESCRIPTION": "Interfering sine gradients",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Generator"
    ],
    "INPUTS": [
        {
            "NAME": "Size",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.01,
            "MAX": 4.0
        },
        {
            "NAME": "Rotation",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": -1.0,
            "MAX": 1.0
        },
        {
            "NAME": "Angle",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Shift",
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
            "NAME": "Xcolor",
            "TYPE": "color",
            "DEFAULT": [
                0.0,
                0.5,
                1.0,
                1.0
            ]
        },
        {
            "NAME": "Ycolor",
            "TYPE": "color",
            "DEFAULT": [
                0.0,
                0.5,
                1.0,
                1.0
            ]
        },
        {
            "NAME": "Background",
            "TYPE": "color",
            "DEFAULT": [
                0.0,
                0.0,
                0.0,
                0.0
            ]
        }
    ]
}*/
mat2 rot(float a) { float c = cos(a), s = sin(a); return mat2(c, -s, s, c); }

void main() {
    vec2 p = rot((Angle + TIME * Rotation * 0.1) * 6.2831853) * ((isf_FragNormCoord - Shift) * vec2(RENDERSIZE.x / RENDERSIZE.y, 1.0)) / Size;
    float x = 0.5 + 0.5 * sin(p.x * 6.2831853 + sin(p.y * 3.14159));
    float y = 0.5 + 0.5 * sin(p.y * 6.2831853 + sin(p.x * 3.14159));
    vec4 c = Background;
    c = mix(c, Xcolor, x * Xcolor.a);
    c = mix(c, Ycolor, y * Ycolor.a * 0.5);
    gl_FragColor = c;
}
