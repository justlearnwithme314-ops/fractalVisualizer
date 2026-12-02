/*{
    "DESCRIPTION": "Copies that shrink/fade from a start to an end placement",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Geometry Adjustment"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "StartSize",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 2.0
        },
        {
            "NAME": "StartOpacity",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "StartCenter",
            "TYPE": "point2D",
            "DEFAULT": [
                0.0,
                0.0
            ],
            "MIN": [
                -1.0,
                -1.0
            ],
            "MAX": [
                1.0,
                1.0
            ]
        },
        {
            "NAME": "StartPadding",
            "TYPE": "float",
            "DEFAULT": 0.25,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "EndSize",
            "TYPE": "float",
            "DEFAULT": 0.25,
            "MIN": 0.0,
            "MAX": 2.0
        },
        {
            "NAME": "EndOpacity",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "EndCenter",
            "TYPE": "point2D",
            "DEFAULT": [
                0.0,
                0.0
            ],
            "MIN": [
                -1.0,
                -1.0
            ],
            "MAX": [
                1.0,
                1.0
            ]
        },
        {
            "NAME": "EndPadding",
            "TYPE": "float",
            "DEFAULT": 0.1,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Repetitions",
            "TYPE": "float",
            "DEFAULT": 5.0,
            "MIN": 1.0,
            "MAX": 32.0
        },
        {
            "NAME": "Mode",
            "TYPE": "long",
            "DEFAULT": 0,
            "VALUES": [
                0,
                1
            ],
            "LABELS": [
                "Relative",
                "Absolute"
            ]
        }
    ]
}*/
void main() {
    vec2 uv = isf_FragNormCoord;
    int n = int(Repetitions);
    vec4 acc = vec4(0.0);
    for (int i = 31; i >= 0; i--) {
        if (i >= n) continue;
        float t = n > 1 ? float(i) / float(n - 1) : 0.0;
        float size = mix(StartSize, EndSize, t);
        vec2 center = 0.5 + mix(StartCenter, EndCenter, t) * 0.5;
        if (Mode == 0) center.x += (t - 0.5) * (1.0 - mix(StartPadding, EndPadding, t));
        float op = mix(StartOpacity, EndOpacity, t);
        vec2 q = (uv - center) / max(size, 0.001) + 0.5;
        if (all(greaterThanEqual(q, vec2(0.0))) && all(lessThanEqual(q, vec2(1.0)))) {
            vec4 c = IMG_NORM_PIXEL(inputImage, q) * vec4(1.0, 1.0, 1.0, op);
            acc = mix(acc, c, c.a);
        }
    }
    gl_FragColor = acc;
}
