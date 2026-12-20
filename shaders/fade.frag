#version 440
// Nothing of its own: the blending turns down what is there (see Stage::resize, fade_).
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
void main() { o = vec4(0.0); }
