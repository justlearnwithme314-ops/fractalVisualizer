/*{
    "DESCRIPTION": "Posterize brightness, keep hue",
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
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    float l = luma(c.rgb);
    float pl = floor(l * Levels) / (Levels - 1.0);
    gl_FragColor = vec4(clamp(c.rgb * pl / max(l, 0.001), 0.0, 1.0), c.a);
}
