/*{
    "DESCRIPTION": "Recolors the image with a palette derived from a base color (or a sampled pixel)",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Color Effect"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Sample Mode",
            "TYPE": "long",
            "DEFAULT": 0,
            "VALUES": [
                0,
                1
            ],
            "LABELS": [
                "Base Color",
                "Pixel Point"
            ]
        },
        {
            "NAME": "Color Mode",
            "TYPE": "long",
            "DEFAULT": 0,
            "VALUES": [
                0,
                1,
                2,
                3,
                4,
                5
            ],
            "LABELS": [
                "Split Complementary",
                "Complementary",
                "Triadic",
                "Analogous",
                "Monochromatic",
                "Tetradic"
            ]
        },
        {
            "NAME": "Color Count",
            "TYPE": "float",
            "DEFAULT": 7.0,
            "MIN": 2.0,
            "MAX": 32.0
        },
        {
            "NAME": "Base Color",
            "TYPE": "color",
            "DEFAULT": [
                0.25,
                0.59,
                0.9,
                1.0
            ]
        },
        {
            "NAME": "Pixel Point",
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
vec3 rgb2hsv(vec3 c) {
    vec4 K = vec4(0.0, -1.0 / 3.0, 2.0 / 3.0, -1.0);
    vec4 p = mix(vec4(c.bg, K.wz), vec4(c.gb, K.xy), step(c.b, c.g));
    vec4 q = mix(vec4(p.xyw, c.r), vec4(c.r, p.yzx), step(p.x, c.r));
    float d = q.x - min(q.w, q.y);
    return vec3(abs(q.z + (q.w - q.y) / (6.0 * d + 1e-10)), d / (q.x + 1e-10), q.x);
}
vec3 hsv2rgb(vec3 c) {
    vec3 p = abs(fract(c.xxx + vec3(1.0, 2.0 / 3.0, 1.0 / 3.0)) * 6.0 - 3.0);
    return c.z * mix(vec3(1.0), clamp(p - 1.0, 0.0, 1.0), c.y);
}

vec3 paletteColor(vec3 base, int mode, int idx, int count) {
    vec3 h = rgb2hsv(base);
    float offs[4];
    int n = 1;
    if (mode == 0) { offs[0] = 0.0; offs[1] = 0.4167; offs[2] = 0.5833; n = 3; }
    else if (mode == 1) { offs[0] = 0.0; offs[1] = 0.5; n = 2; }
    else if (mode == 2) { offs[0] = 0.0; offs[1] = 0.3333; offs[2] = 0.6667; n = 3; }
    else if (mode == 3) { offs[0] = -0.0833; offs[1] = 0.0; offs[2] = 0.0833; n = 3; }
    else if (mode == 4) { offs[0] = 0.0; n = 1; }
    else { offs[0] = 0.0; offs[1] = 0.25; offs[2] = 0.5; offs[3] = 0.75; n = 4; }
    float t = float(idx) / float(max(count - 1, 1));
    int k = idx - (idx / n) * n;
    float v = mix(0.2, 1.0, t);
    return hsv2rgb(vec3(fract(h.x + offs[k]), h.y, mix(h.z * 0.3, 1.0, v)));
}

float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    vec3 base = Sample_Mode == 0 ? Base_Color.rgb : IMG_NORM_PIXEL(inputImage, Pixel_Point).rgb;
    int count = int(Color_Count);
    int idx = int(clamp(luma(c.rgb), 0.0, 0.9999) * float(count));
    gl_FragColor = vec4(paletteColor(base, Color_Mode, idx, count), c.a);
}
