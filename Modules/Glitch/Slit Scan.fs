/*{
    "DESCRIPTION": "Each line shows a different moment in time",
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
            "NAME": "Spacing",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 1.0,
            "MAX": 20.0
        },
        {
            "NAME": "Line_width",
            "TYPE": "float",
            "DEFAULT": 0.33,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Angle",
            "TYPE": "float",
            "DEFAULT": 0.25,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Shift",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        }
    ],
    "PASSES": [
        {
            "TARGET": "scan",
            "PERSISTENT": true,
            "FLOAT": false
        },
        {}
    ]
}*/
mat2 rot(float a) { float c = cos(a), s = sin(a); return mat2(c, -s, s, c); }

void main() {
    vec2 uv = isf_FragNormCoord;
    if (PASSINDEX == 0) {
        // Scroll the buffer by Spacing pixels and paint the newest slit
        vec2 dir = rot(Angle * 6.2831853) * vec2(1.0, 0.0);
        vec2 px = dir * Spacing / RENDERSIZE;
        vec2 rel = uv - vec2(Shift);
        float along = dot(rel, dir);
        if (abs(along) < Line_width * 0.01 + Spacing / RENDERSIZE.x) gl_FragColor = IMG_THIS_PIXEL(inputImage);
        else gl_FragColor = IMG_NORM_PIXEL(scan, uv - px * sign(along));
    } else {
        gl_FragColor = IMG_THIS_PIXEL(scan);
    }
}
