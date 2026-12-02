/*{
    "DESCRIPTION": "Stretches the pixels at a box's edges outwards or inwards",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Stylize"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Left Edge",
            "TYPE": "float",
            "DEFAULT": 0.25,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Right Edge",
            "TYPE": "float",
            "DEFAULT": 0.75,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Bottom Edge",
            "TYPE": "float",
            "DEFAULT": 0.25,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Top Edge",
            "TYPE": "float",
            "DEFAULT": 0.75,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Horizontal Bleed",
            "TYPE": "bool",
            "DEFAULT": true
        },
        {
            "NAME": "Vertical Bleed",
            "TYPE": "bool",
            "DEFAULT": true
        },
        {
            "NAME": "Inside Bleed",
            "TYPE": "bool",
            "DEFAULT": true
        },
        {
            "NAME": "Outside Bleed",
            "TYPE": "bool",
            "DEFAULT": true
        }
    ]
}*/
void main() {
    vec2 uv = isf_FragNormCoord;
    bool inside = uv.x > Left_Edge && uv.x < Right_Edge && uv.y > Bottom_Edge && uv.y < Top_Edge;
    vec2 q = uv;
    if ((inside && Inside_Bleed) || (!inside && Outside_Bleed)) {
        if (Horizontal_Bleed) q.x = inside ? (uv.x < 0.5 * (Left_Edge + Right_Edge) ? Left_Edge : Right_Edge) : clamp(uv.x, Left_Edge, Right_Edge);
        if (Vertical_Bleed) q.y = inside ? (uv.y < 0.5 * (Bottom_Edge + Top_Edge) ? Bottom_Edge : Top_Edge) : clamp(uv.y, Bottom_Edge, Top_Edge);
        if (inside && Horizontal_Bleed && Vertical_Bleed) q = uv;
    }
    gl_FragColor = IMG_NORM_PIXEL(inputImage, q);
}
