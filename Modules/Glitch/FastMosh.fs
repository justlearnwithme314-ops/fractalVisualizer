/*{
    "DESCRIPTION": "Datamosh-like smearing of moving areas",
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
            "NAME": "Update_keyframe",
            "TYPE": "bool",
            "DEFAULT": true
        },
        {
            "NAME": "Update_rate",
            "TYPE": "float",
            "DEFAULT": 0.95,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Sharpen",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 4.0
        },
        {
            "NAME": "Blur",
            "TYPE": "float",
            "DEFAULT": 0.25,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Posterize",
            "TYPE": "float",
            "DEFAULT": 0.25,
            "MIN": 0.0,
            "MAX": 1.0
        }
    ],
    "PASSES": [
        {
            "TARGET": "mosh",
            "PERSISTENT": true,
            "FLOAT": false
        },
        {}
    ]
}*/
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

void main() {
    vec2 uv = isf_FragNormCoord;
    vec4 c = IMG_THIS_PIXEL(inputImage);
    if (PASSINDEX == 0) {
        vec2 px = 1.0 / RENDERSIZE;
        float dx = luma(IMG_NORM_PIXEL(inputImage, uv + vec2(px.x, 0)).rgb) - luma(IMG_NORM_PIXEL(inputImage, uv - vec2(px.x, 0)).rgb);
        float dy = luma(IMG_NORM_PIXEL(inputImage, uv + vec2(0, px.y)).rgb) - luma(IMG_NORM_PIXEL(inputImage, uv - vec2(0, px.y)).rgb);
        float levels = mix(64.0, 4.0, Posterize);
        vec2 motion = floor(vec2(dx, dy) * levels) / levels * Sharpen * 0.02;
        vec4 prev = IMG_NORM_PIXEL(mosh, uv - motion);
        vec4 blurred = 0.25 * (IMG_NORM_PIXEL(mosh, uv + px * 2.0) + IMG_NORM_PIXEL(mosh, uv - px * 2.0) + IMG_NORM_PIXEL(mosh, uv + vec2(px.x, -px.y) * 2.0) + IMG_NORM_PIXEL(mosh, uv - vec2(px.x, -px.y) * 2.0));
        prev = mix(prev, blurred, Blur);
        bool key = Update_keyframe && mod(float(FRAMEINDEX), 90.0) < 1.0;
        gl_FragColor = (key || FRAMEINDEX < 2) ? c : mix(c, prev, Update_rate);
    } else {
        gl_FragColor = IMG_THIS_PIXEL(mosh);
    }
}
