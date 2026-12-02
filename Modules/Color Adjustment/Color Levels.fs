/*{
    "DESCRIPTION": "Levels (min / mid / max) plus a color offset for six brightness bands (0.5 = no change)",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Color Adjustment"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Minimum Point",
            "TYPE": "float",
            "DEFAULT": 0.2,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Mid Point",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Maximum Point",
            "TYPE": "float",
            "DEFAULT": 0.8,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Offset1",
            "TYPE": "color",
            "DEFAULT": [
                0.5,
                0.5,
                0.5,
                0.5
            ]
        },
        {
            "NAME": "Offset2",
            "TYPE": "color",
            "DEFAULT": [
                0.5,
                0.5,
                0.5,
                0.5
            ]
        },
        {
            "NAME": "Offset3",
            "TYPE": "color",
            "DEFAULT": [
                0.5,
                0.5,
                0.5,
                0.5
            ]
        },
        {
            "NAME": "Offset4",
            "TYPE": "color",
            "DEFAULT": [
                0.5,
                0.5,
                0.5,
                0.5
            ]
        },
        {
            "NAME": "Offset5",
            "TYPE": "color",
            "DEFAULT": [
                0.5,
                0.5,
                0.5,
                0.5
            ]
        },
        {
            "NAME": "Offset6",
            "TYPE": "color",
            "DEFAULT": [
                0.5,
                0.5,
                0.5,
                0.5
            ]
        },
        {
            "NAME": "Levels Mode",
            "TYPE": "bool",
            "DEFAULT": false
        }
    ]
}*/
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

vec4 bandOffset(float l) {
    float b = clamp(l, 0.0, 0.9999) * 5.0;
    int i = int(floor(b));
    float f = fract(b);
    vec4 o[6];
    o[0] = Offset1; o[1] = Offset2; o[2] = Offset3; o[3] = Offset4; o[4] = Offset5; o[5] = Offset6;
    return mix(o[i], o[min(i + 1, 5)], f) - 0.5;
}
void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    float gamma = log(0.5) / log(clamp((Mid_Point - Minimum_Point) / max(Maximum_Point - Minimum_Point, 0.01), 0.01, 0.99));
    vec3 v;
    if (Levels_Mode) {
        v = pow(clamp((c.rgb - Minimum_Point) / max(Maximum_Point - Minimum_Point, 0.01), 0.0, 1.0), vec3(gamma));
    } else {
        float l = luma(c.rgb);
        float nl = pow(clamp((l - Minimum_Point) / max(Maximum_Point - Minimum_Point, 0.01), 0.0, 1.0), gamma);
        v = c.rgb * (nl / max(l, 0.0001));
    }
    vec4 off = bandOffset(luma(v));
    gl_FragColor = vec4(clamp(v + off.rgb, 0.0, 1.0), clamp(c.a + off.a, 0.0, 1.0));
}
