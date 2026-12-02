/*{
    "DESCRIPTION": "Bright parts leave a trace",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Glitch"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Threshold",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Gain",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 4.0
        },
        {
            "NAME": "Hard Cutoff",
            "TYPE": "bool",
            "DEFAULT": true
        },
        {
            "NAME": "Invert",
            "TYPE": "bool",
            "DEFAULT": false
        }
    ],
    "PASSES": [
        {
            "TARGET": "trace",
            "PERSISTENT": true,
            "FLOAT": true
        },
        {}
    ]
}*/
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    if (PASSINDEX == 0) {
        float l = luma(c.rgb);
        if (Invert) l = 1.0 - l;
        float k = Hard_Cutoff ? step(Threshold, l) : smoothstep(Threshold - 0.1, Threshold + 0.1, l);
        vec4 prev = IMG_THIS_PIXEL(trace) * 0.97;
        gl_FragColor = max(prev, c * k * Gain);
    } else {
        gl_FragColor = max(c, IMG_THIS_PIXEL(trace));
    }
}
