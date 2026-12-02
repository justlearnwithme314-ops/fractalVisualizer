/*{
    "DESCRIPTION": "Random colored lines",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Generator"
    ],
    "INPUTS": [
        {
            "NAME": "Line Count",
            "TYPE": "float",
            "DEFAULT": 15.0,
            "MIN": 1.0,
            "MAX": 100.0
        },
        {
            "NAME": "Max Line Width",
            "TYPE": "float",
            "DEFAULT": 0.025,
            "MIN": 0.0,
            "MAX": 0.25
        },
        {
            "NAME": "Random Seed",
            "TYPE": "float",
            "DEFAULT": 0.25,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Wobble Amount",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Hue Range",
            "TYPE": "float",
            "DEFAULT": 0.2,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Saturation",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Randomize Brightness",
            "TYPE": "bool",
            "DEFAULT": true
        },
        {
            "NAME": "Randomize Width",
            "TYPE": "bool",
            "DEFAULT": false
        },
        {
            "NAME": "Randomize Points",
            "TYPE": "bool",
            "DEFAULT": false
        },
        {
            "NAME": "Randomize Alpha",
            "TYPE": "bool",
            "DEFAULT": false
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

float segDist(vec2 p, vec2 a, vec2 b) { vec2 pa = p - a, ba = b - a; return length(pa - ba * clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0)); }
void main() {
    vec2 uv = isf_FragNormCoord * vec2(RENDERSIZE.x / RENDERSIZE.y, 1.0);
    float aspect = RENDERSIZE.x / RENDERSIZE.y;
    vec4 col = vec4(0.0);
    float t = TIME * Speed;
    for (int i = 0; i < 100; i++) {
        if (float(i) >= Line_Count) break;
        float s = float(i) + Random_Seed * 100.0;
        vec2 a = vec2(hash12(vec2(s, 1.0)) * aspect, hash12(vec2(s, 2.0)));
        vec2 b = vec2(hash12(vec2(s, 3.0)) * aspect, hash12(vec2(s, 4.0)));
        if (Randomize_Points) { a += (hash22(vec2(s, floor(t))) - 0.5) * 0.3; b += (hash22(vec2(s + 9.0, floor(t))) - 0.5) * 0.3; }
        vec2 wob = vec2(sin(t * 2.0 + s), cos(t * 1.7 + s)) * Wobble_Amount * 0.1;
        float w = Max_Line_Width * (Randomize_Width ? hash12(vec2(s, 5.0)) : 1.0);
        float d = segDist(uv, a + wob, b - wob);
        float line = 1.0 - smoothstep(w * 0.5, w * 0.5 + 0.002, d);
        float v = Randomize_Brightness ? mix(0.3, 1.0, hash12(vec2(s, 6.0))) : 1.0;
        float al = Randomize_Alpha ? hash12(vec2(s, 7.0)) : 1.0;
        vec3 c = hsv2rgb(vec3(fract(hash12(vec2(s, 8.0)) * Hue_Range), Saturation, v));
        col = mix(col, vec4(c, 1.0), line * al);
    }
    gl_FragColor = col;
}
