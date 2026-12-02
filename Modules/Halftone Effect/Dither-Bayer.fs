/*{
    "DESCRIPTION": "Ordered (Bayer) dithering to 1-bit per channel",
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
            "NAME": "Scale",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 1.0,
            "MAX": 16.0
        },
        {
            "NAME": "Monochrome",
            "TYPE": "bool",
            "DEFAULT": false
        }
    ]
}*/
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

float bayer8(vec2 p) {
    ivec2 q = ivec2(mod(p, 8.0));
    int m[64] = int[64](0,32,8,40,2,34,10,42,48,16,56,24,50,18,58,26,12,44,4,36,14,46,6,38,60,28,52,20,62,30,54,22,
                        3,35,11,43,1,33,9,41,51,19,59,27,49,17,57,25,15,47,7,39,13,45,5,37,63,31,55,23,61,29,53,21);
    return (float(m[q.y * 8 + q.x]) + 0.5) / 64.0;
}
void main() {
    vec2 cell = floor(gl_FragCoord.xy / Scale);
    vec4 c = IMG_NORM_PIXEL(inputImage, (cell + 0.5) * Scale / RENDERSIZE);
    float t = bayer8(cell);
    vec3 v = Monochrome ? vec3(step(t, luma(c.rgb))) : step(vec3(t), c.rgb);
    gl_FragColor = vec4(v, c.a);
}
