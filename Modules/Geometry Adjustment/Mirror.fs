/*{
    "DESCRIPTION": "Mirror around the center",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Geometry Adjustment"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Horizontal",
            "TYPE": "bool",
            "DEFAULT": true
        },
        {
            "NAME": "Vertical",
            "TYPE": "bool",
            "DEFAULT": false
        }
    ]
}*/
void main() {
    vec2 uv = isf_FragNormCoord;
    if (Horizontal && uv.x > 0.5) uv.x = 1.0 - uv.x;
    if (Vertical && uv.y > 0.5) uv.y = 1.0 - uv.y;
    gl_FragColor = IMG_NORM_PIXEL(inputImage, uv);
}
