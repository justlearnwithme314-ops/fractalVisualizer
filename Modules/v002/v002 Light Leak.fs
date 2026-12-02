/*{
    "DESCRIPTION": "Warm light leaking in from an edge",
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
            "NAME": "Amount",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "LeakLength",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Angle",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        }
    ]
}*/
mat2 rot(float a) { float c = cos(a), s = sin(a); return mat2(c, -s, s, c); }

void main() {
    vec4 c = IMG_THIS_PIXEL(inputImage);
    vec2 p = rot(Angle * 6.2831853) * (isf_FragNormCoord - 0.5);
    float d = clamp((p.x + 0.5) / max(LeakLength, 0.01), 0.0, 1.0);
    vec3 leak = mix(vec3(1.0, 0.45, 0.1), vec3(1.0, 0.9, 0.4), d) * (1.0 - d) * (0.8 + 0.2 * sin(TIME + p.y * 4.0));
    gl_FragColor = vec4(clamp(c.rgb + leak * Amount, 0.0, 1.0), c.a);
}
