/*{
    "DESCRIPTION": "Replaces the key color with the target color",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Color Effect"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Master Threshold",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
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
            "NAME": "Target Color",
            "TYPE": "color",
            "DEFAULT": [
                0.77,
                0.38,
                0.24,
                1.0
            ]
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

// Hue/sat/value key matching shared by the chroma tools. Returns 0..1 match.
float hueDist(float a, float b) { float d = abs(a - b); return min(d, 1.0 - d); }
float chromaMatch(vec3 c, vec3 key, float master, float hTol, float hMin, float hMax, float sTol, float sMin, float sMax,
                  float vTol, float vMin, float vMax) {
    vec3 a = rgb2hsv(c), k = rgb2hsv(key);
    float hd = hueDist(a.x, k.x);
    float hm = 1.0 - smoothstep(hTol, hTol + max(hMin * 0.5, 0.001) + hMax * 0.5 * master, hd * 2.0);
    float sm = 1.0 - smoothstep(sTol, sTol + max(sMin, 0.001) * master, abs(a.y - k.y) * mix(1.0, 2.0, sMax));
    float vm = 1.0 - smoothstep(vTol, vTol + max(vMin, 0.001) * master, abs(a.z - k.z) * mix(1.0, 2.0, vMax));
    return hm * sm * vm;
}

float matchAt(vec2 uv) {
    return chromaMatch(IMG_NORM_PIXEL(inputImage, uv).rgb, Key_Color.rgb, Master_Threshold * 2.0, HUE_Tol, HUE_Min, HUE_Max,
                       SAT_Tol, SAT_Min, SAT_Max, VAL_Tol, VAL_Min, VAL_Max);
}
void main() {
    vec2 uv = isf_FragNormCoord;
    vec4 c = IMG_THIS_PIXEL(inputImage);
    float m = matchAt(uv);
    vec2 px = 1.0 / RENDERSIZE;
    if (Dilate > 0.0 || Blur > 0.0) {
        float mx = m, sum = m;
        for (int i = 0; i < 8; i++) {
            float a = float(i) * 0.785398;
            vec2 o = vec2(cos(a), sin(a)) * px;
            mx = max(mx, matchAt(uv + o * Dilate));
            sum += matchAt(uv + o * Blur);
        }
        m = mix(max(m, mx), sum / 9.0, Blur > 0.0 ? 0.5 : 0.0);
    }
    vec3 hc = rgb2hsv(c.rgb), hk = rgb2hsv(Key_Color.rgb), ht = rgb2hsv(Target_Color.rgb);
    vec3 repl = hsv2rgb(vec3(fract(hc.x - hk.x + ht.x), clamp(hc.y - hk.y + ht.y, 0.0, 1.0), clamp(hc.z - hk.z + ht.z, 0.0, 1.0)));
    gl_FragColor = vec4(mix(c.rgb, repl, m), c.a);
}
