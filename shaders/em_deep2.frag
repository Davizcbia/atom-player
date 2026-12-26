#version 440
layout(location = 0) in vec3 pos;
layout(location = 0) out vec4 o;
void main() { o = vec4(pos.z, 0, 0, 1); }
