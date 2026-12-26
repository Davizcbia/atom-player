#version 440
#extension GL_GOOGLE_include_directive : require
// The second easter egg: a sculpture of cloud that turns while we fly past it, measured at several seconds (tools/phoenixfit/looks.py). Between two of them every place
// moves along its own way from where it lies in the one to where it lies in the next; nothing is swapped. As in ph_scan.frag only shape, thickness and light are known.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
#include "ph_pose.glsl"
layout(std140, binding = 2) uniform C { vec4 boxA; vec4 boxB; vec4 how; vec4 out0; vec4 inv0; vec4 inv1; vec4 to0; vec4 to1; vec4 home0; vec4 home1; vec4 look; vec4 lamp; vec4 rim; } s;
// Places are shares of the fixed camera's width, x to the right, y down. boxA, boxB: where the two lie and how large | how: how far from the one to the next, how much of it is there, how much of the second is seen, specks
// out0: before the first and after the last of them: a place, how large | inv: from here back to the first one's place | to: from the first one's place to the second's | home: from the first one's place to where it lay at the very first second
// look: how much it drifts, grain close by, breath round it, how many of the picture's pixels one of its own is | lamp: how strong the cool and the warm one are, how much of the sky a dark place covers, specks white | rim: what is thin shines (cool, warm), how blue the cool light is, specks blue
layout(binding = 3) uniform sampler2D one;  // how much of the cool lamp a place gets, how much of the warm one, how thick it is, where it is so thin that both come through
layout(binding = 4) uniform sampler2D next;
layout(binding = 5) uniform sampler3D noise;
layout(binding = 6) uniform sampler2D way;
vec3 coolOf(float x) { float y = min(x, 1.), more = smoothstep(1., 2., x); vec3 a = vec3(.105 * pow(y, 1.6), .520 * y, .880 * pow(y, .84)), b = vec3(.040 * pow(y, 1.5), .400 * pow(y, 1.06), 1.02 * pow(y, .84)); return mix(mix(a, b, s.rim.z), vec3(.24, .92, 1.24), more); }
vec3 warmOf(float x) { float y = min(x, 1.), more = smoothstep(1., 2., x); return mix(mix(vec3(.86 * y, .300 * pow(y, 1.12), .130 * pow(y, 1.05)), vec3(.84, .425, .375) * y, s.inv0.w * smoothstep(.42, .95, y)), vec3(1.10, .74, .62), more); } // on the two and on the temple's bird it is rose where it is strongest
float bump3(vec3 p) { return textureLod(noise, p, 0.).a * .6 + textureLod(noise, p * 2.13 + .31, 0.).a * .4; }
vec2 by(vec4 a, vec4 b, vec2 p) { return vec2(dot(a.xy, p) + a.z, dot(b.xy, p) + b.z); }
vec4 both(vec2 a, vec2 b, float l) { vec4 x = textureLod(one, a, l), y = textureLod(next, b, l); float w = s.how.z, wa = x.z * (1. - w), wb = y.z * w, z = wa + wb; return vec4((x.xy * wa + y.xy * wb) / max(z, 1e-3), z, mix(x.w, y.w, w)); }
vec4 soft(vec2 a, vec2 b, float l) { vec2 da = exp2(l) / vec2(textureSize(one, 0)) * .75, db = exp2(l) / vec2(textureSize(next, 0)) * .75; vec4 v = both(a, b, l) * .25; for (int i = 0; i < 6; i++) { float r = float(i) * 1.0472 + .5; vec2 d = vec2(cos(r), sin(r)); v += both(a + d * da, b + d * db, l) * .125; } return v; }
void main()
{
    vec2 px = (uv - .5) * u.a.xy * vec2(1, -1) / u.a.z + u.eye.zw, p = vec2((.5 + px.x - .472) / .72 + .5, (.28125 - px.y - .374) / .72 + .28125); o = vec4(0);
    p = s.out0.xy + (p - vec2(s.out0.w, s.lamp.w)) / s.out0.z; // where that would be if it were at the first one's, or the last one's, second
    vec2 a = by(s.inv0, s.inv1, p), r = vec2(0); for (int i = 0; i < 3; i++) { r = textureLod(way, (a - s.boxA.xy) / s.boxA.zw, 0.).xy; a = by(s.inv0, s.inv1, p - s.how.x * r); }
    vec2 b = by(s.to0, s.to1, a) + r, h = by(s.home0, s.home1, a);
    vec3 w = vec3(h * 4.2, u.a.w * .012); vec2 drift = ((textureLod(noise, w * .5, 0.).xy - .5) * .6 + (textureLod(noise, w * 1.3 + .4, 0.).xy - .5) * .4) * s.look.x;
    vec2 qa = (a + drift * s.boxA.w - s.boxA.xy) / s.boxA.zw, qb = (b + drift * s.boxB.w - s.boxB.xy) / s.boxB.zw; float lod = max(0., -log2(max(s.look.w, 1e-3)));
    vec4 m = both(qa, qb, lod); float A = smoothstep(.05, .96, m.z), grain = smoothstep(1.1, 4., s.look.w) * s.look.y, own = 1.; if (grain > 0.) { vec3 c = vec3(h * 20., .2 + u.a.w * .004); own += grain * .9 * (bump3(c) + .5 * bump3(c * 3.1) - .75); }
    float thin = clamp(m.z * (1. - m.z) * 4., 0., 1.), ca = max(m.x * own, 0.) * (s.lamp.x + thin * s.rim.x), wa = max(m.y * own, 0.) * (s.lamp.y + thin * s.rim.y);
    vec3 C = coolOf(ca) + warmOf(wa) + vec3(.004, .009, .030) + vec3(.82, .72, .74) * m.w * min(1.2, .5 + .25 * (s.lamp.x + s.lamp.y)); float lum = max(C.r, max(C.g, C.b)); A *= mix(s.lamp.z, 1., smoothstep(.01, .22, lum)); C *= A;
    // The air round it glows where a lamp comes through.
    vec4 around = soft(qa, qb, 6.); vec2 V = around.xy; float near = soft(qa, qb, 5.).z, wide = soft(qa, qb, 6.7).z; vec2 e = min(min(qa, 1. - qa), min(qb, 1. - qb)); float f = smoothstep(-.12, .06, min(e.x, e.y));
    C += (vec3(.024, .190, .560) * V.x + vec3(.300, .085, .035) * V.y) * (near * .55 + wide * .45) * s.look.z * f * (1. - A);
    if (s.how.w > 0.) { // specks that keep to its outline
        float edge = smoothstep(.01, .12, wide) * (1. - smoothstep(.25, .75, near)) * f; for (int i = 0; i < 2; i++) { float d = i == 0 ? 42. : 96.; vec2 c = h * d + vec2(.25 * sin(u.a.w * .4 + float(i)), u.a.w * .05), id = floor(c), r2 = vec2(h21(id + 3.7 + float(i) * 9.), h21(id * 1.9 + 17.)), z = fract(c) - .2 - .6 * r2; float k = step(1. - .55 * s.how.w * (i == 0 ? .7 : 1.), h21(id + 53. + float(i) * 5.)) * edge * max(0., .5 + .5 * sin(u.a.w * (.8 + 2. * r2.x) + r2.y * 40.)), R = i == 0 ? .055 : .040;
            C += k * mix(vec3(.95, .92, .98) * 1.5 * exp(-dot(z, z) / (R * R)) + vec3(.10, .12, .20) * exp(-dot(z, z) / (R * R * 14.)), vec3(.35, 1.05, 1.20) * 2.1 * exp(-dot(z, z) / (R * R * 1.8)) + vec3(.02, .26, .42) * exp(-dot(z, z) / (R * R * 16.)), s.rim.w) * (1. - .8 * A); }
    }
    o = vec4(C, A) * s.how.y;
}
