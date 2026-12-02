/*{
    "DESCRIPTION": "Analog TV distortion, noise and scanlines",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Glitch"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "NoiseLevel",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Distortion1",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 10.0
        },
        {
            "NAME": "Distortion2",
            "TYPE": "float",
            "DEFAULT": 5.0,
            "MIN": 0.0,
            "MAX": 10.0
        },
        {
            "NAME": "Speed",
            "TYPE": "float",
            "DEFAULT": 0.3,
            "MIN": 0.0,
            "MAX": 2.0
        },
        {
            "NAME": "Scroll",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": -1.0,
            "MAX": 1.0
        },
        {
            "NAME": "ScanLineThickness",
            "TYPE": "float",
            "DEFAULT": 25.0,
            "MIN": 1.0,
            "MAX": 200.0
        },
        {
            "NAME": "ScanLineIntensity",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "ScanLineOffset",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "SpeedM",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 10.0,
            "LABEL": "Speed (M)"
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

void main() {
    vec2 uv = isf_FragNormCoord;
    float t = TIME * SpeedM;
    float ty = t * Speed;
    float yt = uv.y - ty;
    float offset = vnoise(vec2(yt * 3.0, 0.0)) * 0.2;
    offset = offset * Distortion1 * offset * Distortion1 * offset;
    offset += vnoise(vec2(yt * 50.0, 0.0)) * Distortion2 * 0.001;
    vec2 q = vec2(fract(uv.x + offset), fract(uv.y - Scroll));
    vec4 c = IMG_NORM_PIXEL(inputImage, q);
    float n = hash12(gl_FragCoord.xy + fract(t) * 1000.0);
    c.rgb = mix(c.rgb, vec3(n), NoiseLevel * 0.3);
    float sl = sin((uv.y + ScanLineOffset) * ScanLineThickness * 6.2831853) * 0.5 + 0.5;
    c.rgb *= 1.0 - ScanLineIntensity * sl * 0.5;
    gl_FragColor = c;
}
