/*{
    "DESCRIPTION": "Scrolls and mirrors the image",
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
            "NAME": "Slide",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": -1.0,
            "MAX": 1.0
        },
        {
            "NAME": "Shift",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": -1.0,
            "MAX": 1.0
        },
        {
            "NAME": "MirrorHorizontal",
            "TYPE": "bool",
            "DEFAULT": true
        },
        {
            "NAME": "MirrorVertical",
            "TYPE": "bool",
            "DEFAULT": true
        }
    ]
}*/
vec2 scrollFlip(vec2 uv, float slide, float shift, bool mh, bool mv) {
    uv.x = uv.x + slide;
    uv.y = uv.y + shift;
    if (mh) uv.x = abs(mod(uv.x + 1.0, 2.0) - 1.0); else uv.x = fract(uv.x);
    if (mv) uv.y = abs(mod(uv.y + 1.0, 2.0) - 1.0); else uv.y = fract(uv.y);
    return uv;
}

void main() {
    gl_FragColor = IMG_NORM_PIXEL(inputImage, scrollFlip(isf_FragNormCoord, Slide, Shift, MirrorHorizontal, MirrorVertical));
}
