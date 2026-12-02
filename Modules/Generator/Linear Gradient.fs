/*{
    "DESCRIPTION": "Two-color gradient",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Generator"
    ],
    "INPUTS": [
        {
            "NAME": "Offset",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Frequency",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 16.0
        },
        {
            "NAME": "Curve",
            "TYPE": "long",
            "DEFAULT": 0,
            "VALUES": [
                0,
                1,
                2,
                3
            ],
            "LABELS": [
                "Linear",
                "Smooth",
                "Sine",
                "Exponential"
            ]
        },
        {
            "NAME": "Vertical",
            "TYPE": "bool",
            "DEFAULT": false
        },
        {
            "NAME": "StartColor",
            "TYPE": "color",
            "DEFAULT": [
                1.0,
                0.75,
                0.0,
                1.0
            ]
        },
        {
            "NAME": "EndColor",
            "TYPE": "color",
            "DEFAULT": [
                0.0,
                0.25,
                0.75,
                1.0
            ]
        }
    ]
}*/
void main() {
    float x = Vertical ? isf_FragNormCoord.y : isf_FragNormCoord.x;
    float t = fract((x - Offset + 0.5) * Frequency);
    t = 1.0 - abs(t * 2.0 - 1.0);
    if (Curve == 1) t = smoothstep(0.0, 1.0, t);
    else if (Curve == 2) t = 0.5 - 0.5 * cos(t * 3.14159265);
    else if (Curve == 3) t = t * t * t;
    gl_FragColor = mix(StartColor, EndColor, t);
}
