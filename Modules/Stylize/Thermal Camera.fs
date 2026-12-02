/*{
    "DESCRIPTION": "False-color heat camera",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Stylize"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        }
    ]
}*/
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    float l = luma(c.rgb);
    vec3 col[5] = vec3[5](vec3(0.0, 0.0, 0.2), vec3(0.4, 0.0, 0.6), vec3(1.0, 0.0, 0.0), vec3(1.0, 0.8, 0.0), vec3(1.0));
    float x = clamp(l, 0.0, 0.9999) * 4.0;
    int i = int(floor(x));
    gl_FragColor = vec4(mix(col[i], col[i + 1], fract(x)), c.a);
}
