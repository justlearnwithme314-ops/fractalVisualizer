/*{
    "DESCRIPTION": "Three-color gradient map",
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
            "NAME": "DarkColor",
            "TYPE": "color",
            "DEFAULT": [
                0.0,
                0.164,
                1.0,
                1.0
            ]
        },
        {
            "NAME": "MidColor",
            "TYPE": "color",
            "DEFAULT": [
                0.0,
                1.0,
                0.0,
                1.0
            ]
        },
        {
            "NAME": "BrightColor",
            "TYPE": "color",
            "DEFAULT": [
                1.0,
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
    vec4 col = l < 0.5 ? mix(DarkColor, MidColor, l * 2.0) : mix(MidColor, BrightColor, l * 2.0 - 1.0);
    gl_FragColor = col * vec4(1.0, 1.0, 1.0, c.a);
}
