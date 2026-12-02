/*{
    "DESCRIPTION": "Crossfade between two inputs",
    "ISFVSN": "2",
    "INPUTS": [
        {
            "NAME": "inputA",
            "LABEL": "A",
            "TYPE": "image"
        },
        {
            "NAME": "inputB",
            "LABEL": "B",
            "TYPE": "image"
        },
        {
            "NAME": "Amount",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        }
    ]
}*/
void main() {
    gl_FragColor = mix(IMG_THIS_PIXEL(inputA), IMG_THIS_PIXEL(inputB), Amount);
}
