/*{
    "DESCRIPTION": "Darkened edges",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "v002"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Vignette",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "VignetteEdge",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "VignetteMix",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        }
    ]
}*/
void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    vec2 p = isf_FragNormCoord - 0.5;
    float d = length(p * vec2(1.0, RENDERSIZE.y / RENDERSIZE.x) * 1.4142);
    float v = 1.0 - smoothstep(1.0 - Vignette, 1.0 - Vignette + mix(0.5, 0.01, VignetteEdge) + 0.001, d);
    vec3 res = c.rgb * v;
    gl_FragColor = vec4(mix(res, mix(c.rgb, vec3(v), 0.5), VignetteMix), c.a);
}
