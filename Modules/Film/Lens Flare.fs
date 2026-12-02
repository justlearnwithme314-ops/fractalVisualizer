/*{
    "DESCRIPTION": "Ghosts, halo and chromatic distortion from bright areas",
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
            "DEFAULT": -0.67,
            "MIN": -1.0,
            "MAX": 0.0
        },
        {
            "NAME": "Scale",
            "TYPE": "float",
            "DEFAULT": 1.25,
            "MIN": 0.0,
            "MAX": 8.0
        },
        {
            "NAME": "Source Gain",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 4.0
        },
        {
            "NAME": "Chromatic Distortion",
            "TYPE": "color",
            "DEFAULT": [
                0.75,
                0.875,
                1.0,
                0.75
            ]
        },
        {
            "NAME": "Ghosts",
            "TYPE": "float",
            "DEFAULT": 3.0,
            "MIN": 1.0,
            "MAX": 16.0
        },
        {
            "NAME": "Ghost Dispersal",
            "TYPE": "float",
            "DEFAULT": 0.25,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Lens Color",
            "TYPE": "color",
            "DEFAULT": [
                0.67,
                0.5,
                0.75,
                1.0
            ]
        },
        {
            "NAME": "Halo Width",
            "TYPE": "float",
            "DEFAULT": 0.33,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Dirt",
            "TYPE": "float",
            "DEFAULT": 0.25,
            "MIN": 0.0,
            "MAX": 1.0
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
        }
    ]
}*/
float hash12(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.x + p3.y) * p3.z); }
vec2 hash22(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * vec3(0.1031, 0.1030, 0.0973)); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.xx + p3.yz) * p3.zy); }
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash12(i), hash12(i + vec2(1, 0)), u.x), mix(hash12(i + vec2(0, 1)), hash12(i + vec2(1, 1)), u.x), u.y);
}

vec3 chroma(vec2 uv, vec2 dir) {
    vec3 d = (Chromatic_Distortion.rgb - 0.875) * 0.05 * Chromatic_Distortion.a;
    return vec3(IMG_NORM_PIXEL(inputImage, uv + dir * d.r).r, IMG_NORM_PIXEL(inputImage, uv + dir * d.g).g, IMG_NORM_PIXEL(inputImage, uv + dir * d.b).b);
}
void main() {
    vec2 uv = isf_FragNormCoord;
    vec2 flip = vec2(1.0) - uv + (Center - 0.5);
    vec2 dir = (vec2(0.5) - flip) * Ghost_Dispersal;
    vec3 acc = vec3(0.0);
    for (int i = 0; i < 16; i++) {
        if (float(i) >= Ghosts) break;
        vec2 o = fract(flip + dir * float(i));
        float w = pow(max(1.0 - length(vec2(0.5) - o) / 0.7071, 0.0), 6.0);
        acc += max(chroma(o, normalize(dir + 1e-5)) + Bias, 0.0) * Scale * w;
    }
    vec2 halo = flip + normalize(vec2(0.5) - flip + 1e-5) * Halo_Width;
    acc += max(chroma(halo, normalize(dir + 1e-5)) + Bias, 0.0) * Scale * pow(max(1.0 - length(vec2(0.5) - fract(halo)) / 0.7071, 0.0), 5.0);
    acc *= Lens_Color.rgb * (1.0 + Dirt * (vnoise(uv * 40.0) - 0.5) * 2.0);
    vec4 c = IMG_THIS_PIXEL(inputImage);
    gl_FragColor = vec4(clamp(c.rgb * Source_Gain + acc, 0.0, 1.0), c.a);
}
