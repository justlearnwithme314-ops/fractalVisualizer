/*{
    "DESCRIPTION": "Keystone: different widths at top and bottom",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Distortion Effect"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Top Width",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 4.0
        },
        {
            "NAME": "Bottom Width",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 4.0
        },
        {
            "NAME": "Height",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 4.0
        }
    ]
}*/
void main() {
    vec2 uv = isf_FragNormCoord;
    float y = (uv.y - 0.5) / max(Height, 0.001) + 0.5;
    float w = mix(Bottom_Width, Top_Width, clamp(y, 0.0, 1.0));
    float x = (uv.x - 0.5) / max(w, 0.001) + 0.5;
    vec2 q = vec2(x, y);
    gl_FragColor = any(lessThan(q, vec2(0.0))) || any(greaterThan(q, vec2(1.0))) ? vec4(0.0) : IMG_NORM_PIXEL(inputImage, q);
}
