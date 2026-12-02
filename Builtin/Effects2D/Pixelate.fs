/*{
    "DESCRIPTION": "Big pixels (Amount 0 = off)",
    "ISFVSN": "2",
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Amount",
            "TYPE": "float",
            "DEFAULT": 0.15,
            "MIN": 0.0,
            "MAX": 1.0
        }
    ]
}*/
void main() {
    float size = max(1.0, 1.0 + Amount * Amount * RENDERSIZE.y * 0.5);
    vec2 cell = (floor(gl_FragCoord.xy / size) + 0.5) * size;
    gl_FragColor = IMG_NORM_PIXEL(inputImage, cell / RENDERSIZE);
}
