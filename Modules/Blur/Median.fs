/*{
    "DESCRIPTION": "Median filter (removes speckles, keeps edges)",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Blur"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Radius",
            "TYPE": "float",
            "DEFAULT": 4.0,
            "MIN": 0.0,
            "MAX": 20.0
        }
    ]
}*/
#define S2(a, b) temp = a; a = min(a, b); b = max(temp, b);
void main() {
    vec2 uv = isf_FragNormCoord;
    vec2 px = Radius / RENDERSIZE / 1.5;
    vec4 v[9];
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++)
            v[(dy + 1) * 3 + dx + 1] = IMG_NORM_PIXEL(inputImage, uv + vec2(dx, dy) * px);
    vec4 temp;
    S2(v[1], v[2]); S2(v[4], v[5]); S2(v[7], v[8]); S2(v[0], v[1]); S2(v[3], v[4]); S2(v[6], v[7]);
    S2(v[1], v[2]); S2(v[4], v[5]); S2(v[7], v[8]); S2(v[0], v[3]); S2(v[5], v[8]); S2(v[4], v[7]);
    S2(v[3], v[6]); S2(v[1], v[4]); S2(v[2], v[5]); S2(v[4], v[7]); S2(v[4], v[2]); S2(v[6], v[4]);
    S2(v[4], v[2]);
    gl_FragColor = v[4];
}
