/*{
    "DESCRIPTION": "CRT phosphor mask",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "v002"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Amount",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Style",
            "TYPE": "long",
            "DEFAULT": 1,
            "VALUES": [
                0,
                1,
                2
            ],
            "LABELS": [
                "Aperture Grille",
                "Staggered",
                "Shadow Mask"
            ]
        }
    ]
}*/
void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    vec2 f = gl_FragCoord.xy;
    float col = mod(f.x, 3.0);
    vec3 mask = vec3(col < 1.0 ? 1.0 : 0.3, (col >= 1.0 && col < 2.0) ? 1.0 : 0.3, col >= 2.0 ? 1.0 : 0.3);
    if (Style == 1 && mod(floor(f.x / 3.0), 2.0) > 0.5 && mod(f.y, 4.0) < 1.0) mask *= 0.4;
    if (Style == 2) { float row = mod(f.y + floor(f.x / 3.0) * 1.5, 3.0); mask *= row < 2.0 ? 1.0 : 0.5; }
    if (Style == 0 && mod(f.y, 3.0) < 1.0) mask *= 0.85;
    gl_FragColor = vec4(c.rgb * mix(vec3(1.0), mask * 1.4, Amount), c.a);
}
