/*{
    "DESCRIPTION": "Palette swatches derived from a base color",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Generator"
    ],
    "INPUTS": [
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
                "Basic Complementary",
                "Split Complementary",
                "Triadic",
                "Tetradic",
                "Analogous",
                "Monochromatic"
            ]
        },
        {
            "NAME": "Color Count",
            "TYPE": "float",
            "DEFAULT": 5.0,
            "MIN": 1.0,
            "MAX": 16.0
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

void main() {
    int n = int(Color_Count);
    int i = int(clamp(isf_FragNormCoord.x, 0.0, 0.9999) * float(n));
    vec3 h = rgb2hsv(Base_Color.rgb);
    float off = 0.0;
    if (Color_Mode == 0) off = float(i % 2) * 0.5;
    else if (Color_Mode == 1) off = (i % 3 == 0) ? 0.0 : (i % 3 == 1 ? 0.4167 : 0.5833);
    else if (Color_Mode == 2) off = float(i % 3) / 3.0;
    else if (Color_Mode == 3) off = float(i % 4) * 0.25;
    else if (Color_Mode == 4) off = (float(i) - float(n - 1) * 0.5) * 0.0833;
    float v = Color_Mode == 5 ? mix(0.25, 1.0, float(i) / float(max(n - 1, 1))) : h.z;
    gl_FragColor = vec4(hsv2rgb(vec3(fract(h.x + off), h.y, v)), Base_Color.a);
}
