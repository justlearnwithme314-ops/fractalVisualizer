/*{
    "DESCRIPTION": "Stretches the image's brightness range automatically (adapts over time)",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Color Adjustment"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Min_threshold",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Mid_point",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Max_threshold",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Adapt_rate",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        }
    ],
    "PASSES": [
        {
            "TARGET": "levels",
            "PERSISTENT": true,
            "FLOAT": true,
            "WIDTH": "1",
            "HEIGHT": "1"
        },
        {}
    ]
}*/
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

void main() {
    vec2 uv = isf_FragNormCoord;
    if (PASSINDEX == 0) {
        // 1x1 persistent buffer: r = smoothed min luma, g = smoothed max luma
        float lo = 1.0, hi = 0.0;
        for (int y = 0; y < 12; y++)
            for (int x = 0; x < 16; x++) {
                float l = luma(IMG_NORM_PIXEL(inputImage, (vec2(x, y) + 0.5) / vec2(16.0, 12.0)).rgb);
                lo = min(lo, l); hi = max(hi, l);
            }
        vec4 prev = IMG_NORM_PIXEL(levels, vec2(0.5));
        if (FRAMEINDEX < 2 || prev.a < 0.5) prev = vec4(lo, hi, 0.0, 1.0);
        float k = mix(0.002, 0.5, Adapt_rate);
        gl_FragColor = vec4(mix(prev.r, lo, k), mix(prev.g, hi, k), 0.0, 1.0);
    } else {
        vec4 lv = IMG_NORM_PIXEL(levels, vec2(0.5));
        float lo = max(lv.r, Min_threshold), hi = min(lv.g, Max_threshold);
        vec4 c = IMG_THIS_PIXEL(inputImage);
        vec3 v = clamp((c.rgb - lo) / max(hi - lo, 0.02), 0.0, 1.0);
        float gamma = log(0.5) / log(clamp(Mid_point, 0.01, 0.99));
        gl_FragColor = vec4(pow(v, vec3(gamma)), c.a);
    }
}
