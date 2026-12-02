/*{
    "DESCRIPTION": "Night-city glow from edges and bright spots",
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
            "NAME": "BlurAmount",
            "TYPE": "float",
            "DEFAULT": 4.0,
            "MIN": 0.0,
            "MAX": 50.0
        },
        {
            "NAME": "Intensity",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 4.0
        },
        {
            "NAME": "EdgeIntensity",
            "TYPE": "float",
            "DEFAULT": 15.0,
            "MIN": 0.0,
            "MAX": 50.0
        },
        {
            "NAME": "EdgeThreshold",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "ErodeIntensity",
            "TYPE": "float",
            "DEFAULT": 0.25,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "ErodeRadius",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 10.0
        }
    ],
    "PASSES": [
        {
            "TARGET": "edges"
        },
        {
            "TARGET": "blurH",
            "WIDTH": "floor($WIDTH/2.0)",
            "HEIGHT": "floor($HEIGHT/2.0)"
        },
        {
            "TARGET": "blurV",
            "WIDTH": "floor($WIDTH/2.0)",
            "HEIGHT": "floor($HEIGHT/2.0)"
        },
        {}
    ]
}*/
vec4 blur9(sampler2D tex, vec2 uv, vec2 dir) {
    vec4 c = texture(tex, uv) * 0.2270270270;
    c += texture(tex, uv + dir * 1.3846153846) * 0.3162162162;
    c += texture(tex, uv - dir * 1.3846153846) * 0.3162162162;
    c += texture(tex, uv + dir * 3.2307692308) * 0.0702702703;
    c += texture(tex, uv - dir * 3.2307692308) * 0.0702702703;
    return c;
}

float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

float sobel(vec2 uv, vec2 px) {
    float tl = luma(IMG_NORM_PIXEL(inputImage, uv + vec2(-px.x, px.y)).rgb), t = luma(IMG_NORM_PIXEL(inputImage, uv + vec2(0.0, px.y)).rgb);
    float tr = luma(IMG_NORM_PIXEL(inputImage, uv + px).rgb), l = luma(IMG_NORM_PIXEL(inputImage, uv - vec2(px.x, 0.0)).rgb);
    float r = luma(IMG_NORM_PIXEL(inputImage, uv + vec2(px.x, 0.0)).rgb), bl = luma(IMG_NORM_PIXEL(inputImage, uv - px).rgb);
    float b = luma(IMG_NORM_PIXEL(inputImage, uv - vec2(0.0, px.y)).rgb), br = luma(IMG_NORM_PIXEL(inputImage, uv + vec2(px.x, -px.y)).rgb);
    float gx = -tl - 2.0 * l - bl + tr + 2.0 * r + br;
    float gy = -tl - 2.0 * t - tr + bl + 2.0 * b + br;
    return length(vec2(gx, gy));
}

void main() {
    vec2 uv = isf_FragNormCoord;
    float s = BlurAmount / 12.0;
    if (PASSINDEX == 0) {
        float e = max(sobel(uv, ErodeRadius / RENDERSIZE) * EdgeIntensity * 0.1 - EdgeThreshold, 0.0);
        vec4 c = IMG_THIS_PIXEL(inputImage);
        gl_FragColor = vec4(c.rgb * clamp(e, 0.0, 1.0), 1.0);
        return;
    }
    if (PASSINDEX == 1) { gl_FragColor = blur9(edges, uv, vec2(s / RENDERSIZE.x, 0.0)); return; }
    if (PASSINDEX == 2) { gl_FragColor = blur9(blurH, uv, vec2(0.0, s / RENDERSIZE.y)); return; }
    vec4 c = IMG_THIS_PIXEL(inputImage);
    vec4 glow = IMG_NORM_PIXEL(blurV, uv);
    gl_FragColor = vec4(clamp(c.rgb * (1.0 - ErodeIntensity) + glow.rgb * Intensity * 3.0 + IMG_THIS_PIXEL(edges).rgb, 0.0, 1.0), c.a);
}
