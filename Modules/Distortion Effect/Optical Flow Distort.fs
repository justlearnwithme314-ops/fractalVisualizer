/*{
    "DESCRIPTION": "Displaces the image along its own motion",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Distortion Effect"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "TYPE": "image"
        },
        {
            "NAME": "Distortion Amount",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 4.0
        },
        {
            "NAME": "Flow Persistence",
            "TYPE": "float",
            "DEFAULT": 0.98,
            "MIN": 0.0,
            "MAX": 0.999
        },
        {
            "NAME": "Scale",
            "TYPE": "float",
            "DEFAULT": 2.0,
            "MIN": 0.5,
            "MAX": 10.0
        },
        {
            "NAME": "Offset",
            "TYPE": "float",
            "DEFAULT": 0.1,
            "MIN": 0.001,
            "MAX": 1.0
        },
        {
            "NAME": "Noise Removal",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 4.0
        }
    ],
    "PASSES": [
        {
            "TARGET": "flow",
            "PERSISTENT": true,
            "FLOAT": true
        },
        {
            "TARGET": "lastFrame",
            "PERSISTENT": true,
            "FLOAT": false
        },
        {}
    ]
}*/
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

// Lucas-Kanade style flow estimate between current and previous frames
vec2 flowAt(sampler2D cur, sampler2D prev, vec2 uv, float scale, float offset) {
    vec2 px = scale / RENDERSIZE;
    float dx = luma(texture(cur, uv + vec2(px.x, 0.0)).rgb) - luma(texture(cur, uv - vec2(px.x, 0.0)).rgb)
             + luma(texture(prev, uv + vec2(px.x, 0.0)).rgb) - luma(texture(prev, uv - vec2(px.x, 0.0)).rgb);
    float dy = luma(texture(cur, uv + vec2(0.0, px.y)).rgb) - luma(texture(cur, uv - vec2(0.0, px.y)).rgb)
             + luma(texture(prev, uv + vec2(0.0, px.y)).rgb) - luma(texture(prev, uv - vec2(0.0, px.y)).rgb);
    float dt = luma(texture(cur, uv).rgb) - luma(texture(prev, uv).rgb);
    vec2 grad = vec2(dx, dy);
    return -dt * grad / (dot(grad, grad) + offset);
}

void main() {
    vec2 uv = isf_FragNormCoord;
    if (PASSINDEX == 0) {
        vec2 f = flowAt(inputImage, lastFrame, uv, Scale, Offset);
        if (length(f) < Noise_Removal * 0.02) f = vec2(0.0);
        vec2 prevFlow = IMG_THIS_PIXEL(flow).xy;
        gl_FragColor = vec4(mix(f, prevFlow, Flow_Persistence), 0.0, 1.0);
    } else if (PASSINDEX == 1) {
        gl_FragColor = IMG_THIS_PIXEL(inputImage);
    } else {
        vec2 f = IMG_THIS_PIXEL(flow).xy;
        gl_FragColor = IMG_NORM_PIXEL(inputImage, uv - f * Distortion_Amount * 0.05);
    }
}
