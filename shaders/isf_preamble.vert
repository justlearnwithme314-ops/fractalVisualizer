// ISF Vertex Shader Preamble - REFERENCE COPY ONLY.
// The preamble actually used at runtime lives in
// ShaderProgram::getISFVertexPreamble() (src/core/ShaderProgram.cpp).
#version 330 core
uniform vec2 RENDERSIZE;
uniform float TIME;
uniform float TIMEDELTA;
uniform int FRAMEINDEX;
uniform int PASSINDEX;
uniform vec4 DATE;

layout(location = 0) in vec2 position;
layout(location = 1) in vec2 texCoord;

out vec2 isf_FragNormCoord;

#define vv_vertShaderInit isf_vertShaderInit
#define vv_FragNormCoord isf_FragNormCoord
#define varying out
#define texture2D texture

void isf_vertShaderInit() {
    isf_FragNormCoord = texCoord;
    gl_Position = vec4(position, 0.0, 1.0);
}
