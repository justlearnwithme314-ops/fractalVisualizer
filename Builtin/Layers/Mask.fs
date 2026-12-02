/*{
    "DESCRIPTION": "Show the first input where the second is opaque (Use Alpha) or bright",
    "ISFVSN": "2",
    "INPUTS": [
        {
            "NAME": "image",
            "LABEL": "Image",
            "TYPE": "image"
        },
        {
            "NAME": "mask",
            "LABEL": "Mask",
            "TYPE": "image"
        },
        {
            "NAME": "Use Alpha",
            "TYPE": "bool",
            "DEFAULT": true
        }
    ]
}*/
void main() {
    vec4 c = IMG_THIS_PIXEL(image);
    vec4 m = IMG_THIS_PIXEL(mask);
    float k = Use_Alpha ? m.a : dot(m.rgb, vec3(0.299, 0.587, 0.114));
    gl_FragColor = vec4(c.rgb, c.a * k);
}
