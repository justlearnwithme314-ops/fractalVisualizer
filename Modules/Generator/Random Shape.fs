/*{
    "DESCRIPTION": "Random polygon",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Generator"
    ],
    "INPUTS": [
        {
            "NAME": "Point Count",
            "TYPE": "float",
            "DEFAULT": 5.0,
            "MIN": 3.0,
            "MAX": 32.0
        },
        {
            "NAME": "Random Seed",
            "TYPE": "float",
            "DEFAULT": 0.125,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Saturation",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Random Shades",
            "TYPE": "bool",
            "DEFAULT": true
        },
        {
            "NAME": "Random Alpha",
            "TYPE": "bool",
            "DEFAULT": false
        },
        {
            "NAME": "Triangle Shapes",
            "TYPE": "bool",
            "DEFAULT": false
        }
    ]
}*/
vec3 rgb2hsv(vec3 c) {
    vec4 K = vec4(0.0, -1.0 / 3.0, 2.0 / 3.0, -1.0);
    vec4 p = mix(vec4(c.bg, K.wz), vec4(c.gb, K.xy), step(c.b, c.g));
    vec4 q = mix(vec4(p.xyw, c.r), vec4(c.r, p.yzx), step(p.x, c.r));
    float d = q.x - min(q.w, q.y);
    return vec3(abs(q.z + (q.w - q.y) / (6.0 * d + 1e-10)), d / (q.x + 1e-10), q.x);
}
vec3 hsv2rgb(vec3 c) {
    vec3 p = abs(fract(c.xxx + vec3(1.0, 2.0 / 3.0, 1.0 / 3.0)) * 6.0 - 3.0);
    return c.z * mix(vec3(1.0), clamp(p - 1.0, 0.0, 1.0), c.y);
}

float hash12(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.x + p3.y) * p3.z); }
vec2 hash22(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * vec3(0.1031, 0.1030, 0.0973)); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.xx + p3.yz) * p3.zy); }
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash12(i), hash12(i + vec2(1, 0)), u.x), mix(hash12(i + vec2(0, 1)), hash12(i + vec2(1, 1)), u.x), u.y);
}

void main() {
    vec2 p = (isf_FragNormCoord - 0.5) * vec2(RENDERSIZE.x / RENDERSIZE.y, 1.0);
    int n = int(Point_Count);
    float a = atan(p.y, p.x);
    float seg = 6.2831853 / float(n);
    int i = int(floor((a + 3.14159265) / seg));
    float f = fract((a + 3.14159265) / seg);
    float s = Random_Seed * 100.0;
    float r0 = mix(0.15, 0.45, hash12(vec2(s, float(i))));
    float r1 = mix(0.15, 0.45, hash12(vec2(s, float((i + 1) % n))));
    float r = Triangle_Shapes ? mix(r0, r1, f) * (1.0 - 0.5 * abs(f - 0.5)) : mix(r0, r1, f);
    float inside = 1.0 - smoothstep(r - 0.003, r + 0.003, length(p));
    float shade = Random_Shades ? mix(0.4, 1.0, hash12(vec2(s, float(i) + 50.0))) : 1.0;
    float al = Random_Alpha ? mix(0.3, 1.0, hash12(vec2(s, 99.0))) : 1.0;
    vec3 col = hsv2rgb(vec3(hash12(vec2(s, 7.0)), Saturation, shade));
    gl_FragColor = vec4(col, inside * al);
}
