/*{
    "DESCRIPTION": "Maps brightness onto a dark-to-bright color ramp",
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
            "NAME": "BrightColor",
            "TYPE": "color",
            "DEFAULT": [
                1.0,
                0.9,
                0.8,
                1.0
            ]
        },
        {
            "NAME": "DarkColor",
            "TYPE": "color",
            "DEFAULT": [
                0.3,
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
    gl_FragColor = mix(DarkColor, BrightColor, luma(c.rgb)) * vec4(1.0, 1.0, 1.0, c.a);
}
