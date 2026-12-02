/*{
    "DESCRIPTION": "Noisy blur along a direction (Angle 0..1 = 0..360 degrees)",
    "ISFVSN": "2",
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Amount",
            "TYPE": "float",
            "DEFAULT": 0.2,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Angle",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        }
    ]
}*/
float hash(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }
void main() {
    vec2 uv = isf_FragNormCoord;
    float a = Angle * 6.2831853;
    vec2 dir = vec2(cos(a), sin(a)) * Amount * 0.1;
    vec4 acc = vec4(0.0);
    for (int i = 0; i < 12; i++) {
        float r = hash(uv * 731.7 + float(i) * 1.37 + floor(TIME * 30.0)) - 0.5;
        acc += IMG_NORM_PIXEL(inputImage, uv + dir * r * 2.0);
    }
    gl_FragColor = acc / 12.0;
}
