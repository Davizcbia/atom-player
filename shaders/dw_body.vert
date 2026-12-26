#version 440
#extension GL_GOOGLE_include_directive : require
// The people of the beginning (Figures.cpp), turned slowly, seen from afar: no perspective.
layout(location = 0) in vec4 iA; // where, how much of the sky it sees
layout(location = 1) in vec4 iB; // which way it faces, what it is made of
layout(location = 2) in vec4 iC; // where it was on the resting body (decimetres), how much of the light from the right reaches it
layout(location = 0) out vec3 pos;
layout(location = 1) out vec3 out1;
layout(location = 2) out vec3 rest;
layout(location = 3) out vec2 free;
layout(location = 4) flat out float stuff;
#include "ph_pose.glsl"
#include "dw_now.glsl"
void main()
{
    vec4 at = w.more.z > .5 ? w.light : w.couple; float c = cos(w.more.w), s = sin(w.more.w); vec3 p = iA.xyz;
    // They breathe: the shoulders rise a little.
    p.y += .0016 * sin(u.a.w * 1.5) * smoothstep(-.05, .30, p.y);
    p = vec3(p.x * c + p.z * s, p.y, p.z * c - p.x * s); pos = p; out1 = vec3(iB.x * c + iB.z * s, iB.y, iB.z * c - iB.x * s); rest = iC.xyz; free = vec2(iA.w, iC.w); stuff = iB.w;
    gl_Position = at.w <= 0. ? vec4(0, 0, -1, 1) : seen(at.xy + vec2(p.x, -p.y) * at.z, .5 - p.z * .8);
}
