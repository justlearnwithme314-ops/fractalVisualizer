/*{
    "DESCRIPTION": "Animated value noise",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Generator"
    ],
    "INPUTS": [
        {
            "NAME": "Random Seed",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Cell Size",
            "TYPE": "float",
            "DEFAULT": 0.125,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Threshold",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Animated",
            "TYPE": "bool",
            "DEFAULT": true
        },
        {
            "NAME": "Color Mode",
            "TYPE": "long",
            "DEFAULT": 0,
            "VALUES": [
                0,
                1,
                2
            ],
            "LABELS": [
                "RGB",
                "Grayscale",
                "Alpha"
            ]
        },
        {
            "NAME": "Speed",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 10.0
        }
    ]
}*/
float hash12(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.x + p3.y) * p3.z); }
vec2 hash22(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * vec3(0.1031, 0.1030, 0.0973)); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.xx + p3.yz) * p3.zy); }
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash12(i), hash12(i + vec2(1, 0)), u.x), mix(hash12(i + vec2(0, 1)), hash12(i + vec2(1, 1)), u.x), u.y);
}

void main() {
    float cell = max(Cell_Size * Cell_Size * 200.0, 1.0);
    vec2 p = floor(gl_FragCoord.xy / cell);
    float t = Animated ? floor(TIME * Speed * 30.0) : 0.0;
    vec3 n = vec3(hash12(p + Random_Seed * 100.0 + t), hash12(p + 17.3 + Random_Seed * 100.0 + t), hash12(p + 41.7 + Random_Seed * 100.0 + t));
    n = step(Threshold, n) * n;
    if (Color_Mode == 0) gl_FragColor = vec4(n, 1.0);
    else if (Color_Mode == 1) gl_FragColor = vec4(vec3(n.x), 1.0);
    else gl_FragColor = vec4(1.0, 1.0, 1.0, n.x);
}
