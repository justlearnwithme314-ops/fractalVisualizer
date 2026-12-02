/*{
    "DESCRIPTION": "Diagonal pixel blocks",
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
            "NAME": "Width",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Angle",
            "TYPE": "float",
            "DEFAULT": 0.125,
            "MIN": 0.0,
            "MAX": 1.0
        }
    ]
}*/
mat2 rot(float a) { float c = cos(a), s = sin(a); return mat2(c, -s, s, c); }

void main() {
    float w = max(1.0, Width * 60.0);
    vec2 p = rot(Angle * 6.2831853) * gl_FragCoord.xy;
    vec2 cell = (floor(p / w) + 0.5) * w;
    vec2 back = rot(-Angle * 6.2831853) * cell;
    gl_FragColor = IMG_NORM_PIXEL(inputImage, back / RENDERSIZE);
}
