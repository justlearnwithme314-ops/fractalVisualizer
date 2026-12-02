/*{
    "DESCRIPTION": "Reduce color levels (Amount 1 = fewest levels)",
    "ISFVSN": "2",
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Amount",
            "TYPE": "float",
            "DEFAULT": 0.85,
            "MIN": 0.0,
            "MAX": 1.0
        }
    ]
}*/
void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    float levels = mix(64.0, 2.0, Amount);
    gl_FragColor = vec4(floor(c.rgb * levels + 0.5) / levels, c.a);
}
