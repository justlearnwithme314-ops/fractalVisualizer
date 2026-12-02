/*{
    "DESCRIPTION": "Feedback trails. Strength = trail length, Speed = zoom (Z/X on) or sideways drift (Z/X off) per frame",
    "ISFVSN": "2",
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Strength",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 0.99
        },
        {
            "NAME": "Blur",
            "TYPE": "bool",
            "DEFAULT": true
        },
        {
            "NAME": "Blur Radius",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Speed",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": -1.0,
            "MAX": 1.0
        },
        {
            "NAME": "Z/X",
            "TYPE": "bool",
            "DEFAULT": true
        }
    ],
    "PASSES": [
        {
            "TARGET": "trails",
            "PERSISTENT": true,
            "FLOAT": true
        },
        {}
    ]
}*/
void main() {
    vec2 uv = isf_FragNormCoord;
    if (PASSINDEX == 0) {
        vec2 q = uv;
        float s = Speed * 0.02;
        if (Z_X) q = (q - 0.5) / (1.0 + s) + 0.5;
        else q.x -= s;
        vec4 prev;
        if (Blur) {
            vec2 px = Blur_Radius * 3.0 / RENDERSIZE;
            prev = 0.25 * (IMG_NORM_PIXEL(trails, q + vec2(px.x, 0.0)) + IMG_NORM_PIXEL(trails, q - vec2(px.x, 0.0)) +
                           IMG_NORM_PIXEL(trails, q + vec2(0.0, px.y)) + IMG_NORM_PIXEL(trails, q - vec2(0.0, px.y)));
        } else {
            prev = IMG_NORM_PIXEL(trails, q);
        }
        vec4 cur = IMG_THIS_PIXEL(inputImage);
        gl_FragColor = max(cur, prev * Strength);
    } else {
        gl_FragColor = IMG_THIS_PIXEL(trails);
    }
}
