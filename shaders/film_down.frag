#version 440
#extension GL_GOOGLE_include_directive : require
// The easter egg's film part (Film.cpp): glow, a step down.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
layout(binding = 1) uniform sampler2D t;
layout(std140, binding = 0) uniform U { vec4 a; } u; // px of the source (xy), threshold
#include "film_ramp.glsl"
vec3 at(vec2 p) { vec4 c = texture(t, p); return u.a.w > 0. ? c.rgb * hides(c.a) * (1. - max(1. - u.a.w, 0.) * smoothstep(1.2, .2, c.a)) + ramp(c.a, u.a.w - 1.) : c.rgb; } // (the first step reads the picture itself, whose light tube is still a number; the phoenix, which uses this too, has w = 0; below 1 the planet itself glows less by that much)
void main() { vec2 px = u.a.xy; vec3 s = at(uv) * 4. + at(uv + px * vec2(1, 1)) + at(uv + px * vec2(-1, 1)) + at(uv + px * vec2(1, -1)) + at(uv + px * vec2(-1, -1)); s /= 8.;
    if (u.a.z > 0.) { s = min(s, vec3(6.)); float l = max(s.r, max(s.g, s.b)); s *= smoothstep(0., u.a.z, l); } o = vec4(s, 1); }
