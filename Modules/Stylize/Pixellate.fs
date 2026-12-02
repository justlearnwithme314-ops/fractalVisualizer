/*{
    "DESCRIPTION": "Pixel cells with a shape",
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
            "NAME": "Shape",
            "TYPE": "long",
            "DEFAULT": 0,
            "VALUES": [
                0,
                1,
                2,
                3
            ],
            "LABELS": [
                "Square",
                "Circle",
                "Diamond",
                "Triangle"
            ]
        }
    ]
}*/
void main() {
    float cell = max(2.0, Cell_size * Cell_size * RENDERSIZE.y);
    vec2 c = (floor(gl_FragCoord.xy / cell) + 0.5) * cell;
    vec2 f = (gl_FragCoord.xy - c) / cell * 2.0;
    float inside = 1.0;
    if (Shape == 1) inside = step(length(f), 1.0);
    else if (Shape == 2) inside = step(abs(f.x) + abs(f.y), 1.0);
    else if (Shape == 3) inside = step(abs(f.x), (f.y + 1.0) * 0.5);
    vec4 col = IMG_NORM_PIXEL(inputImage, c / RENDERSIZE);
    gl_FragColor = vec4(col.rgb * inside, col.a * inside + (1.0 - inside) * 0.0);
}
