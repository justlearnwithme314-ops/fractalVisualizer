/*{
    "DESCRIPTION": "Ordered Bayer or noise dithering and quantization",
    "ISFVSN": "2",
    "INPUTS": [
        { "NAME": "inputImage", "TYPE": "image" },
        { "NAME": "Mode", "TYPE": "long", "DEFAULT": 0, "VALUES": [0, 1, 2], "LABELS": ["Bayer 4x4", "Bayer 8x8", "Blue/Hash Noise"] },
        { "NAME": "Levels", "TYPE": "float", "DEFAULT": 4.0, "MIN": 2.0, "MAX": 32.0 },
        { "NAME": "Scale", "TYPE": "float", "DEFAULT": 2.0, "MIN": 1.0, "MAX": 16.0 },
        { "NAME": "Monochrome", "TYPE": "bool", "DEFAULT": false }
    ]
}*/
float bayer4(ivec2 p) {
    int m[16] = int[16](0,8,2,10, 12,4,14,6, 3,11,1,9, 15,7,13,5);
    return (float(m[(p.y & 3) * 4 + (p.x & 3)]) + 0.5) / 16.0;
}
float bayer8(ivec2 p) {
    ivec2 q = (p >> 1) & 3;
    return (bayer4(p) * 16.0 * 4.0 + bayer4(q) * 4.0) / 64.0;
}
void main() {
    vec2 uv = isf_FragNormCoord;
    vec4 c = IMG_NORM_PIXEL(inputImage, uv);
    ivec2 px = ivec2(floor(gl_FragCoord.xy / max(1.0, Scale)));
    float d = 0.5;
    if (Mode == 0) d = bayer4(px);
    else if (Mode == 1) d = bayer8(px);
    else d = fract(sin(dot(vec2(px), vec2(12.9898, 78.233))) * 43758.5453);
    vec3 col = Monochrome ? vec3(dot(c.rgb, vec3(0.299, 0.587, 0.114))) : c.rgb;
    float lv = max(2.0, floor(Levels + 0.5));
    col = floor(col * (lv - 1.0) + d) / (lv - 1.0);
    gl_FragColor = vec4(clamp(col, 0.0, 1.0), c.a);
}
