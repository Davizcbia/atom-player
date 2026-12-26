#version 440
#extension GL_GOOGLE_include_directive : require
// A feather of one of the two wings of the beginning (Dawn::Plume), in ten pieces.
layout(location = 0) in vec4 iA;
layout(location = 1) in vec4 iB;
layout(location = 2) in vec4 iC;
layout(location = 3) in vec4 iD;
layout(location = 0) out vec2 vu;
layout(location = 1) flat out vec4 own; // chance, how far out on the wing, dark, row
layout(location = 2) out vec3 pos;
layout(location = 3) flat out float ratio;
layout(location = 4) out vec2 run; // how far from its root; how far down the wing, 0..1
#include "ph_pose.glsl"
#include "dw_now.glsl"
void main()
{
    int c = gl_VertexIndex % 6, k = gl_VertexIndex / 6; float v = float(k + ((c == 1 || c == 2 || c == 4) ? 1 : 0)) / 10., x = (c == 0 || c == 1 || c == 3) ? -1. : 1., T = u.a.w, side = iA.w > .5 ? 1. : -1.; v = 1. - pow(1. - min(v, 1.), 1.6);
    vec3 dir = iB.xyz, sd = normalize(cross(vec3(0., .12, 1.), dir)), up = normalize(cross(dir, sd)); float len = iB.w, wid = iC.w, shape = mix(.45, 1., smoothstep(0., .28, v)) * sqrt(max(0., 1. - pow(max(0., (v - .72) / .28), 2.6)));
    vec3 p = iA.xyz + dir * len * v + sd * (x * wid * shape + iD.z * len * v * v) + up * (.22 * wid * (1. - x * x) - .02 * len * v * v);
    // It breathes: slowly, the end later than the arm.
    vec2 o = vec2(side * .128, .32); float reach = length(p.xy - o), an = side * (.030 * sin(T * .85 - reach * 1.4) + .012 * sin(T * 1.9 - reach * 3. + iD.x)) * smoothstep(.02, .4, reach); float cs = cos(an), sn = sin(an); p.xy = o + mat2(cs, sn, -sn, cs) * (p.xy - o);
    vu = vec2(x, v); own = vec4(iD.x, iD.y, iA.w, iD.w); pos = p; ratio = len / wid; run = vec2(v * len, v * iC.x);
    gl_Position = w.couple.w <= 0. ? vec4(0, 0, -1, 1) : seen(w.couple.xy + vec2(p.x, -p.y) * w.couple.z, .5 - p.z * .8);
}
