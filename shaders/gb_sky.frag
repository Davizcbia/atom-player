#version 440
#extension GL_GOOGLE_include_directive : require
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
layout(location = 1) out vec4 deep;
#include "gb.glsl"
void main() { o = vec4(vec3(.0016, .0018, .0026), 1.); deep = vec4(1000., 0, 0, 1); }
