/*{
    "DESCRIPTION": "Blocks of each channel jump back in time",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Glitch"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Buffer",
            "TYPE": "color",
            "DEFAULT": [
                0.25,
                0.5,
                0.75,
                0.5
            ]
        },
        {
            "NAME": "Buffer Lag",
            "TYPE": "float",
            "DEFAULT": 4.0,
            "MIN": 1.0,
            "MAX": 30.0
        },
        {
            "NAME": "Size",
            "TYPE": "float",
            "DEFAULT": 0.1,
            "MIN": 0.01,
            "MAX": 1.0
        },
        {
            "NAME": "Horizontal Amount",
            "TYPE": "float",
            "DEFAULT": 0.2,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Vertical Amount",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Randomize Size",
            "TYPE": "bool",
            "DEFAULT": true
        },
        {
            "NAME": "Randomize Position",
            "TYPE": "bool",
            "DEFAULT": false
        },
        {
            "NAME": "Randomize Zoom",
            "TYPE": "bool",
            "DEFAULT": false
        },
        {
            "NAME": "Speed",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 20.0
        }
    ],
    "PASSES": [
        {
            "TARGET": "h3",
            "PERSISTENT": true,
            "FLOAT": false
        },
        {
            "TARGET": "h2",
            "PERSISTENT": true,
            "FLOAT": false
        },
        {
            "TARGET": "h1",
            "PERSISTENT": true,
            "FLOAT": false
        },
        {
            "TARGET": "h0",
            "PERSISTENT": true,
            "FLOAT": false
        },
        {}
    ]
}*/
vec4 histAt(float k, vec2 uv) {
    float i = clamp(k * 4.0, 0.0, 4.0);
    if (i < 1.0) return mix(IMG_NORM_PIXEL(inputImage, uv), IMG_NORM_PIXEL(h0, uv), i);
    if (i < 2.0) return mix(IMG_NORM_PIXEL(h0, uv), IMG_NORM_PIXEL(h1, uv), i - 1.0);
    if (i < 3.0) return mix(IMG_NORM_PIXEL(h1, uv), IMG_NORM_PIXEL(h2, uv), i - 2.0);
    return mix(IMG_NORM_PIXEL(h2, uv), IMG_NORM_PIXEL(h3, uv), min(i - 3.0, 1.0));
}

float hash12(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.x + p3.y) * p3.z); }
vec2 hash22(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * vec3(0.1031, 0.1030, 0.0973)); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.xx + p3.yz) * p3.zy); }
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash12(i), hash12(i + vec2(1, 0)), u.x), mix(hash12(i + vec2(0, 1)), hash12(i + vec2(1, 1)), u.x), u.y);
}

vec2 glitchUV(vec2 uv, float size, float hAmt, float vAmt, bool rSize, bool rZoom, bool rPos, vec2 offset, float t) {
    float s = rSize ? size * mix(0.3, 1.7, hash12(vec2(floor(t), 1.0))) : size;
    vec2 cell = floor(uv / max(s, 0.01));
    float r = hash12(cell + floor(t) * 3.1);
    vec2 q = uv;
    if (r > 0.6) {
        q.x += (hash12(cell + 5.0 + floor(t)) - 0.5) * hAmt;
        q.y += (hash12(cell + 9.0 + floor(t)) - 0.5) * vAmt;
        if (rZoom) q = (q - (cell + 0.5) * s) * mix(0.5, 1.5, hash12(cell + 2.0)) + (cell + 0.5) * s;
        if (rPos) q += (hash22(cell + floor(t)) - 0.5) * s;
    }
    return fract(q + offset);
}

void main() {
    vec2 uv = isf_FragNormCoord;
    bool step_ = mod(float(FRAMEINDEX), max(1.0, floor(Buffer_Lag))) < 0.5;
    if (PASSINDEX == 0) { gl_FragColor = step_ ? IMG_THIS_PIXEL(h2) : IMG_THIS_PIXEL(h3); return; }
    if (PASSINDEX == 1) { gl_FragColor = step_ ? IMG_THIS_PIXEL(h1) : IMG_THIS_PIXEL(h2); return; }
    if (PASSINDEX == 2) { gl_FragColor = step_ ? IMG_THIS_PIXEL(h0) : IMG_THIS_PIXEL(h1); return; }
    if (PASSINDEX == 3) { gl_FragColor = step_ ? IMG_THIS_PIXEL(inputImage) : IMG_THIS_PIXEL(h0); return; }

    vec2 q = glitchUV(uv, Size, Horizontal_Amount, Vertical_Amount, Randomize_Size, Randomize_Zoom, Randomize_Position, vec2(0.0), TIME * Speed * 8.0);
    bool moved = q != uv;
    if (!moved) { gl_FragColor = IMG_THIS_PIXEL(inputImage); return; }
    gl_FragColor = vec4(histAt(Buffer.r, q).r, histAt(Buffer.g, q).g, histAt(Buffer.b, q).b, max(histAt(Buffer.a, q).a, IMG_THIS_PIXEL(inputImage).a));
}
