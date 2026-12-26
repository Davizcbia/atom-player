#version 440
layout(location = 3) in vec3 pos;
layout(location = 0) out vec4 o;
void main() { o = vec4(pos.z, 0, 0, 1); } // how far away the bird is, for what flies behind it
