/*{
    "DESCRIPTION": "Circular gradient",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Generator"
    ],
    "INPUTS": [
        {
            "NAME": "Radius1",
            "TYPE": "float",
            "DEFAULT": 0.1,
            "MIN": 0.0,
            "MAX": 2.0
        },
        {
            "NAME": "Radius2",
            "TYPE": "float",
            "DEFAULT": 0.25,
            "MIN": 0.0,
            "MAX": 2.0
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
        },
        {
            "NAME": "Location",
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
        }
    ]
}*/
void main() {
    float r = length((isf_FragNormCoord - Location) * vec2(RENDERSIZE.x / RENDERSIZE.y, 1.0));
    float t = clamp((r - Radius1) / max(Radius2 - Radius1, 0.0001), 0.0, 1.0);
    gl_FragColor = mix(StartColor, EndColor, t);
}
