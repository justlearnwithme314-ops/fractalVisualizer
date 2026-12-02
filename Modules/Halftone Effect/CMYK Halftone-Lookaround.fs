/*{
    "DESCRIPTION": "Halftone print look",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Halftone Effect"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "GridSize",
            "TYPE": "float",
            "DEFAULT": 45.0,
            "MIN": 4.0,
            "MAX": 200.0
        },
        {
            "NAME": "Smoothing",
            "TYPE": "float",
            "DEFAULT": 0.15,
            "MIN": 0.0,
            "MAX": 1.0
        }
    ]
}*/
mat2 rot(float a) { float c = cos(a), s = sin(a); return mat2(c, -s, s, c); }

float dotScreen(vec2 frag, float angle, float grid, float amount, float smoothing) {
    vec2 p = rot(angle) * frag / grid;
    vec2 cell = fract(p) - 0.5;
    float r = sqrt(clamp(amount, 0.0, 1.0)) * 0.7071;
    return 1.0 - smoothstep(r - smoothing * 0.5, r + smoothing * 0.5, length(cell));
}
vec2 cellCenter(vec2 frag, float angle, float grid) {
    vec2 p = rot(angle) * frag / grid;
    return rot(-angle) * ((floor(p) + 0.5) * grid);
}

vec4 toCMYK(vec3 c) { float k = 1.0 - max(c.r, max(c.g, c.b)); vec3 cmy = (1.0 - c - k) / max(1.0 - k, 0.0001); return vec4(cmy, k); }

vec3 src(vec2 frag) { return IMG_NORM_PIXEL(inputImage, frag / RENDERSIZE).rgb; }
void main() {
    vec2 frag = gl_FragCoord.xy;
    float grid = max(2.0, RENDERSIZE.y / GridSize);
    float sm = Smoothing;
    float ang[4]; ang[0] = 0.2618; ang[1] = 1.3090; ang[2] = 0.0; ang[3] = 0.7854;
    vec4 ink;
    for (int i = 0; i < 4; i++) {
        vec3 s = src(cellCenter(frag, ang[i], grid));
        vec4 k = toCMYK(s);
        ink[i] = dotScreen(frag, ang[i], grid, k[i], sm);
    }
    vec3 col = (1.0 - ink.x * vec3(1.0, 0.0, 0.0)) * (1.0 - ink.y * vec3(0.0, 1.0, 0.0)) * (1.0 - ink.z * vec3(0.0, 0.0, 1.0)) * (1.0 - ink.w);
    gl_FragColor = vec4(col, 1.0);
}
