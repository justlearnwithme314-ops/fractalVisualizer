/*{
    "DESCRIPTION": "TV interlace lines",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Film"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Line Size",
            "TYPE": "float",
            "DEFAULT": 4.0,
            "MIN": 1.0,
            "MAX": 50.0
        }
    ]
}*/
void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    float line = mod(floor(gl_FragCoord.y / Line_Size) + float(FRAMEINDEX), 2.0);
    gl_FragColor = vec4(c.rgb * (0.55 + 0.45 * line), c.a);
}
