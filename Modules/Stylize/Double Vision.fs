/*{
    "DESCRIPTION": "Shifted ghost copy",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Stylize"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "H Shift",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": -0.5,
            "MAX": 0.5
        },
        {
            "NAME": "V Shift",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": -0.5,
            "MAX": 0.5
        },
        {
            "NAME": "Shift Mix",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Original Mix",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        }
    ]
}*/
void main() {
    vec4 a = IMG_THIS_PIXEL(inputImage);
    vec4 b = IMG_NORM_PIXEL(inputImage, isf_FragNormCoord + vec2(H_Shift, V_Shift));
    gl_FragColor = clamp(a * Original_Mix + b * Shift_Mix, 0.0, 1.0) * vec4(1.0, 1.0, 1.0, 1.0) + vec4(0.0, 0.0, 0.0, 0.0);
}
