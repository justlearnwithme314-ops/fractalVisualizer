/*{
    "DESCRIPTION": "Frame-blending motion blur",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Blur"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "BlurAmount",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 0.99
        }
    ],
    "PASSES": [
        {
            "TARGET": "accum",
            "PERSISTENT": true,
            "FLOAT": true
        },
        {}
    ]
}*/
void main() {
    if (PASSINDEX == 0) {
        gl_FragColor = mix(IMG_THIS_PIXEL(inputImage), IMG_THIS_PIXEL(accum), BlurAmount);
    } else {
        gl_FragColor = IMG_THIS_PIXEL(accum);
    }
}
