/*{
    "DESCRIPTION": "Tints the image with one color",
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
            "NAME": "Intensity",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Color",
            "TYPE": "color",
            "DEFAULT": [
                0.6,
                0.45,
                0.3,
                1.0
            ]
        }
    ]
}*/
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    vec3 mono = luma(c.rgb) * Color.rgb * 1.6;
    gl_FragColor = vec4(mix(c.rgb, clamp(mono, 0.0, 1.0), Intensity), c.a);
}
