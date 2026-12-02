/*{
    "DESCRIPTION": "Silver-retention film look",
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
            "NAME": "Amount",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        }
    ]
}*/
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    float l = luma(c.rgb);
    vec3 blend = vec3(l);
    float L2 = min(1.0, max(0.0, 10.0 * (l - 0.45)));
    vec3 r1 = 2.0 * c.rgb * blend, r2 = 1.0 - 2.0 * (1.0 - blend) * (1.0 - c.rgb);
    vec3 res = mix(r1, r2, L2);
    gl_FragColor = vec4(mix(c.rgb, res, Amount), c.a);
}
