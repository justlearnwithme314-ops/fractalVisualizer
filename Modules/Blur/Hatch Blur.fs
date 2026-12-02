/*{
    "DESCRIPTION": "Blur along two crossing directions",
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
            "NAME": "Width",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Angle",
            "TYPE": "float",
            "DEFAULT": 0.125,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Quality",
            "TYPE": "long",
            "DEFAULT": 1,
            "VALUES": [
                0,
                1,
                2
            ],
            "LABELS": [
                "Low",
                "Mid",
                "High"
            ]
        }
    ]
}*/
int samplesFor(int q) { return q == 0 ? 8 : (q == 1 ? 16 : 32); }
vec4 lineBlur(vec2 uv, vec2 dir, int n) {
    vec4 acc = vec4(0.0);
    for (int i = 0; i < 32; i++) {
        if (i >= n) break;
        float t = float(i) / float(max(n - 1, 1)) - 0.5;
        acc += IMG_NORM_PIXEL(inputImage, uv + dir * t);
    }
    return acc / float(n);
}

void main() {
    float a = Angle * 6.2831853;
    vec2 k = vec2(RENDERSIZE.y / RENDERSIZE.x, 1.0) * Width * 0.25;
    vec2 d1 = vec2(cos(a), sin(a)) * k, d2 = vec2(-sin(a), cos(a)) * k;
    int n = samplesFor(Quality);
    gl_FragColor = 0.5 * (lineBlur(isf_FragNormCoord, d1, n) + lineBlur(isf_FragNormCoord, d2, n));
}
