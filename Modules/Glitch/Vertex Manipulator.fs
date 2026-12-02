/*{
    "DESCRIPTION": "Moves the image's four corners",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Glitch"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Top Left",
            "TYPE": "point2D",
            "DEFAULT": [
                0.0,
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
            "NAME": "Bottom Left",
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
            "NAME": "Top Right",
            "TYPE": "point2D",
            "DEFAULT": [
                1.0,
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
            "NAME": "Bottom Right",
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
        }
    ]
}*/
float cross2(vec2 a, vec2 b) { return a.x * b.y - a.y * b.x; }
// inverse bilinear interpolation
vec2 invBilinear(vec2 p, vec2 a, vec2 b, vec2 c, vec2 d) {
    vec2 e = b - a, f = d - a, g = a - b + c - d, h = p - a;
    float k2 = cross2(g, f), k1 = cross2(e, f) + cross2(h, g), k0 = cross2(h, e);
    if (abs(k2) < 1e-5) { float v = -k0 / k1; float u = (h.x - f.x * v) / (e.x + g.x * v); return vec2(u, v); }
    float w = k1 * k1 - 4.0 * k0 * k2;
    if (w < 0.0) return vec2(-1.0);
    w = sqrt(w);
    float v = (-k1 - w) / (2.0 * k2);
    if (v < 0.0 || v > 1.0) v = (-k1 + w) / (2.0 * k2);
    float u = (h.x - f.x * v) / (e.x + g.x * v);
    return vec2(u, v);
}
void main() {
    vec2 uv = invBilinear(isf_FragNormCoord, Bottom_Left, Bottom_Right, Top_Right, Top_Left);
    gl_FragColor = any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0))) ? vec4(0.0) : IMG_NORM_PIXEL(inputImage, uv);
}
