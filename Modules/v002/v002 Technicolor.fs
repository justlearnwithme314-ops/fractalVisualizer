/*{
    "DESCRIPTION": "Classic Technicolor process emulation",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "v002"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Amount",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Style",
            "TYPE": "long",
            "DEFAULT": 1,
            "VALUES": [
                0,
                1,
                2
            ],
            "LABELS": [
                "Two strip",
                "Strip additive",
                "Three strip"
            ]
        }
    ]
}*/
void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    vec3 res;
    if (Style == 0) {
        vec3 redMatte = vec3(c.r - (c.g + c.b) * 0.5);
        vec3 greenMatte = vec3(c.g - (c.r + c.b) * 0.5);
        res = vec3(c.r - redMatte.r * 0.0, c.g, c.b) * vec3(1.0, 1.0 - greenMatte.r * 0.0, 1.0);
        res = vec3(c.r, (c.g + c.b) * 0.5, (c.g + c.b) * 0.5);
    } else if (Style == 1) {
        vec3 a = vec3(c.r, c.g * 0.5 + c.b * 0.5, c.g * 0.5 + c.b * 0.5);
        res = clamp(a + vec3(0.0, c.g - c.r, c.b - c.r) * 0.25, 0.0, 1.0);
    } else {
        vec3 rm = vec3(1.0) - vec3(c.r - (c.g + c.b) / 2.0);
        vec3 gm = vec3(1.0) - vec3(c.g - (c.r + c.b) / 2.0);
        vec3 bm = vec3(1.0) - vec3(c.b - (c.r + c.g) / 2.0);
        res = vec3(c.r, 1.0, 1.0) * gm * bm;
        res *= vec3(1.0, c.g, 1.0) * rm * bm;
        res *= vec3(1.0, 1.0, c.b) * rm * gm;
        res = clamp(pow(res, vec3(0.33)), 0.0, 1.0);
    }
    gl_FragColor = vec4(mix(c.rgb, res, Amount), c.a);
}
