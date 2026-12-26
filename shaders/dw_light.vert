#version 440
#extension GL_GOOGLE_include_directive : require
// The one who is made of light (Figures::light): first with her arms spread and her face turned up, then upright, looking at us.
layout(location = 0) in vec4 iA; // where, across the lines that run over her
layout(location = 1) in vec4 iB; // which way it faces, what it is
layout(location = 2) in vec4 iC; // where it was on the resting body (decimetres), along the lines
layout(location = 3) in vec4 jA; // the same corner as she stood at first
layout(location = 4) in vec4 jB;
layout(location = 0) out vec3 pos;
layout(location = 1) out vec3 out1;
layout(location = 2) out vec3 rest;
layout(location = 3) out vec2 run;
layout(location = 4) flat out float stuff;
#include "ph_pose.glsl"
#include "dw_now.glsl"
void main()
{
    float T = u.a.w, first = 1. - smoothstep(-32.0, -25.0, T); vec3 p = mix(iA.xyz, jA.xyz, first), n = mix(iB.xyz, jB.xyz, first);
    p.y += .0022 * sin(T * 1.3) * smoothstep(-.05, .30, p.y); p.x += .0035 * sin(T * .5) * smoothstep(-.1, .4, p.y);
    if (iB.w > 11.5 && iB.w < 12.5 && iC.z > 1.7) p += .006 * smoothstep(1., 4.5, iC.y) * vec3(sin(T * 1.1 + iC.z * 2.1), cos(T * .9 + iC.z * 1.3), 0.); // the wind in her hair
    pos = p; out1 = n; rest = iC.xyz; run = vec2(iA.w, iC.w); stuff = iB.w; gl_Position = w.light.w <= 0. ? vec4(0, 0, -1, 1) : seen(w.light.xy + vec2(p.x, -p.y) * w.light.z, .5 - p.z * .8);
}
