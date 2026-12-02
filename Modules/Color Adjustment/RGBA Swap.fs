/*{
    "DESCRIPTION": "Route any channel into any other",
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
            "NAME": "Red",
            "TYPE": "long",
            "DEFAULT": 0,
            "VALUES": [
                0,
                1,
                2,
                3,
                4,
                5
            ],
            "LABELS": [
                "R",
                "G",
                "B",
                "A",
                "0",
                "1"
            ]
        },
        {
            "NAME": "Green",
            "TYPE": "long",
            "DEFAULT": 1,
            "VALUES": [
                0,
                1,
                2,
                3,
                4,
                5
            ],
            "LABELS": [
                "R",
                "G",
                "B",
                "A",
                "0",
                "1"
            ]
        },
        {
            "NAME": "Blue",
            "TYPE": "long",
            "DEFAULT": 2,
            "VALUES": [
                0,
                1,
                2,
                3,
                4,
                5
            ],
            "LABELS": [
                "R",
                "G",
                "B",
                "A",
                "0",
                "1"
            ]
        },
        {
            "NAME": "Alpha",
            "TYPE": "long",
            "DEFAULT": 3,
            "VALUES": [
                0,
                1,
                2,
                3,
                4,
                5
            ],
            "LABELS": [
                "R",
                "G",
                "B",
                "A",
                "0",
                "1"
            ]
        }
    ]
}*/
float pick(vec4 c, int i) { return i == 0 ? c.r : i == 1 ? c.g : i == 2 ? c.b : i == 3 ? c.a : (i == 4 ? 0.0 : 1.0); }
void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    gl_FragColor = vec4(pick(c, Red), pick(c, Green), pick(c, Blue), pick(c, Alpha));
}
