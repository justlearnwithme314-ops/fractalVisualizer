/*{
    "DESCRIPTION": "Random scaled copies of the image",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Glitch"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "RandomSeed",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Repetitions",
            "TYPE": "float",
            "DEFAULT": 5.0,
            "MIN": 1.0,
            "MAX": 32.0
        },
        {
            "NAME": "RandomizeOpacity",
            "TYPE": "bool",
            "DEFAULT": false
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
    vec2 uv = isf_FragNormCoord;
    vec4 acc = vec4(0.0);
    for (int i = 0; i < 32; i++) {
        if (float(i) >= Repetitions) break;
        vec2 s = vec2(RandomSeed * 50.0 + float(i), 1.0);
        vec2 center = hash22(s);
        float size = mix(0.15, 0.6, hash12(s + 3.0));
        vec2 q = (uv - center) / size + 0.5;
        if (all(greaterThanEqual(q, vec2(0.0))) && all(lessThanEqual(q, vec2(1.0)))) {
            vec4 c = IMG_NORM_PIXEL(inputImage, q);
            float op = RandomizeOpacity ? hash12(s + 9.0) : 1.0;
            acc = mix(acc, c, c.a * op);
        }
    }
    gl_FragColor = acc;
}
