/*{
    "DESCRIPTION": "Barrel / pincushion lens distortion",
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
            "MIN": -4.0,
            "MAX": 4.0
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
    float r2 = dot(p, p);
    p *= 1.0 + (Level - 1.0) * 0.5 * r2 + (Level - 1.0) * 0.25 * r2 * r2;
    vec2 uv = Center + fromAspect(p);
    gl_FragColor = any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0))) ? vec4(0.0) : IMG_NORM_PIXEL(inputImage, uv);
}
