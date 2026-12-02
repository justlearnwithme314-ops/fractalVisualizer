/*{
    "DESCRIPTION": "4-corner homography projection mapping warp with alignment grid",
    "ISFVSN": "2",
    "INPUTS": [
        { "NAME": "inputImage", "TYPE": "image" },
        { "NAME": "TopLeft", "LABEL": "Top Left", "TYPE": "point2D", "DEFAULT": [0.0, 1.0], "MIN": [-0.5, -0.5], "MAX": [1.5, 1.5] },
        { "NAME": "TopRight", "LABEL": "Top Right", "TYPE": "point2D", "DEFAULT": [1.0, 1.0], "MIN": [-0.5, -0.5], "MAX": [1.5, 1.5] },
        { "NAME": "BottomRight", "LABEL": "Bottom Right", "TYPE": "point2D", "DEFAULT": [1.0, 0.0], "MIN": [-0.5, -0.5], "MAX": [1.5, 1.5] },
        { "NAME": "BottomLeft", "LABEL": "Bottom Left", "TYPE": "point2D", "DEFAULT": [0.0, 0.0], "MIN": [-0.5, -0.5], "MAX": [1.5, 1.5] },
        { "NAME": "Feather", "TYPE": "float", "DEFAULT": 0.0, "MIN": 0.0, "MAX": 0.25 },
        { "NAME": "ShowGrid", "LABEL": "Test Grid", "TYPE": "bool", "DEFAULT": false }
    ]
}*/
mat3 quadToSquare(vec2 p0, vec2 p1, vec2 p2, vec2 p3) {
    vec2 d1 = p1 - p2;
    vec2 d2 = p3 - p2;
    vec2 s = p0 - p1 + p2 - p3;
    float denom = d1.x * d2.y - d2.x * d1.y;
    if (abs(denom) < 1e-6) return mat3(1.0);
    float g = (s.x * d2.y - d2.x * s.y) / denom;
    float h = (d1.x * s.y - s.x * d1.y) / denom;
    float a = p1.x - p0.x + g * p1.x;
    float b = p3.x - p0.x + h * p3.x;
    float c = p0.x;
    float d = p1.y - p0.y + g * p1.y;
    float e = p3.y - p0.y + h * p3.y;
    float f = p0.y;
    return inverse(mat3(a, d, g,  b, e, h,  c, f, 1.0));
}
void main() {
    vec2 uv = isf_FragNormCoord;
    mat3 invH = quadToSquare(BottomLeft, BottomRight, TopRight, TopLeft);
    vec3 q = invH * vec3(uv, 1.0);
    if (abs(q.z) < 1e-6) { gl_FragColor = vec4(0.0); return; }
    vec2 src = q.xy / q.z;
    if (src.x < 0.0 || src.x > 1.0 || src.y < 0.0 || src.y > 1.0) {
        gl_FragColor = vec4(0.0);
        return;
    }
    vec4 col = IMG_NORM_PIXEL(inputImage, src);
    if (ShowGrid) {
        vec2 g = abs(fract(src * 8.0 - 0.5) - 0.5) / (fwidth(src * 8.0) + 1e-4);
        float line = 1.0 - min(min(g.x, g.y), 1.0);
        float border = max(step(0.985, max(src.x, src.y)), step(min(src.x, src.y), 0.015));
        col.rgb = mix(col.rgb, vec3(0.2, 0.95, 0.5), line * 0.7);
        col.rgb = mix(col.rgb, vec3(1.0, 0.35, 0.2), border);
        col.a = max(col.a, max(line * 0.7, border));
    }
    if (Feather > 0.0001) {
        float fx = smoothstep(0.0, Feather, src.x) * smoothstep(1.0, 1.0 - Feather, src.x);
        float fy = smoothstep(0.0, Feather, src.y) * smoothstep(1.0, 1.0 - Feather, src.y);
        col *= fx * fy;
    }
    gl_FragColor = col;
}
