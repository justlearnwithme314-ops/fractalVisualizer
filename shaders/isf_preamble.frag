// ISF Fragment Shader Preamble - REFERENCE COPY ONLY.
// The preamble actually used at runtime lives in
// ShaderProgram::getISFFragmentPreamble() (src/core/ShaderProgram.cpp).
// gl_FragColor in ISF sources is rewritten to isf_FragColor by the loader.
#version 330 core
uniform vec2 RENDERSIZE;
uniform float TIME;
uniform float TIMEDELTA;
uniform int FRAMEINDEX;
uniform int PASSINDEX;
uniform vec4 DATE;

in vec2 isf_FragNormCoord;
out vec4 isf_FragColor;

#define vv_FragNormCoord isf_FragNormCoord
#define varying in
#define texture2D texture

vec4 IMG_NORM_PIXEL(sampler2D tex, vec2 coord) { return texture(tex, coord); }
vec4 IMG_PIXEL(sampler2D tex, vec2 pixelCoord) { return texture(tex, pixelCoord / vec2(textureSize(tex, 0))); }
vec2 IMG_SIZE(sampler2D tex) { return vec2(textureSize(tex, 0)); }
#define IMG_THIS_PIXEL(tex) texture(tex, isf_FragNormCoord)
#define IMG_THIS_NORM_PIXEL(tex) texture(tex, isf_FragNormCoord)
