/*{
    "DESCRIPTION": "Holds the current frame while Freeze is on",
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
            "NAME": "Freeze",
            "TYPE": "bool",
            "DEFAULT": false
        }
    ],
    "PASSES": [
        {
            "TARGET": "held",
            "PERSISTENT": true,
            "FLOAT": false
        },
        {}
    ]
}*/
void main() {
    if (PASSINDEX == 0) gl_FragColor = Freeze ? IMG_THIS_PIXEL(held) : IMG_THIS_PIXEL(inputImage);
    else gl_FragColor = IMG_THIS_PIXEL(held);
}
