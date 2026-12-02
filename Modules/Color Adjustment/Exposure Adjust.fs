/*{
    "DESCRIPTION": "Exposure in EV stops",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Color Adjustment"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "InputEV",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": -10.0,
            "MAX": 10.0
        }
    ]
}*/
void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    gl_FragColor = vec4(c.rgb * pow(2.0, InputEV), c.a);
}
