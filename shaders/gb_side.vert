#version 440
#extension GL_GOOGLE_include_directive : require
// The slab's sides: from the cloth's edge straight down.
layout(location = 0) out vec3 at;
layout(location = 1) out vec4 way; // which way it faces, how far down
layout(location = 2) out float w;
#include "gb.glsl"
#include "gb_place.glsl"
const int N = 960;
void main()
{
    int j = gl_VertexIndex / 2, k = gl_VertexIndex & 1; float A = 6.2831853 * float(j) / float(N); vec2 a = vec2(cos(A), sin(A)), m, m2; float edge = 1. / max(abs(a.x), abs(a.y)), r = sqrt(max(edge * edge - u.pull.x, 0.));
    at = place(r, a, 0, m); float A2 = A + 6.2831853 / float(N); vec2 b = vec2(cos(A2), sin(A2)); float e2 = 1. / max(abs(b.x), abs(b.y)); vec3 q = place(sqrt(max(e2 * e2 - u.pull.x, 0.)), b, 0, m2);
    vec3 d = q - at; way = vec4(normalize(vec3(-d.z, 0., d.x)), float(k)); if (dot(way.xz, at.xz) < 0.) way.xyz = -way.xyz;
    at.y = mix(at.y, -9., float(k)); way.w = at.y; gl_Position = u.vp * vec4(at, 1.); w = gl_Position.w;
}
