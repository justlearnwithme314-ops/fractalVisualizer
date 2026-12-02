/*{
    "DESCRIPTION": "Grid of hues across columns and brightness down rows",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Generator"
    ],
    "INPUTS": [
        {
            "NAME": "Grid Columns",
            "TYPE": "float",
            "DEFAULT": 16.0,
            "MIN": 1.0,
            "MAX": 64.0
        },
        {
            "NAME": "Grid Rows",
            "TYPE": "float",
            "DEFAULT": 9.0,
            "MIN": 1.0,
            "MAX": 64.0
        },
        {
            "NAME": "Color Shift",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Color Range",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 1.0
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

void main() {
    vec2 cell = floor(isf_FragNormCoord * vec2(Grid_Columns, Grid_Rows));
    vec2 f = fract(isf_FragNormCoord * vec2(Grid_Columns, Grid_Rows));
    float hue = fract(Color_Shift + cell.x / Grid_Columns * Color_Range);
    float val = (cell.y + 1.0) / Grid_Rows;
    float border = step(0.05, f.x) * step(0.05, f.y);
    gl_FragColor = vec4(hsv2rgb(vec3(hue, 1.0, val)) * border, 1.0);
}
