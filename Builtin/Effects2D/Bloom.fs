/*{
    "DESCRIPTION": "Multi-pass GPU bloom glow",
    "ISFVSN": "2",
    "INPUTS": [
        { "NAME": "inputImage", "TYPE": "image" },
        { "NAME": "Threshold", "TYPE": "float", "DEFAULT": 0.55, "MIN": 0.0, "MAX": 1.5 },
        { "NAME": "Knee", "TYPE": "float", "DEFAULT": 0.25, "MIN": 0.01, "MAX": 1.0 },
        { "NAME": "Intensity", "TYPE": "float", "DEFAULT": 1.2, "MIN": 0.0, "MAX": 4.0 },
        { "NAME": "Radius", "TYPE": "float", "DEFAULT": 3.0, "MIN": 0.25, "MAX": 10.0 },
        { "NAME": "Tint", "TYPE": "color", "DEFAULT": [1.0, 1.0, 1.0, 1.0] }
    ],
    "PASSES": [
        { "TARGET": "bright", "WIDTH": "floor($WIDTH/2.0)", "HEIGHT": "floor($HEIGHT/2.0)" },
        { "TARGET": "blurH",  "WIDTH": "floor($WIDTH/4.0)", "HEIGHT": "floor($HEIGHT/4.0)" },
        { "TARGET": "blurV",  "WIDTH": "floor($WIDTH/4.0)", "HEIGHT": "floor($HEIGHT/4.0)" },
        {}
    ]
}*/
void main() {
    vec2 uv = isf_FragNormCoord;
    if (PASSINDEX == 0) {
        vec4 c = IMG_NORM_PIXEL(inputImage, uv);
        float br = max(c.r, max(c.g, c.b));
        float soft = clamp((br - Threshold + Knee) / (2.0 * Knee), 0.0, 1.0);
        soft = soft * soft * (3.0 - 2.0 * soft);
        float contrib = max(br - Threshold, 0.0) + soft * Knee * 0.5;
        float w = br > 1e-4 ? contrib / br : 0.0;
        gl_FragColor = vec4(c.rgb * w, 1.0);
    } else if (PASSINDEX == 1) {
        vec2 px = vec2(Radius / max(1.0, RENDERSIZE.x), 0.0);
        float w[5] = float[5](0.227027, 0.1945946, 0.1216216, 0.054054, 0.016216);
        vec3 sum = IMG_NORM_PIXEL(bright, uv).rgb * w[0];
        for (int i = 1; i < 5; i++) {
            sum += IMG_NORM_PIXEL(bright, uv + px * float(i)).rgb * w[i];
            sum += IMG_NORM_PIXEL(bright, uv - px * float(i)).rgb * w[i];
        }
        gl_FragColor = vec4(sum, 1.0);
    } else if (PASSINDEX == 2) {
        vec2 px = vec2(0.0, Radius / max(1.0, RENDERSIZE.y));
        float w[5] = float[5](0.227027, 0.1945946, 0.1216216, 0.054054, 0.016216);
        vec3 sum = IMG_NORM_PIXEL(blurH, uv).rgb * w[0];
        for (int i = 1; i < 5; i++) {
            sum += IMG_NORM_PIXEL(blurH, uv + px * float(i)).rgb * w[i];
            sum += IMG_NORM_PIXEL(blurH, uv - px * float(i)).rgb * w[i];
        }
        gl_FragColor = vec4(sum, 1.0);
    } else {
        vec4 src = IMG_NORM_PIXEL(inputImage, uv);
        vec3 bloom = IMG_NORM_PIXEL(blurV, uv).rgb * Tint.rgb * Intensity;
        gl_FragColor = vec4(src.rgb + bloom, src.a);
    }
}
