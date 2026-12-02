/*{
    "DESCRIPTION": "Alternate lines are mirrored",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Distortion Effect"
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
    if (Horizontal && mod(floor(gl_FragCoord.y), 2.0) > 0.5) uv.x = 1.0 - uv.x;
    if (Vertical && mod(floor(gl_FragCoord.x), 2.0) > 0.5) uv.y = 1.0 - uv.y;
    gl_FragColor = IMG_NORM_PIXEL(inputImage, uv);
}
