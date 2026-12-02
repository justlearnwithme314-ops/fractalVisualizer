/*{
    "DESCRIPTION": "Bulge (positive Level) or pinch (negative) around a point",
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
            "DEFAULT": 0.5,
            "MIN": -1.0,
            "MAX": 1.0
        },
        {
            "NAME": "Radius",
            "TYPE": "float",
            "DEFAULT": 0.25,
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
        }
    ]
}*/
vec2 toAspect(vec2 uv) { return vec2(uv.x * RENDERSIZE.x / RENDERSIZE.y, uv.y); }
vec2 fromAspect(vec2 p) { return vec2(p.x * RENDERSIZE.y / RENDERSIZE.x, p.y); }

void main() {
    vec2 p = toAspect(isf_FragNormCoord - Center);
    float r = length(p);
    if (r < Radius && Radius > 0.0) {
        float t = r / Radius;
        p *= mix(1.0, smoothstep(0.0, 1.0, t), Level);
    }
    gl_FragColor = IMG_NORM_PIXEL(inputImage, Center + fromAspect(p));
}
