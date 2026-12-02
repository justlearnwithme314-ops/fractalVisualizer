/*{
    "DESCRIPTION": "Flashes the image (Strobe Rate 0 = off)",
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
            "NAME": "Strobe Rate",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Speed",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 10.0
        }
    ]
}*/
void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    float on = Strobe_Rate <= 0.0 ? 1.0 : step(0.5, fract(TIME * Speed * Strobe_Rate * 15.0));
    gl_FragColor = vec4(c.rgb * on, c.a);
}
