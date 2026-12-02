/*{
    "DESCRIPTION": "Shows where the picture is changing",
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
            "NAME": "Threshold",
            "TYPE": "float",
            "DEFAULT": 0.1,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Gain",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 10.0
        },
        {
            "NAME": "Motion Color",
            "TYPE": "bool",
            "DEFAULT": true
        },
        {
            "NAME": "Display Mode",
            "TYPE": "long",
            "DEFAULT": 0,
            "VALUES": [
                0,
                1,
                2
            ],
            "LABELS": [
                "Motion Only",
                "Motion Over Image",
                "Heat Map"
            ]
        }
    ],
    "PASSES": [
        {
            "TARGET": "heatBuf",
            "PERSISTENT": true,
            "FLOAT": true
        },
        {
            "TARGET": "lastFrame",
            "PERSISTENT": true,
            "FLOAT": true
        },
        {}
    ]
}*/
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

vec3 heat(float t) { return clamp(vec3(1.5 * t, 1.5 * t - 0.5, 3.0 * t - 2.0), 0.0, 1.0) + vec3(0.0, 0.0, 0.3 * (1.0 - t) * step(0.01, t)); }
void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    if (PASSINDEX == 0) {
        vec4 prev = IMG_THIS_PIXEL(lastFrame);
        float m = max(abs(luma(c.rgb) - luma(prev.rgb)) - Threshold * 0.2, 0.0) * Gain * 5.0;
        vec4 acc = IMG_THIS_PIXEL(heatBuf);
        gl_FragColor = vec4(max(acc.r * 0.9, clamp(m, 0.0, 1.0)), 0.0, 0.0, 1.0);
    } else if (PASSINDEX == 1) {
        gl_FragColor = c;
    } else {
        float m = IMG_THIS_PIXEL(heatBuf).r;
        vec3 col = Motion_Color ? heat(m) : vec3(m);
        if (Display_Mode == 0) gl_FragColor = vec4(col, 1.0);
        else if (Display_Mode == 1) gl_FragColor = vec4(mix(c.rgb, col, step(0.02, m)), c.a);
        else gl_FragColor = vec4(heat(max(m, luma(c.rgb) * 0.25)), c.a);
    }
}
