/*{
    "DESCRIPTION": "Ring-shaped shockwave fired by Pulse",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Distortion Effect"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Pulse",
            "TYPE": "event"
        },
        {
            "NAME": "Rate",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.1,
            "MAX": 10.0
        },
        {
            "NAME": "Magnitude",
            "TYPE": "float",
            "DEFAULT": 0.08,
            "MIN": 0.0,
            "MAX": 0.5
        },
        {
            "NAME": "Distortion",
            "TYPE": "float",
            "DEFAULT": 10.0,
            "MIN": 0.0,
            "MAX": 50.0
        },
        {
            "NAME": "Center",
            "TYPE": "point2D",
            "DEFAULT": [
                0.0,
                0.0
            ],
            "MIN": [
                -1.0,
                -1.0
            ],
            "MAX": [
                1.0,
                1.0
            ]
        }
    ],
    "PASSES": [
        {
            "TARGET": "state",
            "PERSISTENT": true,
            "FLOAT": true,
            "WIDTH": "1",
            "HEIGHT": "1"
        },
        {}
    ]
}*/
vec2 toAspect(vec2 uv) { return vec2(uv.x * RENDERSIZE.x / RENDERSIZE.y, uv.y); }
vec2 fromAspect(vec2 p) { return vec2(p.x * RENDERSIZE.y / RENDERSIZE.x, p.y); }

vec2 shock(vec2 uv, vec2 center, float pos, float dist, float mag) {
    vec2 p = toAspect(uv - center);
    float d = length(p);
    float w = mag * 0.5;
    if (d <= pos + w && d >= pos - w && pos > 0.0) {
        float diff = d - pos;
        float powDiff = 1.0 - pow(abs(diff * dist), 0.8);
        return uv + fromAspect(normalize(p + 1e-6) * diff * powDiff * mag);
    }
    return uv;
}

void main() {
    vec2 uv = isf_FragNormCoord;
    if (PASSINDEX == 0) {
        // 1x1 state: r = time since the last pulse
        float t = IMG_NORM_PIXEL(state, vec2(0.5)).r;
        t = Pulse ? 0.0 : t + TIMEDELTA * Rate;
        if (FRAMEINDEX < 1) t = 10.0;
        gl_FragColor = vec4(t, 0.0, 0.0, 1.0);
    } else {
        float t = IMG_NORM_PIXEL(state, vec2(0.5)).r;
        vec2 c = Center * 0.5 + 0.5;
        gl_FragColor = IMG_NORM_PIXEL(inputImage, shock(uv, c, t, Distortion, Magnitude));
    }
}
