#version 440
// "Fewer flashes": the picture, turned down to what calm_sum.frag allows.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
layout(std140, binding = 0) uniform U { vec4 a; } u;
layout(binding = 1) uniform sampler2D now;
layout(binding = 2) uniform sampler2D sum;
void main() { vec4 c = texelFetch(now, ivec2(gl_FragCoord.xy), 0); float g = textureLod(sum, uv, 0.).g; c.rgb *= u.a.y > .5 ? g : pow(g, 1. / 2.2); o = vec4(c.rgb, 1.); }
