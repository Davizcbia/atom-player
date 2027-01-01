#version 440
#extension GL_GOOGLE_include_directive : require
// All together: the slab, the grains and the haze between them, and the fire in the hole.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
#include "gb.glsl"
layout(binding = 1) uniform sampler2D scene;
layout(binding = 2) uniform sampler2D deep;
layout(binding = 3) uniform sampler2D grains;
layout(binding = 4) uniform sampler3D air; // xyz: eddies
layout(binding = 5) uniform sampler2D table;
float height(float r) { float x = sqrt(clamp(r / 1.5, 0., 1.)) * 511.; int i = min(int(x), 510); return mix(texelFetch(table, ivec2(i, 0), 0).y, texelFetch(table, ivec2(i + 1, 0), 0).y, x - float(i)); }
float smoke(vec3 p) { return textureLod(air, p, 0.).x * .5 + textureLod(air, p * 2.13 + .31, 0.).y * .28 + textureLod(air, p * 4.41 + .77, 0.).z * .16; }
vec3 soft(float l) { vec2 p = exp2(l) * .75 / u.pic.zw; return .25 * (textureLod(grains, uv + p * vec2(.9, .35), l).rgb + textureLod(grains, uv + p * vec2(-.35, .9), l).rgb + textureLod(grains, uv + p * vec2(-.9, -.35), l).rgb + textureLod(grains, uv + p * vec2(.35, -.9), l).rgb); }
void main()
{
    vec3 c = texture(scene, uv).rgb; float D = texture(deep, uv).r;
    vec3 g = textureLod(grains, uv, 0.).rgb, haze = soft(3.) * .45 + soft(4.4) * .35 + soft(5.4) * .30; haze *= u.burst.w;
    // so many grains in one place never burn out: they melt into one salmon light, and only single ones stay white
    float x = max(haze.r, max(haze.g, haze.b)), lim = .36 * (1. - exp(-x / .36)); haze *= lim / max(x, 1e-4); haze = mix(haze, vec3(1., .38, .28) * lim, smoothstep(.12, .45, x) * .8 * u.skew.w);
    x = max(g.r, max(g.g, g.b)); lim = x < .5 ? x : .5 + .9 * (1. - exp(-(x - .5) / 1.6)); g *= lim / max(x, 1e-4); g = mix(g, vec3(1., .42, .32) * lim, smoothstep(.10, .40, dot(haze, vec3(.4))) * smoothstep(1.3, .5, x) * .8 * u.skew.w);
    c += g * (1. - .72 * u.skew.w * smoothstep(.10, .33, haze.r) * smoothstep(1.35, .8, max(g.r, max(g.g, g.b)))) + haze;
    if (u.lid.y > 0.) { // what the hole is full of: a white-hot surface, seen where the cloth in front of it lets one
        vec2 q = vec2(uv.x - u.X.w, (u.Y.w - uv.y) * u.pic.y / u.pic.x) / u.eye.w; vec3 d = u.Z.xyz + u.X.xyz * q.x + u.Y.xyz * q.y; float t = (u.lid.x - u.eye.y) / min(d.y, -1e-4);
        if (d.y < 0. && t < D) { vec3 p = u.eye.xyz + d * t; float r = length(p.xz), rr = r * (1. - u.skew.z * dot(p.xz / max(r, 1e-4), u.skew.xy) * smoothstep(0., .25, r));
            if (rr < u.lid.z) { float n = smoke(vec3(p.x * .9, u.clock.x * .25, p.z * .9)), in1 = smoothstep(0., .035, u.lid.x - height(rr) + .008 * n) * mix(1., smoothstep(-.09, .07, p.x), smoothstep(63.8, 66., u.clock.x) * smoothstep(71., 70., u.clock.x)) * mix(1., smoothstep(-.36, .04, p.z + .07 * n), .9 * smoothstep(61., 63., u.clock.x) * smoothstep(71., 70., u.clock.x)), core = smoothstep(.0, .07, u.lid.x - height(rr) + .012 * n);
                c = mix(c, mix(vec3(1.3, .36, .10), vec3(2.9, 2.5, 2.1), core) * (1. + .10 * n), in1 * min(u.lid.y, 1.)); } }
    }
    if (u.fire.x + u.fire.z + u.fog.x > 0.) {
        vec2 q = vec2(uv.x - u.X.w, (u.Y.w - uv.y) * u.pic.y / u.pic.x) / u.eye.w; vec3 d = u.Z.xyz + u.X.xyz * q.x + u.Y.xyz * q.y; // one unit ahead for one of t
        // through a column round the hole's axis: from where the ray enters it to where it leaves
        float R = max(u.fire.y * 2.6 + .30, u.fog.x > 0. ? u.hole.z + u.hole.w * 2.6 + .1 : 0.), A = dot(d.xz, d.xz), B = dot(u.eye.xz, d.xz), Cc = dot(u.eye.xz, u.eye.xz) - R * R, disc = B * B - A * Cc;
        if (disc > 0.) {
            float s = sqrt(disc), t0 = max((-B - s) / A, .05), t1 = min((-B + s) / A, D); vec3 sum = vec3(0.); const int N = 18; float j = h21(gl_FragCoord.xy + fract(u.clock.x) * 61.);
            if (t1 > t0) { float dt = (t1 - t0) / float(N), l = length(d) * dt;
                for (int i = 0; i < N; i++) {
                    vec3 p = u.eye.xyz + d * (t0 + dt * (float(i) + j)); float y = p.y - u.Z.w, T = u.clock.x, rr = length(p.xz);
                    float wide = max(max(u.fire.y * 1.9, u.hole.z * 2. + u.hole.w * 1.95 * pow(max(y, 0.), 1.25) + .08), .05), soft1 = 1. - smoothstep(.55, 1., rr / wide); if (rr > wide || y < -1.) continue; vec3 k = vec3(p.x * .55, p.y * .16 + T * .34, p.z * .55); float n = smoke(k); // nothing glows out there
                    // the ball in the hole's mouth
                    vec3 e = vec3(p.x, y - .02, p.z) / (u.fire.y * vec3(1., .62, 1.)); float b = exp(-dot(e, e) * 1.6 + n * .5) * u.fire.x;
                    // and what falls into it, white hot below
                    float w = u.hole.z * .95 + u.hole.w * .34 * pow(max(y, 0.), 1.25) + .02, f = exp(-rr * rr / (w * w) * 1.9 + n * 1.2) * smoothstep(-.25, .05, y) * exp(-max(y, 0.) / max(u.fire.w, .02) * 1.6) * u.fire.z;
                    vec3 hot = mix(vec3(1., .33, .10), vec3(1., .80, .62), smoothstep(.10, 1.1, b)); sum += (hot * b * b * 10. + mix(vec3(1., .52, .20), vec3(1., .86, .68), smoothstep(.04, .50, f)) * f * f * 6.) * l;
                    if (u.fog.x > 0.) { float wm = u.hole.z * .9 + u.hole.w * .86 * pow(max(y, 0.), 1.25) + .015, m = exp(-rr * rr / (wm * wm) * 1.25 + n * 1.1) * smoothstep(-.12, .06, y) * smoothstep(u.fog.y, u.fog.y * .35, y) / (.35 + wm); sum += mix(mix(vec3(.55, .54, .60), vec3(.98, .66, .58), u.fog.z), vec3(1.05, .46, .24), .6 * u.fog.z * smoothstep(.85, 1.5, rr / wm)) * m * soft1 * u.fog.x * l; }
                }
            }
            c += sum / (1. + max(sum.r, max(sum.g, sum.b)) / 45.); // never so bright that its colour is cut off
        }
        // the air round it glows, in front of the hole's edge as well
        vec3 a = vec3(0., u.Z.w + .05, 0.) - u.eye.xyz; float az = dot(a, u.Z.xyz); vec2 m = q - vec2(dot(a, u.X.xyz), dot(a, u.Y.xyz)) / az; float r = length(m * vec2(1., .92)) * az / u.fire.y, r2 = length((m * az / max(u.fire.y, .235 * smoothstep(55., 62., u.clock.x)) + vec2(0., .50)) * vec2(1.35, 1.12));
        { float r3 = length((m * az / max(u.fire.y, .235 * smoothstep(55., 62., u.clock.x)) + vec2(0., .26)) * vec2(1.7, 1.25)); c += u.glow.x * smoothstep(58., 62., u.clock.x) * smoothstep(70.2, 69., u.clock.x) * vec3(1.5, .95, .62) * 1.3 * exp(-r3 * r3 * r3 * 1.6); } // white hot where it stands before the hole's edge
        c += u.glow.x * (vec3(1., .25, .05) * 1.05 * exp(-r2 * r2 * 1.6) + vec3(1., .33, .10) * .10 * exp(-r * r * .55) + vec3(1., .62, .36) * .30 * exp(-r * r * 1.6) + vec3(1., .40, .20) * .010 / (1. + r * r * .5));
    }
    if (u.fog.w > .001) { // just after they fly out: wide soft clouds that tear outward with the grains, white where they are thick
        vec2 q = vec2(uv.x - u.X.w, (u.Y.w - uv.y) * u.pic.y / u.pic.x) / u.eye.w; vec3 d = normalize(u.Z.xyz + u.X.xyz * q.x + u.Y.xyz * q.y), S = vec3(0., u.hole.x + .25, 0.); float j = h21(gl_FragCoord.xy + fract(u.clock.x) * 61.), size = .115 + .60 * u.burst.x + .30 * u.burst.x * u.burst.x, flash = smoothstep(.42, .10, u.burst.x); // for a twentieth of a second one white mass with a torn edge
        const int N = 12; float far = min(length(u.eye.xyz - S) + 8. * size, 9.), near = max(.25, length(u.eye.xyz - S) - 9. * size), dt = (far - near) / float(N); vec3 sum = vec3(0.);
        if (dt > 0.) for (int i = 0; i < N; i++) {
            vec3 v = u.eye.xyz + d * (near + dt * (float(i) + .35 + .3 * j)) - S; float R = length(v), h = R / size, l = log(h + .4); vec3 e = v / max(R, 1e-4); e += .13 * textureLod(air, e * .71 + vec3(.2, .06 * l, .6), 0.).yzx; /* torn, not round */
            e += u.blast.y * vec3(.31, .17, .23); float n = textureLod(air, e * .34 + vec3(.13, .4, .23 * l + u.calm.z * .11), 0.).x, m = textureLod(air, e * .93 + vec3(.7, .2 + .36 * l, .31), 0.).y, s = textureLod(air, e * 2.7 + vec3(.13 * l, .5, .17), 0.).z, fine = flash > 0. ? textureLod(air, e * 7.3 + .4, 0.).x : 0.;
            float F = flash * smoothstep(.36, .12, u.burst.x - .10 * v.y / max(R, 1e-4) + .07 * n); // it goes out below first
            float a = .60 * n + .40 * m + .34 * s, k = mix(smoothstep(-.02, 1.25, a) * mix(.30, 1., smoothstep(1.05, .25, dot(v / max(R, 1e-4), vec3(1., .45, 0.)) + .45 * n)), 1., F) * (1. - smoothstep(mix(4.2, 4.9, flash), mix(8.0, 5.5, flash), h + 1.1 * m + 1.0 * s + .8 * flash * fine)) * smoothstep(.25, .9, near + dt * (float(i) + j));
            float cool = smoothstep(.35, -.75, dot(v.xy / max(R, 1e-4), u.hue.xy) + u.hue.z + .45 * n); vec3 own = mix(vec3(1., .22, .13), vec3(.40, .38, .70), cool * .85); sum += mix(own * .95, mix(mix(vec3(2.2, 1.75, 1.65), own * 1.5 + .22, smoothstep(.28, .62, u.burst.x)), vec3(1.7, 1.7, 1.8), F), max(F, smoothstep(.45, .85, k))) * k * k * dt; /* white only at first, then red and blue as the dust */
        }
        sum *= u.fog.w; float most = max(sum.r, max(sum.g, sum.b)); c += sum * (1.5 * (1. - exp(-most / 1.5)) / max(most, 1e-4)); // bright, but never a flat glaring white
    }
    o = vec4(min(c, vec3(60.)), 1.);
}
