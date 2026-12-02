/*{
    "DESCRIPTION": "Make dark areas transparent (Invert = bright areas)",
    "ISFVSN": "2",
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Strength",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Falloff",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Invert",
            "TYPE": "bool",
            "DEFAULT": false
        }
    ]
}*/
void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    float l = dot(c.rgb, vec3(0.299, 0.587, 0.114));
    if (Invert) l = 1.0 - l;
    float a = smoothstep(Strength * (1.0 - Falloff), Strength + 0.0001, l);
    gl_FragColor = vec4(c.rgb, c.a * a);
}
