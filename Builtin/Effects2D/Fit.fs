/*{
    "DESCRIPTION": "Fit, fill, stretch, or tile input texture with offset and scale",
    "ISFVSN": "2",
    "INPUTS": [
        { "NAME": "inputImage", "TYPE": "image" },
        { "NAME": "Mode", "TYPE": "long", "DEFAULT": 0, "VALUES": [0, 1, 2, 3], "LABELS": ["Fit", "Fill", "Stretch", "Tile"] },
        { "NAME": "Scale", "TYPE": "float", "DEFAULT": 1.0, "MIN": 0.1, "MAX": 8.0 },
        { "NAME": "Offset", "TYPE": "point2D", "DEFAULT": [0.0, 0.0], "MIN": [-1.0, -1.0], "MAX": [1.0, 1.0] },
        { "NAME": "Background", "TYPE": "color", "DEFAULT": [0.0, 0.0, 0.0, 0.0] }
    ]
}*/
void main() {
    vec2 uv = isf_FragNormCoord;
    float inAspect = _inputImage_imgSize.x / max(1.0, _inputImage_imgSize.y);
    float outAspect = RENDERSIZE.x / max(1.0, RENDERSIZE.y);
    vec2 p = uv - 0.5 - Offset;
    p /= max(0.01, Scale);
    if (Mode == 0) {
        if (inAspect > outAspect) p.y *= inAspect / outAspect;
        else p.x *= outAspect / inAspect;
    } else if (Mode == 1) {
        if (inAspect > outAspect) p.x *= outAspect / inAspect;
        else p.y *= inAspect / outAspect;
    }
    p += 0.5;
    if (Mode == 3) {
        gl_FragColor = IMG_NORM_PIXEL(inputImage, fract(p));
    } else if (p.x < 0.0 || p.x > 1.0 || p.y < 0.0 || p.y > 1.0) {
        gl_FragColor = Background;
    } else {
        gl_FragColor = IMG_NORM_PIXEL(inputImage, p);
    }
}
