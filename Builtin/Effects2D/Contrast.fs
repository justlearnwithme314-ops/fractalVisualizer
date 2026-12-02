/*{
    "DESCRIPTION": "Contrast and brightness (0 = unchanged)",
    "ISFVSN": "2",
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Contrast",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": -1.0,
            "MAX": 1.0
        },
        {
            "NAME": "Brightness",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": -1.0,
            "MAX": 1.0
        }
    ]
}*/
void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    float k = Contrast >= 0.0 ? 1.0 / max(0.01, 1.0 - Contrast) : 1.0 + Contrast;
    vec3 rgb = (c.rgb - 0.5) * k + 0.5 + Brightness;
    gl_FragColor = vec4(clamp(rgb, 0.0, 1.0), c.a);
}
