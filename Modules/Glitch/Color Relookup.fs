/*{
    "DESCRIPTION": "Uses the image's own brightness to look colors back up from itself",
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
            "NAME": "Mix_amount",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        }
    ]
}*/
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    float l = luma(c.rgb);
    vec4 look = IMG_NORM_PIXEL(inputImage, vec2(l, fract(isf_FragNormCoord.y + l)));
    gl_FragColor = vec4(mix(c.rgb, look.rgb, Mix_amount), c.a);
}
