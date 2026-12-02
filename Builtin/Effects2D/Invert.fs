/*{
    "DESCRIPTION": "Invert colors (and optionally alpha)",
    "ISFVSN": "2",
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Invert Alpha",
            "TYPE": "bool",
            "DEFAULT": false
        }
    ]
}*/
void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    gl_FragColor = vec4(1.0 - c.rgb, Invert_Alpha ? 1.0 - c.a : c.a);
}
