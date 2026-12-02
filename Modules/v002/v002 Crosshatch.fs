/*{
    "DESCRIPTION": "Pen crosshatch drawing",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "v002"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Invert",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Separation",
            "TYPE": "float",
            "DEFAULT": 0.25,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Greyscale",
            "TYPE": "float",
            "DEFAULT": 0.75,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Thickness",
            "TYPE": "float",
            "DEFAULT": 0.75,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Front",
            "TYPE": "color",
            "DEFAULT": [
                0.5,
                0.0,
                0.25,
                1.0
            ]
        },
        {
            "NAME": "Back",
            "TYPE": "color",
            "DEFAULT": [
                0.2,
                0.75,
                0.5,
                1.0
            ]
        }
    ]
}*/
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    float l = mix(luma(c.rgb), 1.0 - luma(c.rgb), Invert);
    float sp = mix(4.0, 20.0, Separation);
    vec2 f = gl_FragCoord.xy;
    float th = mix(0.5, 3.0, Thickness);
    float ink = 0.0;
    if (l < 1.00) ink = max(ink, step(mod(f.x + f.y, sp), th));
    if (l < 0.75) ink = max(ink, step(mod(f.x - f.y, sp), th));
    if (l < 0.50) ink = max(ink, step(mod(f.x + f.y - sp * 0.5, sp), th));
    if (l < 0.30) ink = max(ink, step(mod(f.x - f.y - sp * 0.5, sp), th));
    vec3 back = mix(Back.rgb, c.rgb, 1.0 - Greyscale);
    gl_FragColor = vec4(mix(back, Front.rgb, ink), c.a);
}
