/*{
    "DESCRIPTION": "Rotates the image in 3D (1.0 = no rotation)",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Geometry Adjustment"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "X rotate",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 2.0
        },
        {
            "NAME": "Y rotate",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 2.0
        },
        {
            "NAME": "Z rotate",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 2.0
        },
        {
            "NAME": "Zoom Level",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.1,
            "MAX": 4.0
        }
    ]
}*/
mat3 rx(float a) { float c = cos(a), s = sin(a); return mat3(1, 0, 0, 0, c, s, 0, -s, c); }
mat3 ry(float a) { float c = cos(a), s = sin(a); return mat3(c, 0, -s, 0, 1, 0, s, 0, c); }
mat3 rz(float a) { float c = cos(a), s = sin(a); return mat3(c, s, 0, -s, c, 0, 0, 0, 1); }
void main() {
    float aspect = RENDERSIZE.x / RENDERSIZE.y;
    vec3 ro = vec3(0.0, 0.0, 2.414);
    vec3 rd = normalize(vec3((isf_FragNormCoord - 0.5) * vec2(aspect, 1.0) * 2.0, -2.414 * Zoom_Level));
    mat3 m = rz((Z_rotate - 1.0) * 3.14159265) * ry((Y_rotate - 1.0) * 3.14159265) * rx((X_rotate - 1.0) * 3.14159265);
    vec3 n = m * vec3(0.0, 0.0, 1.0);
    float t = -dot(ro, n) / dot(rd, n);
    if (t <= 0.0) { gl_FragColor = vec4(0.0); return; }
    vec3 hit = transpose(m) * (ro + rd * t);
    vec2 uv = hit.xy / vec2(aspect, 1.0) * 0.5 + 0.5;
    gl_FragColor = any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0))) ? vec4(0.0) : IMG_NORM_PIXEL(inputImage, uv);
}
