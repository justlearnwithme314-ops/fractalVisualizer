/*{
    "DESCRIPTION": "Light rays streaming from a point",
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
            "NAME": "LightDirDOTview",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "LightPositionOnScreen",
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
        },
        {
            "NAME": "Quality",
            "TYPE": "long",
            "DEFAULT": 1,
            "VALUES": [
                0,
                1,
                2
            ],
            "LABELS": [
                "Low",
                "Mid",
                "High"
            ]
        }
    ]
}*/
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

void main() {
    vec2 uv = isf_FragNormCoord;
    int n = Quality == 0 ? 24 : (Quality == 1 ? 48 : 96);
    vec2 delta = (uv - LightPositionOnScreen) / float(n) * 0.9;
    vec2 q = uv;
    float decay = 1.0, illum = 0.0;
    vec3 acc = vec3(0.0);
    for (int i = 0; i < 96; i++) {
        if (i >= n) break;
        q -= delta;
        vec3 s = IMG_NORM_PIXEL(inputImage, q).rgb;
        acc += max(s - 0.4, 0.0) * decay;
        decay *= 0.97;
    }
    vec4 c = IMG_THIS_PIXEL(inputImage);
    gl_FragColor = vec4(clamp(c.rgb + acc / float(n) * 6.0 * LightDirDOTview, 0.0, 1.0), c.a);
}
