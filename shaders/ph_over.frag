#version 440
// The bird, whose edges were smoothed by itself (Phoenix.cpp, birdRt_), laid over the sky.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
layout(binding = 1) uniform sampler2D t;
void main() { o = texelFetch(t, ivec2(gl_FragCoord.xy), 0); if (o.a <= 0.) discard; }
