/*{
    "DESCRIPTION": "Star shape",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Generator"
    ],
    "INPUTS": [
        {
            "NAME": "Points",
            "TYPE": "float",
            "DEFAULT": 5.0,
            "MIN": 2.0,
            "MAX": 32.0
        },
        {
            "NAME": "Size",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 2.0
        },
        {
            "NAME": "Inner Radius",
            "TYPE": "float",
            "DEFAULT": 0.4,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Rotation",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Color",
            "TYPE": "color",
            "DEFAULT": [
                1,
                1,
                1,
                1
            ]
        }
    ]
}*/
void main() {
    vec2 p = (isf_FragNormCoord - 0.5) * vec2(RENDERSIZE.x / RENDERSIZE.y, 1.0) / max(Size, 0.001);
    float n = floor(Points);
    float a = atan(p.x, p.y) + Rotation * 6.2831853;
    float seg = 3.14159265 / n;
    float f = abs(mod(a, 2.0 * seg) - seg) / seg;
    float r = mix(Inner_Radius * 0.5, 0.5, f);
    float inside = 1.0 - smoothstep(r - 0.004, r + 0.004, length(p) * (1.0 + (1.0 - f) * 0.0));
    gl_FragColor = vec4(Color.rgb, Color.a * inside);
}
