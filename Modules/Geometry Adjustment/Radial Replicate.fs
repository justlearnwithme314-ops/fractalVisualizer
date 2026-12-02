/*{
    "DESCRIPTION": "Repeats a wedge of the image around the center",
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
            "NAME": "Post Rotate Angle",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Number Of Divisions",
            "TYPE": "float",
            "DEFAULT": 12.0,
            "MIN": 1.0,
            "MAX": 64.0
        },
        {
            "NAME": "Pre Rotate Angle",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Radius Start",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Radius End",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 2.0
        }
    ]
}*/
void main() {
    float aspect = RENDERSIZE.x / RENDERSIZE.y;
    vec2 p = (isf_FragNormCoord - 0.5) * vec2(aspect, 1.0);
    float r = length(p);
    if (r < Radius_Start * 0.5 || r > Radius_End * 0.5 * aspect) { gl_FragColor = vec4(0.0); return; }
    float seg = 6.2831853 / floor(Number_Of_Divisions);
    float a = mod(atan(p.y, p.x) + Post_Rotate_Angle * 6.2831853, seg) + Pre_Rotate_Angle * 6.2831853;
    vec2 q = vec2(cos(a), sin(a)) * r;
    gl_FragColor = IMG_NORM_PIXEL(inputImage, q / vec2(aspect, 1.0) + 0.5);
}
