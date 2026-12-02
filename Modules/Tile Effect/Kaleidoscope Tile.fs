/*{
    "DESCRIPTION": "Tiled kaleidoscope",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Tile Effect"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Size",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.01,
            "MAX": 2.0
        },
        {
            "NAME": "Sides",
            "TYPE": "float",
            "DEFAULT": 6.0,
            "MIN": 1.0,
            "MAX": 32.0
        },
        {
            "NAME": "Rotation",
            "TYPE": "float",
            "DEFAULT": 0.125,
            "MIN": 0.0,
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
            "NAME": "Slide1",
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
            "NAME": "Slide2",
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
            "NAME": "Shift",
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
        }
    ]
}*/
mat2 rot(float a) { float c = cos(a), s = sin(a); return mat2(c, -s, s, c); }

vec2 aspectP(vec2 uv) { return (uv - 0.5) * vec2(RENDERSIZE.x / RENDERSIZE.y, 1.0); }
vec2 unaspect(vec2 p) { return p / vec2(RENDERSIZE.x / RENDERSIZE.y, 1.0) + 0.5; }
vec2 mirrorUV(vec2 uv) { return abs(mod(uv + 1.0, 2.0) - 1.0); }

void main() {
    vec2 p = rot(Rotation * 6.2831853) * aspectP(isf_FragNormCoord) / Size + Slide1;
    vec2 cell = fract(p) - 0.5;
    float r = length(cell);
    float a = atan(cell.y, cell.x) + Angle * 6.2831853;
    float seg = 6.2831853 / floor(Sides);
    a = abs(mod(a, seg) - seg * 0.5);
    vec2 q = vec2(cos(a), sin(a)) * r + Slide2 + Shift;
    gl_FragColor = IMG_NORM_PIXEL(inputImage, mirrorUV(q + 0.5));
}
