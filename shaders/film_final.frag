#version 440
#extension GL_GOOGLE_include_directive : require
// The easter egg's film part (Film.cpp): the picture as shown.
// ---- shared by the film shaders (Film.cpp): hashes and value noise ----
#define PI 3.14159265
#define TAU 6.2831853
#define sat(x) clamp(x, 0.0, 1.0)
float h11(float p) { p = fract(p * .1031); p *= p + 33.33; p *= p + p; return fract(p); }
float h21(vec2 p) { vec3 q = fract(vec3(p.xyx) * .1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }
float h31(vec3 p) { p = fract(p * .1031); p += dot(p, p.zyx + 31.32); return fract((p.x + p.y) * p.z); }
vec3 h33(vec3 p) { p = fract(p * vec3(.1031, .1030, .0973)); p += dot(p, p.yxz + 33.33); return fract((p.xxy + p.yxx) * p.zyx); }
float vn1(float x) { float i = floor(x), f = fract(x); f = f * f * (3. - 2. * f); return mix(h11(i), h11(i + 1.), f); }
float vn2(vec2 p) { vec2 i = floor(p), f = fract(p); f = f * f * f * (f * (f * 6. - 15.) + 10.); return mix(mix(h21(i), h21(i + vec2(1, 0)), f.x), mix(h21(i + vec2(0, 1)), h21(i + vec2(1, 1)), f.x), f.y); }
float vn3(vec3 p) { vec3 i = floor(p), f = fract(p); f = f * f * f * (f * (f * 6. - 15.) + 10.);
    return mix(mix(mix(h31(i), h31(i + vec3(1, 0, 0)), f.x), mix(h31(i + vec3(0, 1, 0)), h31(i + vec3(1, 1, 0)), f.x), f.y),
               mix(mix(h31(i + vec3(0, 0, 1)), h31(i + vec3(1, 0, 1)), f.x), mix(h31(i + vec3(0, 1, 1)), h31(i + vec3(1, 1, 1)), f.x), f.y), f.z); }
float fbm2(vec2 p, int o) { float a = .5, s = 0.; for (int i = 0; i < o; i++) { s += a * vn2(p); p = mat2(1.6, 1.2, -1.2, 1.6) * p + 7.1; a *= .5; } return s; }
const mat3 R3 = mat3(0., .8, .6, -.8, .36, -.48, -.6, -.48, .64);
float fbm3(vec3 p, int o) { float a = .5, s = 0.; for (int i = 0; i < o; i++) { s += a * vn3(p); p = R3 * p * 2.03 + 3.7; a *= .5; } return s; }
// ---- end of the shared part ----
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
layout(binding = 1) uniform sampler2D t;
layout(binding = 2) uniform sampler2D b;
layout(std140, binding = 0) uniform U {
    vec4 a;    // bloom, exposure, flash, gate
    vec4 c;    // time, alpha (over what is under), linear output?, the number for white
    vec4 sky;
    vec4 screen; // how much brighter than white a small light may be, a large one; how far strong colours go towards P3; one step of the screen's numbers
} u;
#include "film_ramp.glsl"
const mat3 P3 = mat3(1.2249, -.0420, -.0196, -.2249, 1.0420, -.0786, 0., 0., 1.0983); // numbers of P3, told in sRGB's: what is outside of it is below 0
// The recreation's own tone mapping, then as Atom's other pictures are written (final.frag).
void main()
{
    vec3 g = texture(b, uv).rgb; float T = u.c.x; // round the light tube, seen from outside, the air glows blue far out
    vec4 pic = texture(t, uv); float density = pic.a;
    vec3 under = pic.rgb * hides(pic.a) + ramp(density, smoothstep(53., 58., T)); float air = exp(-3. * under.b) * smoothstep(38.7, 39.1, T) * (1. - .55 * smoothstep(51., 54., T)) * (1. - smoothstep(81., 84., T));
    float lit = dot(g, vec3(.35, .5, .3)); lit *= mix(1., lit / (lit + .022), smoothstep(38.7, 39.1, T) * smoothstep(52., 50.5, T)); // (close round the light, not all over the sky)
    g = mix(g, vec3(.0, .60, 3.1) * 5.6 * lit / (1. + 5. * lit), air); // whatever colour the light has
    if (T > 52.3 && T < 55.6) { // The near side of the tube, right of the view as the camera comes in: a thin pale mist before the far rings. Its edge is an arc (an upright ellipse)
        // that moves off to the right (up to here the near wall itself was drawn, film_sheet.frag; now it is right before the lens); above it ends at the tube's outline, warm where the light of all its rings runs together.
        vec2 z = vec2(textureSize(t, 0)), q = (uv - .5) * z / min(z.x, z.y * 16. / 9.) + vec2(.5, .28125); float k = T - 52.7, cx = .62 + .115 * k + .035 * max(k - .6, 0.) * (k - .6), on = smoothstep(52.45, 52.85, T) * smoothstep(55.5, 54.3, T);
        vec2 e = (q - vec2(cx, .425)) / vec2(.35, .395); float r = q.y < .425 ? length(max(e, vec2(0., -9.))) : max(e.x, 0.); if (e.x < 0. && q.y < .425) r = -e.y;
        float top = .046 * smoothstep(cx - .10, cx + .30, q.x) - .05 * max(k - .4, 0.) * smoothstep(1.05, .75, q.x), under_ = smoothstep(-.004, .010, q.y - top), a_ = atan(e.x, -e.y);
        float silk = fbm2(vec2(r * 16. + cx * 24. + 3., a_ * 1.4 + T * .6), 4), hair_ = vn2(vec2(r * 70. + cx * 105., a_ * 2. - T)), in_ = smoothstep(.97, 1.05, r), rim = exp(-pow((r - 1.035) / .050, 2.)), soft = exp(-pow(max(1. - r, 0.) / .16, 2.));
        // Seen from within it is rings and air: from the clear blue inside it turns teal, a pale cyan, and only at its outer side, more and more as the camera goes through, cream. No edge anywhere.
        float from_ = smoothstep(cx - .06, cx + .16, q.x), hue_ = smoothstep(.80, 1.12, r), cream_ = smoothstep(1.00, 1.24, r + .10 * (silk - .5)) * smoothstep(52.45, 53.0, T); vec3 warm = mix(vec3(1.62, 1.12, .88), vec3(.62, .96, .98), smoothstep(.10, .36, q.y));
        float tube_ = smoothstep(.02, .40, density), veil = on * under_ * from_ * tube_ * smoothstep(.60, .30, q.y), bands_ = .62 + .55 * silk + .55 * hair_ * hair_;
        under = mix(under, mix(vec3(.030, .20, .56), vec3(.36, .82, 1.02), hue_) * bands_, veil * .66 * pow(smoothstep(.70, 1.12, r), 1.4));
        under = mix(under, warm * (.60 + .62 * silk), veil * .66 * cream_);
        { float ph = mod(T + .05 - 39.555, .8955) - .05, lit_ = smoothstep(.015, .055, ph) * smoothstep(.34, .12, ph) * smoothstep(52.8, 52.95, T); under = mix(under, vec3(1.75, 1.20, .92) * (.75 + .4 * silk), veil * in_ * lit_ * .85); } // (each beat lights it from end to end)
        float line_ = (q.y - top) / mix(.012, .026, smoothstep(cx, cx + .3, q.x)); under = mix(under, mix(vec3(.50, .92, 1.10), vec3(1.62, 1.14, .90), smoothstep(52.5, 53., T)), on * smoothstep(52.5, 52.9, T) * smoothstep(cx - .20, cx + .20, q.x) * .62 * tube_ * exp(-line_ * line_ * (line_ > 0. ? .55 : 2.2))); // the outline above
    }
    vec3 c = under + g * u.a.x;
    c += u.sky.rgb * (1. - u.sky.a); c = c * u.a.y * u.a.w + u.a.z * vec3(.08, .20, .8);
    c = max(c, 0.); float l = dot(c, vec3(.25, .6, .15)); c = mix(c, vec3(l), .35 * smoothstep(1.2, 5., l) * (1. - u.sky.a));
    c = 1. - exp(-c * 1.18);
    float n = (h31(vec3(gl_FragCoord.xy, mod(T * 60., 997.))) + h31(vec3(gl_FragCoord.yx + 71., mod(T * 60., 991.))) - 1.) * .6 * u.screen.w; // against bands: as fine as the screen's own steps
    if (u.c.z > .5) { // light itself. The show's recording is HDR in wide colours; c is as an ordinary screen shows it, its brightest pressed together below 1.
        float top = max(c.r, max(c.g, c.b)), least = min(c.r, min(c.g, c.b));
        // Its lights stand 2 to 4 times above white (tools/eggfit/gamut.py): this takes the pressing back, as far as the screen goes. Up to half of white nothing changes.
        if (u.screen.x > 1.001) { float full = top < .5 ? top : (.25 + .0278 * top) / (1.0279 - min(top, .985)), more = full - top, room = mix(u.screen.x, u.screen.y, smoothstep(.3, 1.4, dot(texture(b, uv).rgb, vec3(.25, .6, .15)) * .25)) - 1.; c *= (top + room * more / (more + room + 1e-4)) / max(top, 1e-4); }
        // Its blues lie outside sRGB, its reds do not.
        if (u.screen.z > 0.) c = mix(c, P3 * c, u.screen.z * smoothstep(.20, .75, (top - least) / max(top, 1e-4)) * smoothstep(.05, .45, (c.b - c.r) / max(max(c.r, max(c.g, c.b)), 1e-4)));
        o = vec4((c + n * (2.2 * pow(max(c, 0.) + 1e-5, vec3(.5455)) + .03)) * u.c.w, u.c.y); return; // (the noise as the eye sees it: next to nothing in the dark)
    }
    vec3 v = mix(12.92 * c, 1.055 * pow(c, vec3(1. / 2.4)) - .055, step(.0031308, c));
    o = vec4(v + n, u.c.y);
}
