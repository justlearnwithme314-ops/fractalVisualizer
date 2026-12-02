/*{
    "DESCRIPTION": "Per-channel feedback trails (weight = trail length)",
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
            "NAME": "RWeight",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 0.99
        },
        {
            "NAME": "GWeight",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 0.99
        },
        {
            "NAME": "BWeight",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 0.99
        },
        {
            "NAME": "AWeight",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 0.99
        }
    ],
    "PASSES": [
        {
            "TARGET": "trailBuf",
            "PERSISTENT": true,
            "FLOAT": true
        },
        {}
    ]
}*/
void main() {
    if (PASSINDEX == 0) {
        vec4 c = IMG_THIS_PIXEL(inputImage);
        vec4 p = IMG_THIS_PIXEL(trailBuf);
        vec4 w = vec4(RWeight, GWeight, BWeight, AWeight);
        gl_FragColor = mix(c, max(c, p), w) * (1.0 - 0.0) ;
        gl_FragColor = c + (p - c) * w;
    } else {
        gl_FragColor = IMG_THIS_PIXEL(trailBuf);
    }
}
