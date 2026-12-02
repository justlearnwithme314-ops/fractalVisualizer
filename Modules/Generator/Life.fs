/*{
    "DESCRIPTION": "Conway's Game of Life",
    "CREDIT": "M4thL0v3R",
    "ISFVSN": "2",
    "CATEGORIES": [
        "Generator"
    ],
    "INPUTS": [
        {
            "NAME": "RestartNow",
            "TYPE": "event"
        },
        {
            "NAME": "StartThresh",
            "TYPE": "float",
            "DEFAULT": 0.5,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "RandomRegrowth",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "RandomDeath",
            "TYPE": "float",
            "DEFAULT": 0.0,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "Speed",
            "TYPE": "float",
            "DEFAULT": 1.0,
            "MIN": 0.0,
            "MAX": 1.0
        }
    ],
    "PASSES": [
        {
            "TARGET": "cells",
            "PERSISTENT": true,
            "WIDTH": "floor($WIDTH/4.0)",
            "HEIGHT": "floor($HEIGHT/4.0)"
        },
        {}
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
    if (PASSINDEX == 0) {
        vec4 me = IMG_THIS_PIXEL(cells);
        float seed = floor(TIME * 60.0);
        if (RestartNow || FRAMEINDEX < 2) {
            gl_FragColor = vec4(step(StartThresh, hash12(gl_FragCoord.xy + seed)), 0.0, 0.0, 1.0);
            return;
        }
        if (hash12(vec2(seed, 3.7)) > Speed) { gl_FragColor = me; return; }
        vec2 px = 1.0 / RENDERSIZE;
        float n = 0.0;
        for (int y = -1; y <= 1; y++)
            for (int x = -1; x <= 1; x++)
                if (x != 0 || y != 0) n += IMG_NORM_PIXEL(cells, fract(uv + vec2(x, y) * px)).r;
        float alive = me.r > 0.5 ? ((n == 2.0 || n == 3.0) ? 1.0 : 0.0) : (n == 3.0 ? 1.0 : 0.0);
        if (hash12(gl_FragCoord.xy * 1.3 + seed) < RandomRegrowth * 0.01) alive = 1.0;
        if (hash12(gl_FragCoord.xy * 0.7 - seed) < RandomDeath * 0.01) alive = 0.0;
        gl_FragColor = vec4(alive, 0.0, 0.0, 1.0);
    } else {
        gl_FragColor = vec4(vec3(IMG_THIS_PIXEL(cells).r), 1.0);
    }
}
