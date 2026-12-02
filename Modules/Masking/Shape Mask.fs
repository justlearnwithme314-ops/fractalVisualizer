/*{
    "DESCRIPTION": "Masks the image with a shape",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Masking"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Mask Shape Mode",
            "TYPE": "long",
            "DEFAULT": 1,
            "VALUES": [
                0,
                1,
                2,
                3
            ],
            "LABELS": [
                "Rectangle",
                "Triangle",
                "Circle",
                "Diamond"
            ]
        },
        {
            "NAME": "Shape Width",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 2.0
        },
        {
            "NAME": "Shape Height",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 2.0
        },
        {
            "NAME": "Center",
            "TYPE": "point2D",
            "DEFAULT": [
                0.5,
                0.5
            ],
            "MIN": [
                0.0,
                0.0
            ],
            "MAX": [
                1.0,
                1.0
            ]
        },
        {
            "NAME": "Invert Mask",
            "TYPE": "bool",
            "DEFAULT": false
        },
        {
            "NAME": "Horizontal Repeat",
            "TYPE": "long",
            "DEFAULT": 0,
            "VALUES": [
                0,
                1,
                2,
                3,
                4,
                5
            ],
            "LABELS": [
                "1",
                "2",
                "3",
                "4",
                "6",
                "8"
            ]
        },
        {
            "NAME": "Vertical Repeat",
            "TYPE": "long",
            "DEFAULT": 0,
            "VALUES": [
                0,
                1,
                2,
                3,
                4,
                5
            ],
            "LABELS": [
                "1",
                "2",
                "3",
                "4",
                "6",
                "8"
            ]
        },
        {
            "NAME": "Apply Mask",
            "TYPE": "long",
            "DEFAULT": 0,
            "VALUES": [
                0,
                1
            ],
            "LABELS": [
                "Apply Mask",
                "Show Mask"
            ]
        }
    ]
}*/
float repN(int i) { return i == 0 ? 1.0 : i == 1 ? 2.0 : i == 2 ? 3.0 : i == 3 ? 4.0 : i == 4 ? 6.0 : 8.0; }
void main() {
    vec2 uv = isf_FragNormCoord;
    vec2 rep = vec2(repN(Horizontal_Repeat), repN(Vertical_Repeat));
    vec2 q = fract(uv * rep) - (Center - 0.5) - 0.5;
    vec2 s = vec2(Shape_Width, Shape_Height) * 0.5;
    float inside;
    if (Mask_Shape_Mode == 0) inside = step(abs(q.x), s.x) * step(abs(q.y), s.y);
    else if (Mask_Shape_Mode == 1) { vec2 t = q / max(s, 0.001); inside = step(-1.0, t.y) * step(abs(t.x) * 2.0 - 1.0, -t.y); }
    else if (Mask_Shape_Mode == 2) inside = step(length(q / max(s, 0.001)), 1.0);
    else inside = step(abs(q.x / max(s.x, 0.001)) + abs(q.y / max(s.y, 0.001)), 1.0);
    if (Invert_Mask) inside = 1.0 - inside;
    vec4 c = IMG_THIS_PIXEL(inputImage);
    gl_FragColor = Apply_Mask == 1 ? vec4(vec3(inside), 1.0) : vec4(c.rgb, c.a * inside);
}
