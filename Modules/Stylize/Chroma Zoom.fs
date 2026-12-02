/*{
    "DESCRIPTION": "Zooms each color channel differently",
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
            "NAME": "Master_zoom",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.1,
            "MAX": 4.0
        },
        {
            "NAME": "Red_zoom",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.5,
            "MAX": 2.0
        },
        {
            "NAME": "Green_zoom",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.5,
            "MAX": 2.0
        },
        {
            "NAME": "Blue_zoom",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.5,
            "MAX": 2.0
        },
        {
            "NAME": "Center",
            "TYPE": "point2D",
            "DEFAULT": [
                0.5,
                0.5
            ],
            "MIN": [
                0.0,
                0.0
            ],
            "MAX": [
                1.0,
                1.0
            ]
        }
    ]
}*/
vec4 at(float z) { return IMG_NORM_PIXEL(inputImage, (isf_FragNormCoord - Center) / (Master_zoom * z) + Center); }
void main() {
    gl_FragColor = vec4(at(Red_zoom).r, at(Green_zoom).g, at(Blue_zoom).b, at(1.0).a);
}
