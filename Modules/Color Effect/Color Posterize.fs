/*{
    "DESCRIPTION": "Posterize each channel",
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
            "NAME": "Levels",
            "TYPE": "float",
            "DEFAULT": 30.0,
            "MIN": 2.0,
            "MAX": 64.0
        }
    ]
}*/
void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    gl_FragColor = vec4(floor(c.rgb * Levels) / (Levels - 1.0), c.a);
}
