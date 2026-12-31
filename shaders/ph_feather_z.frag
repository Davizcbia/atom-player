#version 440
#extension GL_GOOGLE_include_directive : require
// Only how near a feather is, before any is coloured: so each place is coloured once, for the one in front (ph_feather.frag; the same slits).
layout(location = 0) in vec2 vu;
layout(location = 1) in vec4 look;
layout(location = 2) in vec3 nor; // all of what the feather hands on, in its order: Direct3D goes by the place, not by the name
layout(location = 3) in vec3 pos;
layout(location = 4) flat in vec4 kind;
layout(location = 5) flat in vec3 now;
layout(location = 0) out vec4 o;
#include "ph_pose.glsl"
void main()
{
    o = vec4(0); if (kind.y <= 5. || nor.x + pos.x + now.x > 1e9) return;
    float x = vu.x, v = vu.y, ax = abs(x), seed = look.z, side = sign(x) * 3., q = v * kind.y - ax * 1.35;
    float gap = .50 * smoothstep(.86, .95, vn1(q * .9 + seed * 57. + side)) * smoothstep(.22, .5, v) * smoothstep(1., .9, v), cut = clamp((1. - gap - ax) / max(fwidth(ax), 1e-4) + .5, 0., 1.);
    if (gap > .02 && cut < .5) discard;
}
