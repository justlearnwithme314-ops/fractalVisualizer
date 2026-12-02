/*{
    "DESCRIPTION": "Worn VHS tape: wobbling scanlines, color bleed and grain",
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
            "NAME": "AutoScan",
            "TYPE": "bool",
            "DEFAULT": true
        },
        {
            "NAME": "XScanline",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "XScanline2",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "YScanline",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "XScanlineSize",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "XScanlineSize2",
            "TYPE": "float",
            "DEFAULT": 0.25,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "YScanlineAmount",
            "TYPE": "float",
            "DEFAULT": 0.25,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "GrainLevel",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "ScanFollow",
            "TYPE": "bool",
            "DEFAULT": true
        },
        {
            "NAME": "AnalogDistort",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 4.0
        },
        {
            "NAME": "BleedAmount",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 4.0
        },
        {
            "NAME": "BleedDistort",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 2.0
        },
        {
            "NAME": "BleedRange",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 4.0
        },
        {
            "NAME": "ColorBleedL",
            "TYPE": "color",
            "DEFAULT": [
                0.8,
                0.0,
                0.4,
                1.0
            ]
        },
        {
            "NAME": "ColorBleedC",
            "TYPE": "color",
            "DEFAULT": [
                0.0,
                0.5,
                0.75,
                1.0
            ]
        },
        {
            "NAME": "ColorBleedR",
            "TYPE": "color",
            "DEFAULT": [
                0.8,
                0.0,
                0.4,
                1.0
            ]
        },
        {
            "NAME": "Speed",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 10.0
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
    float t = TIME * Speed;
    float xs1 = AutoScan ? fract(t * 0.13) : XScanline;
    float xs2 = AutoScan ? fract(t * 0.07 + 0.5) : XScanline2;
    float band1 = 1.0 - smoothstep(0.0, XScanlineSize * 0.05 + 0.001, abs(uv.y - xs1));
    float band2 = 1.0 - smoothstep(0.0, XScanlineSize2 * 0.05 + 0.001, abs(uv.y - xs2));
    float shift = (band1 + band2) * (vnoise(vec2(uv.y * 80.0, t * 5.0)) - 0.5) * 0.1 * AnalogDistort;
    shift += (vnoise(vec2(uv.y * 10.0, t)) - 0.5) * 0.004 * AnalogDistort;
    float ys = ScanFollow ? fract(uv.y + (AutoScan ? t * 0.02 : YScanline) * YScanlineAmount) : uv.y;
    vec2 q = vec2(fract(uv.x + shift), ys);
    float bd = BleedDistort * 0.01 * BleedRange;
    vec3 l = IMG_NORM_PIXEL(inputImage, q - vec2(bd, 0.0)).rgb * ColorBleedL.rgb;
    vec3 c = IMG_NORM_PIXEL(inputImage, q).rgb;
    vec3 r = IMG_NORM_PIXEL(inputImage, q + vec2(bd, 0.0)).rgb * ColorBleedR.rgb;
    vec3 bleed = (l + r) * 0.5 + c * ColorBleedC.rgb * 0.5;
    vec3 col = mix(c, max(c, bleed), clamp(BleedAmount * 0.3, 0.0, 1.0));
    col += (hash12(gl_FragCoord.xy + floor(t * 30.0)) - 0.5) * GrainLevel * 0.5;
    gl_FragColor = vec4(clamp(col, 0.0, 1.0), IMG_THIS_PIXEL(inputImage).a);
}
