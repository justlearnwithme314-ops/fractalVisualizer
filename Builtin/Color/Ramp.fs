/*{
    "DESCRIPTION": "Procedural multi-mode color gradient generator",
    "ISFVSN": "2",
    "INPUTS": [
        { "NAME": "Type", "TYPE": "long", "DEFAULT": 0, "VALUES": [0,1,2,3,4], "LABELS": ["Linear","Radial","Angular","Diamond","Reflected"] },
        { "NAME": "ColorA", "LABEL": "Color A", "TYPE": "color", "DEFAULT": [0.06, 0.08, 0.28, 1.0] },
        { "NAME": "ColorB", "LABEL": "Color B", "TYPE": "color", "DEFAULT": [0.85, 0.20, 0.55, 1.0] },
        { "NAME": "ColorC", "LABEL": "Color C", "TYPE": "color", "DEFAULT": [1.0, 0.78, 0.24, 1.0] },
        { "NAME": "Angle", "TYPE": "float", "DEFAULT": 0.125, "MIN": 0.0, "MAX": 1.0 },
        { "NAME": "Offset", "TYPE": "float", "DEFAULT": 0.0, "MIN": -1.0, "MAX": 1.0 },
        { "NAME": "Repeat", "TYPE": "float", "DEFAULT": 1.0, "MIN": 0.25, "MAX": 16.0 },
        { "NAME": "Phase", "TYPE": "float", "DEFAULT": 0.0, "MIN": 0.0, "MAX": 1.0 }
    ]
}*/
void main() {
    vec2 uv = isf_FragNormCoord - 0.5;
    float a = Angle * 6.2831853;
    mat2 rot = mat2(cos(a), -sin(a), sin(a), cos(a));
    vec2 p = rot * uv;
    float t = 0.0;
    if (Type == 0) t = p.x + 0.5;
    else if (Type == 1) t = length(uv) * 1.4142;
    else if (Type == 2) t = atan(p.y, p.x) / 6.2831853 + 0.5;
    else if (Type == 3) t = (abs(p.x) + abs(p.y)) * 1.4142;
    else t = abs(p.x) * 2.0;

    t = fract((t + Offset) * Repeat + Phase);
    vec4 col = (t < 0.5) ? mix(ColorA, ColorB, t * 2.0) : mix(ColorB, ColorC, (t - 0.5) * 2.0);
    gl_FragColor = col;
}
