/*{
    "DESCRIPTION": "Rotate around the center (Angle 0..1 = 0..360 degrees)",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Geometry Adjustment"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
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
    float aspect = RENDERSIZE.x / RENDERSIZE.y;
    vec2 p = rot(Angle * 6.2831853) * ((isf_FragNormCoord - 0.5) * vec2(aspect, 1.0));
    vec2 uv = p / vec2(aspect, 1.0) + 0.5;
    gl_FragColor = any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0))) ? vec4(0.0) : IMG_NORM_PIXEL(inputImage, uv);
}
