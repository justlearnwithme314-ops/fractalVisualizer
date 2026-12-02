/*{
    "DESCRIPTION": "Real-time GPU raymarched 3D metaballs with smooth SDF blending",
    "ISFVSN": "2",
    "INPUTS": [
        { "NAME": "Count", "TYPE": "float", "DEFAULT": 5.0, "MIN": 2.0, "MAX": 8.0 },
        { "NAME": "Radius", "TYPE": "float", "DEFAULT": 0.34, "MIN": 0.1, "MAX": 0.8 },
        { "NAME": "Smoothness", "TYPE": "float", "DEFAULT": 0.45, "MIN": 0.05, "MAX": 1.0 },
        { "NAME": "Speed", "TYPE": "float", "DEFAULT": 1.0, "MIN": -4.0, "MAX": 4.0 },
        { "NAME": "Orbit", "TYPE": "float", "DEFAULT": 0.7, "MIN": 0.1, "MAX": 1.5 },
        { "NAME": "BaseColor", "LABEL": "Base Color", "TYPE": "color", "DEFAULT": [0.18, 0.52, 0.98, 1.0] },
        { "NAME": "RimColor", "LABEL": "Rim Color", "TYPE": "color", "DEFAULT": [1.0, 0.25, 0.72, 1.0] }
    ]
}*/
float smin(float a, float b, float k) {
    float h = clamp(0.5 + 0.5 * (b - a) / max(0.001, k), 0.0, 1.0);
    return mix(b, a, h) - k * h * (1.0 - h);
}
float mapScene(vec3 p) {
    float t = TIME * Speed;
    int n = int(clamp(Count, 2.0, 8.0));
    float d = 1e6;
    for (int i = 0; i < 8; i++) {
        if (i >= n) break;
        float fi = float(i);
        vec3 center = vec3(
            sin(t * (0.9 + fi * 0.17) + fi * 2.1),
            cos(t * (0.7 + fi * 0.23) + fi * 1.4),
            sin(t * (0.8 + fi * 0.13) + fi * 3.2)
        ) * Orbit;
        float r = Radius * (0.8 + 0.25 * sin(fi * 1.7 + t));
        d = smin(d, length(p - center) - r, Smoothness);
    }
    return d;
}
vec3 calcNormal(vec3 p) {
    vec2 e = vec2(0.002, 0.0);
    return normalize(vec3(
        mapScene(p + e.xyy) - mapScene(p - e.xyy),
        mapScene(p + e.yxy) - mapScene(p - e.yxy),
        mapScene(p + e.yyx) - mapScene(p - e.yyx)
    ));
}
void main() {
    float aspect = RENDERSIZE.x / max(1.0, RENDERSIZE.y);
    vec2 uv = (isf_FragNormCoord - 0.5) * vec2(aspect, 1.0) * 2.0;
    vec3 ro = vec3(0.0, 0.0, 2.6);
    vec3 rd = normalize(vec3(uv, -1.6));
    float t = 0.0;
    bool hit = false;
    for (int i = 0; i < 56; i++) {
        float d = mapScene(ro + rd * t);
        if (d < 0.002) { hit = true; break; }
        t += d;
        if (t > 6.0) break;
    }
    if (!hit) { gl_FragColor = vec4(0.0); return; }
    vec3 p = ro + rd * t;
    vec3 n = calcNormal(p);
    vec3 l1 = normalize(vec3(0.6, 0.8, 0.7));
    vec3 l2 = normalize(vec3(-0.7, -0.4, 0.5));
    float diff1 = max(dot(n, l1), 0.0);
    float diff2 = max(dot(n, l2), 0.0) * 0.5;
    vec3 h = normalize(l1 - rd);
    float spec = pow(max(dot(n, h), 0.0), 32.0);
    float fres = pow(1.0 - max(dot(n, -rd), 0.0), 3.0);
    vec3 col = BaseColor.rgb * (0.18 + diff1 * 0.85) + RimColor.rgb * (fres * 0.9 + diff2 * 0.6) + vec3(1.0) * spec * 0.6;
    gl_FragColor = vec4(clamp(col, 0.0, 1.0), 1.0);
}
