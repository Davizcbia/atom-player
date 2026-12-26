#version 440
#extension GL_GOOGLE_include_directive : require
// The threads of a sculpture of cloud (Sculpt::Wisp): what the wind draws out of it, and its bright edges. Each is a piece of a smooth line, soft across.
layout(location = 0) in vec4 a; // from; half as thick as it is there
layout(location = 1) in vec4 b; // to; the same there
layout(location = 2) in vec4 c; // where it heads first; how bright at the start
layout(location = 3) in vec4 d; // where it comes from last; how bright at the end
layout(location = 4) in vec4 e; // its colour; how much of what is behind it hides, chance after the point
layout(location = 5) in vec4 f; // how far along its sheet it starts and ends, how far aside it lies there
layout(location = 6) in vec4 g; // how much cloud shows in it, how far that is drawn out along it, how fine it is, chance
layout(location = 7) in vec4 h; // which way the light stands along and across its sheet, how strongly its folds are lit; 1: a round head of cloud
layout(location = 8) in vec4 i; // its colour in the shade; 1: fire light
layout(location = 0) out vec2 way;
layout(location = 1) out vec4 look;
layout(location = 2) out vec4 grain;
layout(location = 3) out vec4 sun;
layout(location = 4) out vec3 night;
#include "ph_pose.glsl"
layout(std140, binding = 2) uniform C { vec4 at; vec4 how; } s; // as in ph_cloud.frag
vec3 seenFrom(vec3 p) { float c1 = cos(s.how.y), n1 = sin(s.how.y), c2 = cos(s.how.z), n2 = sin(s.how.z); p = vec3(p.x, p.y * c2 - p.z * n2, p.z * c2 + p.y * n2); p = vec3(p.x * c1 + p.z * n1, p.y, p.z * c1 - p.x * n1); p.z = -p.z; return s.at.xyz + p * s.at.w; }
void main()
{
    const int SEG = 9; float t = float(gl_VertexIndex >> 1) / float(SEG), x = float(gl_VertexIndex & 1) * 2. - 1., q = 1. - t;
    vec3 p = a.xyz * q * q * q + c.xyz * 3. * q * q * t + d.xyz * 3. * q * t * t + b.xyz * t * t * t, l = (c.xyz - a.xyz) * q * q + (d.xyz - c.xyz) * 2. * q * t + (b.xyz - d.xyz) * t * t;
    float T = u.a.w; p += .0022 * vec3(sin(T * .7 + p.y * 9. + p.x * 5.), cos(T * .6 + p.x * 8.), 0.);
    vec3 P = seenFrom(p), P1 = seenFrom(p + l * .01); gl_Position = vec4(0, 0, -1, 1); way = vec2(0); look = vec4(0); grain = vec4(0); sun = h; night = vec3(0); if (P.z < .05 || P1.z < .05) return;
    vec4 o = onto(P), o1 = onto(P1); vec2 px = (o1.xy / o1.w - o.xy / o.w) * u.a.xy; px = length(px) > 1e-6 ? normalize(px) : vec2(1, 0);
    float R = mix(a.w, b.w, t) * s.at.w / P.z * u.c.x * u.a.z, k = min(1., R / .9) * smoothstep(.05, .30, P.z); R = max(R, .9) * 1.55; // in pixels
    o.xy += vec2(-px.y, px.x) * x * R * 2. / u.a.xy * o.w; way = vec2(x, t); vec3 tone = e.rgb; float close = smoothstep(.20, .42, .8 / max(s.at.z, 1e-3)); if (e.r > e.b * 1.15) tone = mix(tone, vec3(tone.r * 1.9, tone.g * 1.55, tone.b * .55), close * i.w); // what the fire lights burns deeper near by
    look = vec4(tone * (1. - .10 * sin(T * 1.3 + fract(e.a * 100.) * 60.)), floor(e.a * 100.) / 100.) ; grain = vec4(mix(f.x, f.y, t) * g.y, mix(f.z, f.w, t) + x * mix(a.w, b.w, t) * 1.55, g.w + .02 * T * g.z / 20., g.x); grain.xyz *= vec3(g.z, g.z, 1.) / 64.; float much = mix(c.w, d.w, t); if (h.w > 3.5) sun.w = 4. + clamp(much, 0., 2.) * .49, much = min(1., much * 3.); look *= much * k * s.how.x; night = i.rgb * much * k * s.how.x; gl_Position = o;
}
