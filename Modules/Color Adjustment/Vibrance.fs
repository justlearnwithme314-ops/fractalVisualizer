/*{
    "DESCRIPTION": "Boosts muted colors more than saturated ones",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Color Adjustment"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Vibrance",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": -1.0,
            "MAX": 1.0
        }
    ]
}*/
void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    float mx = max(c.r, max(c.g, c.b));
    float avg = (c.r + c.g + c.b) / 3.0;
    float amt = (mx - avg) * (-3.0 * Vibrance);
    gl_FragColor = vec4(clamp(mix(c.rgb, vec3(mx), amt), 0.0, 1.0), c.a);
}
