/*{
    "DESCRIPTION": "Procedural GPU noise generator (Value, Perlin, Simplex, Voronoi, Ridged FBM)",
    "ISFVSN": "2",
    "INPUTS": [
        { "NAME": "Type", "TYPE": "long", "DEFAULT": 1, "VALUES": [0,1,2,3,4], "LABELS": ["Value FBM","Gradient/Perlin","Voronoi Cells","Worley Edges","Ridged FBM"] },
        { "NAME": "Scale", "TYPE": "float", "DEFAULT": 4.0, "MIN": 0.5, "MAX": 32.0 },
        { "NAME": "Octaves", "TYPE": "float", "DEFAULT": 4.0, "MIN": 1.0, "MAX": 7.0 },
        { "NAME": "Roughness", "TYPE": "float", "DEFAULT": 0.5, "MIN": 0.1, "MAX": 0.9 },
        { "NAME": "Speed", "TYPE": "float", "DEFAULT": 0.5, "MIN": -4.0, "MAX": 4.0 },
        { "NAME": "Warp", "TYPE": "float", "DEFAULT": 0.25, "MIN": 0.0, "MAX": 2.0 },
        { "NAME": "Contrast", "TYPE": "float", "DEFAULT": 1.2, "MIN": 0.2, "MAX": 4.0 },
        { "NAME": "ColorA", "LABEL": "Color A", "TYPE": "color", "DEFAULT": [0.05, 0.06, 0.14, 1.0] },
        { "NAME": "ColorB", "LABEL": "Color B", "TYPE": "color", "DEFAULT": [0.25, 0.85, 1.0, 1.0] }
    ]
}*/
vec2 hash22(vec2 p) {
    p = vec2(dot(p, vec2(127.1, 311.7)), dot(p, vec2(269.5, 183.3)));
    return fract(sin(p) * 43758.5453123);
}
float hash21(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p), u = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash21(i), hash21(i + vec2(1,0)), u.x),
               mix(hash21(i + vec2(0,1)), hash21(i + vec2(1,1)), u.x), u.y);
}
float gnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p), u = f * f * (3.0 - 2.0 * f);
    float n00 = dot(hash22(i) * 2.0 - 1.0, f);
    float n10 = dot(hash22(i + vec2(1,0)) * 2.0 - 1.0, f - vec2(1,0));
    float n01 = dot(hash22(i + vec2(0,1)) * 2.0 - 1.0, f - vec2(0,1));
    float n11 = dot(hash22(i + vec2(1,1)) * 2.0 - 1.0, f - vec2(1,1));
    return 0.5 + 0.7 * mix(mix(n00, n10, u.x), mix(n01, n11, u.x), u.y);
}
vec2 voronoi(vec2 x, float tm) {
    vec2 n = floor(x), f = fract(x);
    float d1 = 8.0, d2 = 8.0;
    for (int j = -1; j <= 1; j++) {
        for (int i = -1; i <= 1; i++) {
            vec2 g = vec2(float(i), float(j));
            vec2 o = 0.5 + 0.45 * sin(tm + 6.2831 * hash22(n + g));
            float d = length(g - f + o);
            if (d < d1) { d2 = d1; d1 = d; }
            else if (d < d2) d2 = d;
        }
    }
    return vec2(d1, d2 - d1);
}
void main() {
    vec2 uv = (isf_FragNormCoord - 0.5) * vec2(RENDERSIZE.x / max(1.0, RENDERSIZE.y), 1.0) * Scale;
    float tm = TIME * Speed;
    if (Warp > 0.001) uv += Warp * vec2(vnoise(uv + tm * 0.4), vnoise(uv + vec2(5.2, 1.3) - tm * 0.35));
    float val = 0.0;
    if (Type == 2 || Type == 3) {
        vec2 v = voronoi(uv, tm);
        val = (Type == 2) ? (1.0 - v.x) : smoothstep(0.0, 0.25, v.y);
    } else {
        float amp = 0.5, freq = 1.0, norm = 0.0;
        int oct = int(clamp(Octaves, 1.0, 7.0));
        for (int i = 0; i < oct; i++) {
            vec2 q = uv * freq + vec2(tm * 0.3, -tm * 0.2) * (1.0 + float(i) * 0.2);
            float n = (Type == 0) ? vnoise(q) : gnoise(q);
            if (Type == 4) n = 1.0 - abs(n * 2.0 - 1.0);
            val += amp * n;
            norm += amp;
            amp *= Roughness;
            freq *= 2.02;
        }
        val /= max(1e-4, norm);
    }
    val = clamp((val - 0.5) * Contrast + 0.5, 0.0, 1.0);
    gl_FragColor = mix(ColorA, ColorB, val);
}
