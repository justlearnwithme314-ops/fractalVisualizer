/*{
    "DESCRIPTION": "Two-color threshold look",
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
            "NAME": "Threshold",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Softness",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "BrightColor",
            "TYPE": "color",
            "DEFAULT": [
                1.0,
                1.0,
                1.0,
                1.0
            ]
        },
        {
            "NAME": "DarkColor",
            "TYPE": "color",
            "DEFAULT": [
                0.0,
                0.0,
                0.0,
                1.0
            ]
        }
    ]
}*/
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    float l = luma(c.rgb);
    float t = smoothstep(Threshold - Softness * 0.5 - 0.001, Threshold + Softness * 0.5, l);
    gl_FragColor = mix(DarkColor, BrightColor, t) * vec4(1.0, 1.0, 1.0, c.a);
}
