/*{
    "DESCRIPTION": "Video feedback that zooms, rotates and shifts each frame",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Stylize"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "PreShift",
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
        },
        {
            "NAME": "FeedbackLevel",
            "TYPE": "float",
            "DEFAULT": 0.9,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "RotateAngle",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "ZoomLevel",
            "TYPE": "float",
            "DEFAULT": 1.2,
            "MIN": 0.5,
            "MAX": 2.0
        },
        {
            "NAME": "ZoomCenter",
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
        },
        {
            "NAME": "FeedbackShift",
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
        },
        {
            "NAME": "Invert",
            "TYPE": "bool",
            "DEFAULT": false
        },
        {
            "NAME": "BlendMode",
            "TYPE": "long",
            "DEFAULT": 0,
            "VALUES": [
                0,
                1,
                2,
                3
            ],
            "LABELS": [
                "Max",
                "Add",
                "Mix",
                "Screen"
            ]
        },
        {
            "NAME": "BlackThresh",
            "TYPE": "float",
            "DEFAULT": 0.1,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "SatLevel",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 2.0
        },
        {
            "NAME": "ColorShift",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        }
    ],
    "PASSES": [
        {
            "TARGET": "feedback",
            "PERSISTENT": true,
            "FLOAT": true
        },
        {}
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
mat2 rot(float a) { float c = cos(a), s = sin(a); return mat2(c, -s, s, c); }

float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

void main() {
    vec2 uv = isf_FragNormCoord;
    if (PASSINDEX == 0) {
        float aspect = RENDERSIZE.x / RENDERSIZE.y;
        vec2 center = 0.5 + ZoomCenter * 0.5;
        vec2 p = (uv - center) * vec2(aspect, 1.0);
        p = rot((RotateAngle - 0.5) * 0.2) * p / ZoomLevel;
        vec2 q = p / vec2(aspect, 1.0) + center + FeedbackShift * 0.02;
        vec4 fb = IMG_NORM_PIXEL(feedback, q);
        vec3 h = rgb2hsv(fb.rgb);
        h.x = fract(h.x + ColorShift * 0.05);
        h.y = clamp(h.y * SatLevel, 0.0, 1.0);
        fb.rgb = hsv2rgb(h) * FeedbackLevel;
        if (Invert) fb.rgb = (1.0 - fb.rgb) * FeedbackLevel;
        vec4 c = IMG_NORM_PIXEL(inputImage, uv + PreShift * 0.1);
        float keep = step(BlackThresh, luma(c.rgb));
        vec4 o;
        if (BlendMode == 0) o = max(fb, c * keep);
        else if (BlendMode == 1) o = min(fb + c * keep, vec4(1.0));
        else if (BlendMode == 2) o = mix(fb, c, keep * 0.5);
        else o = 1.0 - (1.0 - fb) * (1.0 - c * keep);
        gl_FragColor = vec4(o.rgb, 1.0);
    } else {
        gl_FragColor = IMG_THIS_PIXEL(feedback);
    }
}
