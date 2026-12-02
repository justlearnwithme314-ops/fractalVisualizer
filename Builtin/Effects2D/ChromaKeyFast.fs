/*{
    "DESCRIPTION": "Make a key color transparent. Strength = how much is keyed, Falloff = edge softness.",
    "ISFVSN": "2",
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Strength",
            "TYPE": "float",
            "DEFAULT": 0.7,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Falloff",
            "TYPE": "float",
            "DEFAULT": 0.9,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Color",
            "TYPE": "long",
            "DEFAULT": 0,
            "VALUES": [
                0,
                1,
                2
            ],
            "LABELS": [
                "Green",
                "Blue",
                "Red"
            ]
        }
    ]
}*/
void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    // dominance of the key channel over the other two
    float k = Color == 0 ? c.g - max(c.r, c.b) : (Color == 1 ? c.b - max(c.r, c.g) : c.r - max(c.g, c.b));
    float thresh = 1.0 - Strength;
    float a = 1.0 - smoothstep(thresh * 0.5, thresh * 0.5 + max(0.001, (1.0 - Falloff) * 0.5), k);
    vec3 rgb = c.rgb;
    // despill
    if (Color == 0) rgb.g = min(rgb.g, max(rgb.r, rgb.b));
    else if (Color == 1) rgb.b = min(rgb.b, max(rgb.r, rgb.g));
    else rgb.r = min(rgb.r, max(rgb.g, rgb.b));
    gl_FragColor = vec4(mix(c.rgb, rgb, 1.0 - a), c.a * a);
}
