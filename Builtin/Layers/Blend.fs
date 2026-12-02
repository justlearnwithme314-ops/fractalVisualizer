/*{
    "DESCRIPTION": "Blend the second input onto the first (32 blend modes)",
    "ISFVSN": "2",
    "INPUTS": [
        { "NAME": "base", "LABEL": "Base", "TYPE": "image" },
        { "NAME": "blend", "LABEL": "Blend", "TYPE": "image" },
        {
            "NAME": "Mode",
            "TYPE": "long",
            "DEFAULT": 6,
            "VALUES": [0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31],
            "LABELS": [
                "Normal","Add","Subtract","Multiply","Screen","Overlay","Lighten","Darken",
                "Difference","Exclusion","Soft Light","Hard Light","Color Dodge","Color Burn","Average","Alpha",
                "Linear Burn","Linear Dodge","Darker Color","Lighter Color","Vivid Light","Linear Light","Pin Light","Hard Mix",
                "Divide","Hue","Saturation","Color","Luminosity","Reflect","Glow","Erase"
            ]
        },
        { "NAME": "Opacity", "TYPE": "float", "DEFAULT": 1.0, "MIN": 0.0, "MAX": 1.0 }
    ]
}*/
float lum3(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }
vec3 clipColor(vec3 c) {
    float l = lum3(c);
    float n = min(c.r, min(c.g, c.b));
    float x = max(c.r, max(c.g, c.b));
    if (n < 0.0) c = l + ((c - l) * l) / max(l - n, 1e-5);
    if (x > 1.0) c = l + ((c - l) * (1.0 - l)) / max(x - l, 1e-5);
    return clamp(c, 0.0, 1.0);
}
vec3 setLum(vec3 c, float l) { return clipColor(c + (l - lum3(c))); }
float sat3(vec3 c) { return max(c.r, max(c.g, c.b)) - min(c.r, min(c.g, c.b)); }
vec3 setSat(vec3 c, float s) {
    float mn = min(c.r, min(c.g, c.b));
    float mx = max(c.r, max(c.g, c.b));
    if (mx - mn < 1e-5) return vec3(0.0);
    return (c - mn) * (s / (mx - mn));
}
vec3 overlayOp(vec3 a, vec3 b) { return mix(2.0 * a * b, 1.0 - 2.0 * (1.0 - a) * (1.0 - b), step(0.5, a)); }
void main() {
    vec4 a = IMG_THIS_PIXEL(base);
    vec4 b = IMG_THIS_PIXEL(blend);
    vec3 r = b.rgb;
    if (Mode == 0) r = b.rgb;
    else if (Mode == 1) r = a.rgb + b.rgb;
    else if (Mode == 2) r = a.rgb - b.rgb;
    else if (Mode == 3) r = a.rgb * b.rgb;
    else if (Mode == 4) r = 1.0 - (1.0 - a.rgb) * (1.0 - b.rgb);
    else if (Mode == 5) r = overlayOp(a.rgb, b.rgb);
    else if (Mode == 6) r = max(a.rgb, b.rgb);
    else if (Mode == 7) r = min(a.rgb, b.rgb);
    else if (Mode == 8) r = abs(a.rgb - b.rgb);
    else if (Mode == 9) r = a.rgb + b.rgb - 2.0 * a.rgb * b.rgb;
    else if (Mode == 10) r = (1.0 - 2.0 * b.rgb) * a.rgb * a.rgb + 2.0 * b.rgb * a.rgb;
    else if (Mode == 11) r = overlayOp(b.rgb, a.rgb);
    else if (Mode == 12) r = a.rgb / max(1.0 - b.rgb, 0.001);
    else if (Mode == 13) r = 1.0 - (1.0 - a.rgb) / max(b.rgb, 0.001);
    else if (Mode == 14) r = (a.rgb + b.rgb) * 0.5;
    else if (Mode == 15) r = mix(a.rgb, b.rgb, b.a);
    else if (Mode == 16) r = a.rgb + b.rgb - 1.0;
    else if (Mode == 17) r = a.rgb + b.rgb;
    else if (Mode == 18) r = lum3(a.rgb) < lum3(b.rgb) ? a.rgb : b.rgb;
    else if (Mode == 19) r = lum3(a.rgb) > lum3(b.rgb) ? a.rgb : b.rgb;
    else if (Mode == 20) r = mix(1.0 - (1.0 - a.rgb) / max(2.0 * b.rgb, 0.001), a.rgb / max(2.0 * (1.0 - b.rgb), 0.001), step(0.5, b.rgb));
    else if (Mode == 21) r = a.rgb + 2.0 * b.rgb - 1.0;
    else if (Mode == 22) r = mix(min(a.rgb, 2.0 * b.rgb), max(a.rgb, 2.0 * b.rgb - 1.0), step(0.5, b.rgb));
    else if (Mode == 23) r = step(1.0, a.rgb + b.rgb);
    else if (Mode == 24) r = a.rgb / max(b.rgb, 0.001);
    else if (Mode == 25) r = setLum(setSat(b.rgb, sat3(a.rgb)), lum3(a.rgb));
    else if (Mode == 26) r = setLum(setSat(a.rgb, sat3(b.rgb)), lum3(a.rgb));
    else if (Mode == 27) r = setLum(b.rgb, lum3(a.rgb));
    else if (Mode == 28) r = setLum(a.rgb, lum3(b.rgb));
    else if (Mode == 29) r = (a.rgb * a.rgb) / max(1.0 - b.rgb, 0.001);
    else if (Mode == 30) r = (b.rgb * b.rgb) / max(1.0 - a.rgb, 0.001);
    else if (Mode == 31) {
        float ea = clamp(a.a * (1.0 - b.a * Opacity), 0.0, 1.0);
        gl_FragColor = vec4(a.rgb, ea);
        return;
    }
    float k = ((Mode == 15) ? 1.0 : b.a) * Opacity;
    gl_FragColor = vec4(mix(a.rgb, clamp(r, 0.0, 1.0), k), max(a.a, b.a * Opacity));
}
