/*{
    "DESCRIPTION": "Zoom blur from the center",
    "ISFVSN": "2",
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Distance",
            "TYPE": "float",
            "DEFAULT": 0.25,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Density",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        }
    ]
}*/
void main() {
    vec2 uv = isf_FragNormCoord;
    vec2 dir = uv - 0.5;
    int n = int(mix(4.0, 48.0, Density));
    vec4 acc = vec4(0.0);
    float wsum = 0.0;
    for (int i = 0; i < 48; i++) {
        if (i >= n) break;
        float t = float(i) / float(max(n - 1, 1));
        float w = 1.0 - t * 0.5;
        acc += IMG_NORM_PIXEL(inputImage, 0.5 + dir * (1.0 - Distance * t)) * w;
        wsum += w;
    }
    gl_FragColor = acc / wsum;
}
