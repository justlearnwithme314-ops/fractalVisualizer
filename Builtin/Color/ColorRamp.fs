/*{
    "DESCRIPTION": "Map image luminance onto a 4-stop color gradient",
    "ISFVSN": "2",
    "INPUTS": [
        { "NAME": "inputImage", "TYPE": "image" },
        { "NAME": "Preset", "TYPE": "long", "DEFAULT": 1, "VALUES": [0,1,2,3,4,5,6], "LABELS": ["Custom","Fire","Viridis","Magma","Cyberpunk","Sunset","Rainbow"] },
        { "NAME": "Color1", "TYPE": "color", "DEFAULT": [0.05, 0.02, 0.12, 1.0] },
        { "NAME": "Color2", "TYPE": "color", "DEFAULT": [0.55, 0.10, 0.45, 1.0] },
        { "NAME": "Color3", "TYPE": "color", "DEFAULT": [0.95, 0.45, 0.15, 1.0] },
        { "NAME": "Color4", "TYPE": "color", "DEFAULT": [1.0, 0.96, 0.70, 1.0] },
        { "NAME": "Phase", "TYPE": "float", "DEFAULT": 0.0, "MIN": 0.0, "MAX": 1.0 },
        { "NAME": "Reverse", "TYPE": "bool", "DEFAULT": false },
        { "NAME": "Mix", "TYPE": "float", "DEFAULT": 1.0, "MIN": 0.0, "MAX": 1.0 }
    ]
}*/
vec3 ramp4(float t, vec3 a, vec3 b, vec3 c, vec3 d) {
    if (t < 0.3333) return mix(a, b, t * 3.0);
    if (t < 0.6666) return mix(b, c, (t - 0.3333) * 3.0);
    return mix(c, d, (t - 0.6666) * 3.0);
}
void main() {
    vec4 src = IMG_THIS_PIXEL(inputImage);
    float l = clamp(dot(src.rgb, vec3(0.299, 0.587, 0.114)), 0.0, 1.0);
    if (Reverse) l = 1.0 - l;
    l = fract(l + Phase);
    vec3 mapped = src.rgb;
    if (Preset == 0) mapped = ramp4(l, Color1.rgb, Color2.rgb, Color3.rgb, Color4.rgb);
    else if (Preset == 1) mapped = ramp4(l, vec3(0.03,0.01,0.02), vec3(0.70,0.12,0.04), vec3(0.98,0.58,0.10), vec3(1.0,0.97,0.75));
    else if (Preset == 2) mapped = ramp4(l, vec3(0.26,0.01,0.33), vec3(0.19,0.41,0.56), vec3(0.21,0.72,0.47), vec3(0.99,0.91,0.15));
    else if (Preset == 3) mapped = ramp4(l, vec3(0.01,0.01,0.04), vec3(0.45,0.12,0.48), vec3(0.94,0.38,0.36), vec3(0.99,0.99,0.75));
    else if (Preset == 4) mapped = ramp4(l, vec3(0.04,0.03,0.14), vec3(0.0,0.75,0.95), vec3(0.96,0.16,0.68), vec3(1.0,0.95,0.8));
    else if (Preset == 5) mapped = ramp4(l, vec3(0.08,0.05,0.25), vec3(0.65,0.18,0.45), vec3(0.98,0.48,0.22), vec3(1.0,0.88,0.45));
    else mapped = 0.5 + 0.5 * cos(6.28318 * (l + vec3(0.0, 0.33, 0.67)));
    gl_FragColor = vec4(mix(src.rgb, mapped, Mix), src.a);
}
