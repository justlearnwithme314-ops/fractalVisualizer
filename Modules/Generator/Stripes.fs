/*{
    "DESCRIPTION": "Stripes",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Generator"
    ],
    "INPUTS": [
        {
            "NAME": "Width",
            "TYPE": "float",
            "DEFAULT": 0.25,
            "MIN": 0.001,
            "MAX": 1.0
        },
        {
            "NAME": "Offset",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Vertical",
            "TYPE": "bool",
            "DEFAULT": false
        },
        {
            "NAME": "Color1",
            "TYPE": "color",
            "DEFAULT": [
                1,
                1,
                1,
                1
            ]
        },
        {
            "NAME": "Color2",
            "TYPE": "color",
            "DEFAULT": [
                0,
                0,
                0,
                1
            ]
        }
    ]
}*/
void main() {
    float x = Vertical ? isf_FragNormCoord.y : isf_FragNormCoord.x;
    gl_FragColor = mod(floor(x / Width + Offset * 2.0), 2.0) < 0.5 ? Color1 : Color2;
}
