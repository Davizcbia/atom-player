#version 440
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
void main() { if (dot(uv, uv) > 1.0) discard; o = vec4(0.0); }
