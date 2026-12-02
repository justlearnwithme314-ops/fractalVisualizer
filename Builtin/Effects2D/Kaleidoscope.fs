/*{
    "DESCRIPTION": "Mirror the image into Iterations segments",
    "ISFVSN": "2",
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Iterations",
            "TYPE": "float",
            "DEFAULT": 6.0,
            "MIN": 1.0,
            "MAX": 32.0
        },
        {
            "NAME": "Zoom",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.1,
            "MAX": 10.0
        },
        {
            "NAME": "Rotation",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": -1.0,
            "MAX": 1.0
        },
        {
            "NAME": "Fill Edges",
            "TYPE": "bool",
            "DEFAULT": true
        }
    ]
}*/
void main() {
    float aspect = RENDERSIZE.x / RENDERSIZE.y;
    vec2 p = isf_FragNormCoord - 0.5;
    p.x *= aspect;
    float r = length(p) / Zoom;
    float a = atan(p.y, p.x) + Rotation * 6.2831853;
    float seg = 6.2831853 / max(floor(Iterations + 0.5), 1.0);
    a = mod(a, seg);
    a = abs(a - seg * 0.5);
    vec2 q = vec2(cos(a), sin(a)) * r;
    q.x /= aspect;
    vec2 uv = q + 0.5;
    if (Fill_Edges) uv = abs(mod(uv + 1.0, 2.0) - 1.0);
    else if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) { gl_FragColor = vec4(0.0); return; }
    gl_FragColor = IMG_NORM_PIXEL(inputImage, uv);
}
