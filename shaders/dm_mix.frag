#version 440
#extension GL_GOOGLE_include_directive : require
// Everything together: soft lights in the haze, what is solid before them, the grains over all.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
#include "dm.glsl"
layout(binding = 1) uniform sampler2D solid;
layout(binding = 2) uniform sampler2D grains;
layout(binding = 3) uniform sampler3D fa;
void main()
{
    vec2 p = vec2((uv.x - .5) * 1080. * u.size.x / u.size.y + 960., uv.y * 1080.); vec3 c = u.end.rgb;
    for (int k = 0; k < 8; k++) { if (u.glow[k].x + u.glow[k].y + u.glow[k].z < .0005) continue; vec2 d = (p - u.lamp[k].xy) / u.lamp[k].z; d.y /= u.lamp[k].w; float r = length(d); c += u.glow[k].rgb * exp(-pow(r, u.glow[k].w) * 2.2); }
    if (u.tone[0].w > 1.5 && u.tone[0].w < 2.5) { float under = smoothstep(300., 420., p.y) * smoothstep(1000., 620., p.y), x = (p.x - 960.) / mix(1., .55, smoothstep(300., 900., p.y)); c *= 1. - under * (.62 * exp(-x * x / 900.) + .22 * sin(x * .085 + 1.2) * sin(x * .031 + u.more.x * .15) * smoothstep(330., 120., abs(x))); } // the beam that carries the windows throws its shadow down the hall
    if (dot(c, vec3(1)) > .002) c *= 1. + .16 * texture(fa, vec3(p * .00042, u.more.x * .012)).w;
    c *= u.gate.y;
    vec4 s = texture(solid, uv), g = texture(grains, uv); s.rgb *= u.gate.x; s.a *= mix(1., u.gate.x, .0); g.rgb = mix(g.rgb, u.tone[3].rgb * max(g.r, max(g.g, g.b)) * .92, u.gate.w) * u.gate.z; g.a *= min(1., u.gate.z); c = c * (1. - s.a) + s.rgb; c = c * (1. - .75 * g.a) + g.rgb; o = vec4(c, 1);
}
