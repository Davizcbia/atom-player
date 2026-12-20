#version 440
// The small picture of light.frag, as large as the window. The same share of it every frame as a particle gives (see
// Stage::frame): what is there adds up to one whole picture.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
layout(binding = 1) uniform sampler2D light;
layout(std140, binding = 0) uniform U { vec4 share; } u;
void main() { o = vec4(texture(light, uv).rgb * u.share.x, 1.0); }
