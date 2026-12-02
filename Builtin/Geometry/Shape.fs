/*{
    "DESCRIPTION": "Procedural anti-aliased SDF shape generator",
    "ISFVSN": "2",
    "INPUTS": [
        { "NAME": "Shape", "TYPE": "long", "DEFAULT": 0, "VALUES": [0,1,2,3,4,5,6,7,8], "LABELS": ["Circle","Rounded Box","Polygon","Star","Ring","Cross","Triangle","Heart","Hexagon"] },
        { "NAME": "Size", "TYPE": "float", "DEFAULT": 0.42, "MIN": 0.02, "MAX": 1.2 },
        { "NAME": "Sides", "TYPE": "float", "DEFAULT": 5.0, "MIN": 3.0, "MAX": 12.0 },
        { "NAME": "Roundness", "TYPE": "float", "DEFAULT": 0.15, "MIN": 0.0, "MAX": 0.5 },
        { "NAME": "Rotation", "TYPE": "float", "DEFAULT": 0.0, "MIN": 0.0, "MAX": 1.0 },
        { "NAME": "Stroke", "TYPE": "float", "DEFAULT": 0.04, "MIN": 0.002, "MAX": 0.3 },
        { "NAME": "Fill", "TYPE": "bool", "DEFAULT": true },
        { "NAME": "Softness", "TYPE": "float", "DEFAULT": 0.01, "MIN": 0.001, "MAX": 0.2 },
        { "NAME": "Glow", "TYPE": "float", "DEFAULT": 0.25, "MIN": 0.0, "MAX": 2.0 },
        { "NAME": "Color", "TYPE": "color", "DEFAULT": [0.25, 0.85, 1.0, 1.0] },
        { "NAME": "BGColor", "LABEL": "BG Color", "TYPE": "color", "DEFAULT": [0.0, 0.0, 0.0, 0.0] }
    ]
}*/
float sdBox(vec2 p, vec2 b, float r) {
    vec2 q = abs(p) - b + r;
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
}
float sdNgon(vec2 p, float r, float n) {
    float an = 3.14159265 / n;
    float a = mod(atan(p.y, p.x) + an, 2.0 * an) - an;
    return length(p) * cos(a) - r * cos(an);
}
float sdStar(vec2 p, float r, float n, float m) {
    float an = 3.14159265 / n;
    float en = 3.14159265 / m;
    vec2 acs = vec2(cos(an), sin(an));
    vec2 ecs = vec2(cos(en), sin(en));
    float bn = mod(atan(p.x, p.y), 2.0 * an) - an;
    p = length(p) * vec2(cos(bn), abs(sin(bn)));
    p -= r * acs;
    p += ecs * clamp(-dot(p, ecs), 0.0, r * acs.y / ecs.y);
    return length(p) * sign(p.x);
}
float sdHeart(vec2 p) {
    p.x = abs(p.x);
    if (p.y + p.x > 1.0) return sqrt(dot(p - vec2(0.25, 0.75), p - vec2(0.25, 0.75))) - sqrt(2.0) / 4.0;
    return sqrt(min(dot(p - vec2(0.0, 1.0), p - vec2(0.0, 1.0)), dot(p - 0.5 * max(p.x + p.y, 0.0), p - 0.5 * max(p.x + p.y, 0.0)))) * sign(p.x - p.y);
}
void main() {
    float aspect = RENDERSIZE.x / max(1.0, RENDERSIZE.y);
    vec2 p = (isf_FragNormCoord - 0.5) * vec2(aspect, 1.0) * 2.0;
    float a = Rotation * 6.2831853;
    p = mat2(cos(a), -sin(a), sin(a), cos(a)) * p;
    float d = 1.0;
    float sz = Size;
    if (Shape == 0) d = length(p) - sz;
    else if (Shape == 1) d = sdBox(p, vec2(sz), Roundness * sz);
    else if (Shape == 2) d = sdNgon(p, sz, floor(Sides + 0.5));
    else if (Shape == 3) d = sdStar(p, sz, floor(Sides + 0.5), 2.5);
    else if (Shape == 4) d = abs(length(p) - sz) - Stroke;
    else if (Shape == 5) d = min(sdBox(p, vec2(sz, sz * 0.28), Roundness * sz * 0.3), sdBox(p, vec2(sz * 0.28, sz), Roundness * sz * 0.3));
    else if (Shape == 6) d = sdNgon(p, sz, 3.0);
    else if (Shape == 7) d = sdHeart((p / max(0.05, sz)) * 0.8 + vec2(0.0, 0.5)) * sz;
    else d = sdNgon(p, sz, 6.0);

    float aa = max(Softness, 1.5 / max(1.0, RENDERSIZE.y));
    float mask = Fill ? (1.0 - smoothstep(-aa, aa, d)) : (1.0 - smoothstep(Stroke - aa, Stroke + aa, abs(d)));
    float glow = Glow * exp(-max(0.0, d) * 10.0) * 0.6;
    vec4 res = mix(BGColor, Color, clamp(mask, 0.0, 1.0));
    res.rgb += Color.rgb * glow * (1.0 - mask);
    res.a = max(res.a, clamp(glow, 0.0, 1.0) * Color.a);
    gl_FragColor = res;
}
