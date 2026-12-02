/*{
    "DESCRIPTION": "Wraps the image around a sphere",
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
            "NAME": "Image Scale",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.01,
            "MAX": 4.0
        },
        {
            "NAME": "Radius Scale",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.1,
            "MAX": 4.0
        },
        {
            "NAME": "Rotate",
            "TYPE": "point2D",
            "DEFAULT": [
                0.0,
                0.0
            ],
            "MIN": [
                -1.0,
                -1.0
            ],
            "MAX": [
                1.0,
                1.0
            ]
        }
    ]
}*/
void main() {
    vec2 p = (isf_FragNormCoord - 0.5) * vec2(RENDERSIZE.x / RENDERSIZE.y, 1.0) * 2.0 / Radius_Scale;
    float r2 = dot(p, p);
    if (r2 > 1.0) { gl_FragColor = vec4(0.0); return; }
    vec3 n = vec3(p, sqrt(1.0 - r2));
    float lon = atan(n.x, n.z) / 6.2831853 + Rotate.x * 0.5;
    float lat = asin(n.y) / 3.14159265 + Rotate.y * 0.5;
    vec2 uv = fract(vec2(lon, lat) / Image_Scale + 0.5);
    gl_FragColor = IMG_NORM_PIXEL(inputImage, uv);
}
