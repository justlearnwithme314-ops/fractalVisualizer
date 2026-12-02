/*{
    "DESCRIPTION": "Top and bottom halves scroll/mirror independently",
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
            "NAME": "Slidetop",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": -1.0,
            "MAX": 1.0
        },
        {
            "NAME": "Shifttop",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": -1.0,
            "MAX": 1.0
        },
        {
            "NAME": "MirrorHorizontaltop",
            "TYPE": "bool",
            "DEFAULT": true
        },
        {
            "NAME": "MirrorVerticaltop",
            "TYPE": "bool",
            "DEFAULT": true
        },
        {
            "NAME": "Slidebot",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": -1.0,
            "MAX": 1.0
        },
        {
            "NAME": "Shiftbot",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": -1.0,
            "MAX": 1.0
        },
        {
            "NAME": "MirrorHorizontalbot",
            "TYPE": "bool",
            "DEFAULT": true
        },
        {
            "NAME": "MirrorVerticalbot",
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
    vec2 uv = isf_FragNormCoord;
    vec2 q = uv.y >= 0.5 ? scrollFlip(uv, Slidetop, Shifttop, MirrorHorizontaltop, MirrorVerticaltop)
                         : scrollFlip(uv, Slidebot, Shiftbot, MirrorHorizontalbot, MirrorVerticalbot);
    gl_FragColor = IMG_NORM_PIXEL(inputImage, q);
}
