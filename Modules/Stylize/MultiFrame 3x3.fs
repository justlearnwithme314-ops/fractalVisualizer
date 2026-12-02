/*{
    "DESCRIPTION": "3x3 grid of the image (Lag: each tile is older)",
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
            "NAME": "Lag",
            "TYPE": "bool",
            "DEFAULT": false
        },
        {
            "NAME": "HueShift",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Speed",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 8.0
        }
    ],
    "PASSES": [
        {
            "TARGET": "h4",
            "PERSISTENT": true,
            "FLOAT": false
        },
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

vec4 frameAt(int i, vec2 uv) {
    if (i == 0) return IMG_NORM_PIXEL(inputImage, uv);
    if (i == 1) return IMG_NORM_PIXEL(h0, uv);
    if (i == 2) return IMG_NORM_PIXEL(h1, uv);
    if (i == 3) return IMG_NORM_PIXEL(h2, uv);
    if (i <= 5) return IMG_NORM_PIXEL(h3, uv);
    return IMG_NORM_PIXEL(h4, uv);
}

void main() {
    vec2 uv = isf_FragNormCoord;
    bool step_ = mod(float(FRAMEINDEX), max(1.0, floor(8.0 / max(Speed, 0.125)))) < 0.5 || !Lag;
    if (PASSINDEX == 0) { gl_FragColor = step_ ? IMG_THIS_PIXEL(h3) : IMG_THIS_PIXEL(h4); return; }
    if (PASSINDEX == 1) { gl_FragColor = step_ ? IMG_THIS_PIXEL(h2) : IMG_THIS_PIXEL(h3); return; }
    if (PASSINDEX == 2) { gl_FragColor = step_ ? IMG_THIS_PIXEL(h1) : IMG_THIS_PIXEL(h2); return; }
    if (PASSINDEX == 3) { gl_FragColor = step_ ? IMG_THIS_PIXEL(h0) : IMG_THIS_PIXEL(h1); return; }
    if (PASSINDEX == 4) { gl_FragColor = step_ ? IMG_THIS_PIXEL(inputImage) : IMG_THIS_PIXEL(h0); return; }
    vec2 cell = floor(uv * 3.0);
    int i = int(cell.x + cell.y * 3.0);
    vec4 c = Lag ? frameAt(min(i, 6), fract(uv * 3.0)) : IMG_NORM_PIXEL(inputImage, fract(uv * 3.0));
    vec3 h = rgb2hsv(c.rgb);
    h.x = fract(h.x + HueShift * float(i));
    gl_FragColor = vec4(hsv2rgb(h), c.a);
}
