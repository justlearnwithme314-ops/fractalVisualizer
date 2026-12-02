/*{
    "DESCRIPTION": "Makes the key color transparent (or shows the mask)",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Masking"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Key Color",
            "TYPE": "color",
            "DEFAULT": [
                0.24,
                0.77,
                0.38,
                1.0
            ]
        },
        {
            "NAME": "Show Alpha",
            "TYPE": "bool",
            "DEFAULT": false
        },
        {
            "NAME": "ApplyAlpha",
            "TYPE": "bool",
            "DEFAULT": false
        },
        {
            "NAME": "Hard Cutoff",
            "TYPE": "bool",
            "DEFAULT": false
        },
        {
            "NAME": "Alpha Mode",
            "TYPE": "long",
            "DEFAULT": 0,
            "VALUES": [
                0,
                1,
                2
            ],
            "LABELS": [
                "Multiply",
                "Replace",
                "Add"
            ]
        },
        {
            "NAME": "Cutoff Thresh",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "HUE_Tol",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0,
            "LABEL": "HUE- Tol."
        },
        {
            "NAME": "HUE_Min",
            "TYPE": "float",
            "DEFAULT": 0.25,
            "MIN": 0.0,
            "MAX": 1.0,
            "LABEL": "HUE- Min. Bracket"
        },
        {
            "NAME": "HUE_Max",
            "TYPE": "float",
            "DEFAULT": 0.25,
            "MIN": 0.0,
            "MAX": 1.0,
            "LABEL": "HUE- Max Bracket"
        },
        {
            "NAME": "SAT_Tol",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0,
            "LABEL": "SAT- Tol."
        },
        {
            "NAME": "SAT_Min",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0,
            "LABEL": "SAT- Min. Bracket"
        },
        {
            "NAME": "SAT_Max",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0,
            "LABEL": "SAT- Max Bracket"
        },
        {
            "NAME": "VAL_Tol",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0,
            "LABEL": "VAL- Tol."
        },
        {
            "NAME": "VAL_Min",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0,
            "LABEL": "VAL- Min. Bracket"
        },
        {
            "NAME": "VAL_Max",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0,
            "LABEL": "VAL- Max Bracket"
        },
        {
            "NAME": "Dilate",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 10.0
        },
        {
            "NAME": "Blur",
            "TYPE": "float",
            "DEFAULT": 0.0,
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

float hueDist(float a, float b) { float d = abs(a - b); return min(d, 1.0 - d); }
float chromaMatch(vec3 c, vec3 key, float master) {
    vec3 a = rgb2hsv(c), k = rgb2hsv(key);
    float hm = 1.0 - smoothstep(HUE_Tol, HUE_Tol + max(HUE_Min * 0.5, 0.001) + HUE_Max * 0.5 * master, hueDist(a.x, k.x) * 2.0);
    float sm = 1.0 - smoothstep(SAT_Tol, SAT_Tol + max(SAT_Min, 0.001) * master, abs(a.y - k.y) * mix(1.0, 2.0, SAT_Max));
    float vm = 1.0 - smoothstep(VAL_Tol, VAL_Tol + max(VAL_Min, 0.001) * master, abs(a.z - k.z) * mix(1.0, 2.0, VAL_Max));
    return hm * sm * vm;
}
float spread(vec2 uv, float master) {
    float m = chromaMatch(IMG_NORM_PIXEL(inputImage, uv).rgb, Key_Color.rgb, master);
    if (Dilate <= 0.0 && Blur <= 0.0) return m;
    vec2 px = 1.0 / RENDERSIZE;
    float mx = m, sum = m;
    for (int i = 0; i < 8; i++) {
        float a = float(i) * 0.785398;
        vec2 o = vec2(cos(a), sin(a)) * px;
        mx = max(mx, chromaMatch(IMG_NORM_PIXEL(inputImage, uv + o * Dilate).rgb, Key_Color.rgb, master));
        sum += chromaMatch(IMG_NORM_PIXEL(inputImage, uv + o * Blur).rgb, Key_Color.rgb, master);
    }
    return Blur > 0.0 ? (max(m, mx) + sum / 9.0) * 0.5 : max(m, mx);
}

void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    float m = 1.0 - spread(isf_FragNormCoord, 1.0);
    if (Hard_Cutoff) m = step(Cutoff_Thresh, m);
    float a = Alpha_Mode == 0 ? c.a * m : (Alpha_Mode == 1 ? m : clamp(c.a + m, 0.0, 1.0));
    if (Show_Alpha) { gl_FragColor = vec4(vec3(a), 1.0); return; }
    gl_FragColor = ApplyAlpha ? vec4(c.rgb * a, 1.0) : vec4(c.rgb, a);
}
