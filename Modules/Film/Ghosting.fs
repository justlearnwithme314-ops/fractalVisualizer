/*{
    "DESCRIPTION": "Lens ghosts of the bright areas",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Film"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Bias",
            "TYPE": "float",
            "DEFAULT": -0.5,
            "MIN": -1.0,
            "MAX": 0.0
        },
        {
            "NAME": "Scale",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 4.0
        },
        {
            "NAME": "Ghosts",
            "TYPE": "float",
            "DEFAULT": 5.0,
            "MIN": 1.0,
            "MAX": 16.0
        },
        {
            "NAME": "Ghost Dispersal",
            "TYPE": "float",
            "DEFAULT": 0.0125,
            "MIN": 0.0,
            "MAX": 0.5
        },
        {
            "NAME": "Additive Mode",
            "TYPE": "bool",
            "DEFAULT": true
        },
        {
            "NAME": "Direction",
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
            "NAME": "Lens Color",
            "TYPE": "color",
            "DEFAULT": [
                0.9,
                0.8,
                0.7,
                1.0
            ]
        }
    ]
}*/
vec3 ghostSample(vec2 uv, vec2 dir, float disp, float bias, float scale) {
    vec3 acc = vec3(0.0);
    for (int i = 0; i < 16; i++) {
        if (float(i) >= Ghosts) break;
        vec2 o = fract(uv + dir * disp * float(i + 1));
        float w = pow(1.0 - length(vec2(0.5) - o) / 0.7071, 4.0);
        acc += max(IMG_NORM_PIXEL(inputImage, o).rgb + bias, 0.0) * scale * w;
    }
    return acc;
}

void main() {
    vec2 uv = isf_FragNormCoord;
    vec2 dir = (Direction - uv) ;
    vec3 g = ghostSample(uv, dir, Ghost_Dispersal * 8.0, Bias, Scale) * Lens_Color.rgb;
    vec4 c = IMG_THIS_PIXEL(inputImage);
    gl_FragColor = Additive_Mode ? vec4(clamp(c.rgb + g, 0.0, 1.0), c.a) : vec4(clamp(g, 0.0, 1.0), 1.0);
}
