#version 440
#extension GL_GOOGLE_include_directive : require
// All the grains' light laid over the picture (em_sum.comp), and the haze it makes: many more grains than are drawn are too fine to be seen one by one.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
layout(binding = 0) uniform sampler2D grains;
#include "em.glsl"
vec4 soft(float l) { vec2 d = exp2(l) * .5 / e.pic.xy; return .25 * (textureLod(grains, uv + d, l) + textureLod(grains, uv - d, l) + textureLod(grains, uv + vec2(d.x, -d.y), l) + textureLod(grains, uv + vec2(-d.x, d.y), l)); }
void main()
{
    float s = log2(max(e.pic.y / 540., 1.)); vec4 g = textureLod(grains, uv, 0.), a = soft(1.2 + s), b = soft(2.6 + s), c = soft(4.4 + s); float h = e.more.w;
    // A subpixel spark crossing the bottom row should not flash the
    // whole edge. Spread only its sharp core and conserve its energy.
    float edge = 1.-smoothstep(0.,.025,min(min(uv.x,1.-uv.x),min(uv.y,1.-uv.y)));
    g=mix(g,textureLod(grains,uv,1.),edge*.62);
    // The haze: grains too fine to be seen one by one. Rose where it is thin, orange where it is thick, peach at its thickest; the sky and the dark show through it.
    vec4 m4 = g * max(.55 - .25 * h, .15) + a * .60 * h + b * .45 * h + c * mix(.20, .50, smoothstep(1.2, 2.4, h)) * h; float m = m4.r, warm = clamp((m4.g / max(m4.r, 1e-4) - .185) / .375, 0., 1.);
    // How much light lies here, dust and sparks together, and its colour: rose where it is thin, deep orange, orange, peach, and cream only at its heart.
    float all = a.a + .7 * b.a, D = m * .85 + all * .95, L = 1. - exp(-D * .62), core = 1. - exp(-max(0., D - 1.5) * .30);
    float grit = clamp((g.r + .25 * a.r) / (1.25 * a.r + .02), .45, 1.6); L *= mix(1., grit, .30); L = clamp(L * mix(1., clamp((b.r + .8 * b.a) / (c.r + .8 * c.a + .02), .45, 1.7), .55 * smoothstep(.25, .8, L)), 0., 1.); core *= clamp((b.r + .8 * b.a) / (c.r + .8 * c.a + .02), .3, 1.8); // its folds, brighter and darker, stay seen where it lies thick
   
    vec3 deep1 = mix(vec3(1., .30, .125), vec3(1., .41, .165), warm), haze = .66 * L * mix(mix(vec3(1., .32, .27), deep1, smoothstep(.08, .40, L)), vec3(1., .415, .145), smoothstep(.62, 1., L)) + core * vec3(.22, .215, .105) * mix(.45, 1., smoothstep(.6, 1.6, h));
    // The sparks in it: a pale heart; one still sees them where it is thickest.
    float S = g.a / (1. + .30 * g.a + .30 * all); vec3 point = S * mix(vec3(1., .49, .25), vec3(1., .58, .30), smoothstep(.6, 1.6, h));
    // One colour from the first second to the last, as the camera with the truest exposure shows it (Nov1y-Ks0io, 60 moments: 202 121 142 in the middle, 223 160 174 where it is brightest).
    // The phone's recording is pinkish white in its first half and orange in its second: that is the phone's white balance. Never follow it with the colour.
    vec3 f = haze + point; float s1 = smoothstep(.15, 1.3, f.r); f = mix(f, f.r * vec3(1., mix(.190, .43, s1), mix(.120, .31, s1)), .88);
    o.rgb = f; o.a = clamp(e.look.y * 1.5 * (.6 * (1. - exp(-1.1 * a.r)) + .5 * (1. - exp(-1.1 * b.r))) + .6 * min(S, 1.), 0., 1.);
}
