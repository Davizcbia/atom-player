#version 440
#extension GL_GOOGLE_include_directive : require
layout(location = 0) in vec3 at;
layout(location = 1) in vec4 way;
layout(location = 2) in float w;
layout(location = 0) out vec4 o;
layout(location = 1) out vec4 deep;
#include "gb.glsl"
void main()
{
    vec3 n = normalize(way.xyz); float left = clamp(dot(n, normalize(vec3(-1., 0., -.12))) * .5 + .5, 0., 1.);
    vec3 c = mix(vec3(.0085, .0078, .0095), vec3(.110, .102, .125), pow(left, 5.)) * mix(1.15, .55, smoothstep(0., -2.2, at.y)) * u.turn.w;
    o = vec4(c * u.lamp.y, 1.); deep = vec4(w, 0, 0, 1);
}
