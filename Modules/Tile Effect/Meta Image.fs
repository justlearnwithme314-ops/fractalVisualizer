/*{
    "DESCRIPTION": "Mosaic of small copies of the image, tinted by each cell",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Tile Effect"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Cell_size",
            "TYPE": "float",
            "DEFAULT": 0.125,
            "MIN": 0.01,
            "MAX": 1.0
        },
        {
            "NAME": "Zoom_tile",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.1,
            "MAX": 4.0
        },
        {
            "NAME": "Mix",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Mode",
            "TYPE": "long",
            "DEFAULT": 0,
            "VALUES": [
                0,
                1,
                2
            ],
            "LABELS": [
                "Multiply",
                "Mix",
                "Add"
            ]
        }
    ]
}*/
void main() {
    vec2 grid = vec2(RENDERSIZE.x / RENDERSIZE.y, 1.0) / Cell_size;
    vec2 cell = floor(isf_FragNormCoord * grid);
    vec2 f = fract(isf_FragNormCoord * grid);
    vec4 cellColor = IMG_NORM_PIXEL(inputImage, (cell + 0.5) / grid);
    vec4 tile = IMG_NORM_PIXEL(inputImage, mod((f - 0.5) / Zoom_tile + 0.5, 1.0));
    vec3 r = Mode == 0 ? tile.rgb * cellColor.rgb * 1.5 : (Mode == 1 ? mix(tile.rgb, cellColor.rgb, 0.5) : tile.rgb + cellColor.rgb - 0.5);
    gl_FragColor = vec4(mix(cellColor.rgb, clamp(r, 0.0, 1.0), Mix), cellColor.a);
}
