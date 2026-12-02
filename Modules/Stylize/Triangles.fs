/*{
    "DESCRIPTION": "Triangle mosaic",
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
            "NAME": "Cell_size",
            "TYPE": "float",
            "DEFAULT": 0.125,
            "MIN": 0.005,
            "MAX": 1.0
        },
        {
            "NAME": "Style",
            "TYPE": "long",
            "DEFAULT": 0,
            "VALUES": [
                0,
                1
            ],
            "LABELS": [
                "Squared",
                "Equilateral"
            ]
        }
    ]
}*/
void main() {
    float s = max(4.0, Cell_size * RENDERSIZE.y * 0.5);
    vec2 p = gl_FragCoord.xy / s;
    if (Style == 1) p.x = p.x * 1.1547 + p.y * 0.5774;
    vec2 cell = floor(p);
    vec2 f = fract(p);
    bool upper = f.x + f.y > 1.0;
    vec2 center = cell + (upper ? vec2(0.6667) : vec2(0.3333));
    if (Style == 1) center.x = (center.x - center.y * 0.5774) / 1.1547;
    gl_FragColor = IMG_NORM_PIXEL(inputImage, center * s / RENDERSIZE);
}
