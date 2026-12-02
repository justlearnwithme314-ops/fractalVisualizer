/*{
    "DESCRIPTION": "Spiral arms",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Generator"
    ],
    "INPUTS": [
        {
            "NAME": "Rotation",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": -1.0,
            "MAX": 1.0
        },
        {
            "NAME": "Count",
            "TYPE": "float",
            "DEFAULT": 2.0,
            "MIN": 1.0,
            "MAX": 32.0
        },
        {
            "NAME": "Width",
            "TYPE": "float",
            "DEFAULT": 0.125,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Softness",
            "TYPE": "float",
            "DEFAULT": 0.25,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Color1",
            "TYPE": "color",
            "DEFAULT": [
                0,
                0,
                0,
                0
            ]
        },
        {
            "NAME": "Color2",
            "TYPE": "color",
            "DEFAULT": [
                1,
                1,
                1,
                1
            ]
        }
    ]
}*/
void main() {
    vec2 p = (isf_FragNormCoord - 0.5) * vec2(RENDERSIZE.x / RENDERSIZE.y, 1.0);
    float a = atan(p.y, p.x) / 6.2831853;
    float r = length(p);
    float v = fract(a * floor(Count) + r * 3.0 + Rotation * TIME);
    float d = abs(v - 0.5) * 2.0;
    float k = smoothstep(Width, Width + Softness * 0.5 + 0.001, d);
    gl_FragColor = mix(Color2, Color1, k);
}
