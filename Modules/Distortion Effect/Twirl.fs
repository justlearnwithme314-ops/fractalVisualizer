/*{
    "DESCRIPTION": "Twists the image around a point",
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
            "NAME": "Radius",
            "TYPE": "float",
            "DEFAULT": 5.0,
            "MIN": 0.0,
            "MAX": 20.0
        },
        {
            "NAME": "Amount",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": -10.0,
            "MAX": 10.0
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
        }
    ]
}*/
vec2 toAspect(vec2 uv) { return vec2(uv.x * RENDERSIZE.x / RENDERSIZE.y, uv.y); }
vec2 fromAspect(vec2 p) { return vec2(p.x * RENDERSIZE.y / RENDERSIZE.x, p.y); }
mat2 rot(float a) { float c = cos(a), s = sin(a); return mat2(c, -s, s, c); }

void main() {
    vec2 p = toAspect(isf_FragNormCoord - Center);
    float r = length(p);
    float R = Radius * 0.1;
    if (r < R) p = rot(Amount * pow(1.0 - r / R, 2.0)) * p;
    gl_FragColor = IMG_NORM_PIXEL(inputImage, Center + fromAspect(p));
}
