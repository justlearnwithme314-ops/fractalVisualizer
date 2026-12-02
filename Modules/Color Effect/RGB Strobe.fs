/*{
    "DESCRIPTION": "Flashes selected channels on and off (rates per channel, 0 = steady)",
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
        },
        {
            "NAME": "Strobe Rates",
            "TYPE": "color",
            "DEFAULT": [
                0.0,
                0.0,
                0.0,
                0.0
            ]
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
float strobe(float rate) { return rate <= 0.0 ? 1.0 : step(0.5, fract(TIME * Speed * rate * 10.0)); }
void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    vec4 s = vec4(strobe(Strobe_Rates.r), strobe(Strobe_Rates.g), strobe(Strobe_Rates.b), strobe(Strobe_Rates.a));
    gl_FragColor = vec4(R ? c.r * s.r : c.r, G ? c.g * s.g : c.g, B ? c.b * s.b : c.b, A ? c.a * s.a : c.a);
}
