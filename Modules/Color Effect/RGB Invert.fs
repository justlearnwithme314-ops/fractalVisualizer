/*{
    "DESCRIPTION": "Invert selected channels",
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
            "NAME": "R",
            "TYPE": "bool",
            "DEFAULT": true
        },
        {
            "NAME": "G",
            "TYPE": "bool",
            "DEFAULT": true
        },
        {
            "NAME": "B",
            "TYPE": "bool",
            "DEFAULT": true
        },
        {
            "NAME": "A",
            "TYPE": "bool",
            "DEFAULT": false
        }
    ]
}*/
void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    gl_FragColor = vec4(R ? 1.0 - c.r : c.r, G ? 1.0 - c.g : c.g, B ? 1.0 - c.b : c.b, A ? 1.0 - c.a : c.a);
}
