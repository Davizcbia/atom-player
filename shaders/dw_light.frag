#version 440
#extension GL_GOOGLE_include_directive : require
// She is dark as glass inside; threads of light run round her, each with a bright head, and lie so close in places that she is white there. In her breast is the lamp.
layout(location = 0) in vec3 pos;
layout(location = 1) in vec3 out1;
layout(location = 2) in vec3 rest;
layout(location = 3) in vec2 run;
layout(location = 4) flat in float stuff;
layout(location = 0) out vec4 o;
#include "ph_pose.glsl"
#include "dw_now.glsl"
float mark(float x, float wide) { float f = fwidth(x) + 1e-5; return smoothstep(1.4, .2, abs(x) / max(wide, f)) * min(1., 1.4 * wide / f); }
// Threads n apart from one another: x how bright, y how much of it is a bright head.
vec2 threads(float s, float l, float n, float seed, float T)
{
    float k = s * n + .5 * (vn2(vec2(l * .35 + seed, s * 1.5)) - .5), id = floor(k), f = fract(k) - .5, wd = fwidth(k), thin = max(.15, wd * .62); vec4 r = h41(id * 1.31 + seed * 17.);
    float line = exp(-pow((f - (r.x - .5) * .42) / thin, 2.)) * min(1., .15 / thin * 1.25), go = fract(l * (.30 + .30 * r.y) + r.z * 19. - T * (.10 + .10 * r.w)), dl = fwidth(l) * .5;
    float tail = go * go * (3. - 2. * go) * smoothstep(1., .985, go), head = smoothstep(.885 - dl, .93, go) * smoothstep(1., .985, go) * step(.35, r.w);
    return vec2(line * (.045 + .62 * tail * tail * (.4 + r.y) + 2.8 * head), line * head);
}
void main()
{
    float T = u.a.w, first = 1. - smoothstep(-32.0, -25.0, T); int s = int(stuff + .5); vec3 r = rest, n = normalize(out1); if (n.z < 0.) n = -n;
    float ax = abs(r.x), graze = 1. - n.z, rim = smoothstep(.56, .82, graze); vec2 c = pos.xy - vec2(-.012 - .030 * first, .338); float far2 = dot(c, c); vec3 col;
    const vec3 COOL = vec3(.74, .86, 1.10), WARM = vec3(1., .78, .44);
    if (s == 11 && r.y > 5.42 && ax < 1.4) { // her face, lit from below
        float lid = length(vec2((ax - .335), (r.y - 6.97) * 1.75)), lash = mark(r.y - 6.90 + .60 * (ax - .34) * (ax - .34), .020) * smoothstep(.19, .15, abs(ax - .335)), over = mark(r.y - 7.055 + 1.1 * (ax - .34) * (ax - .34), .018) * smoothstep(.20, .14, abs(ax - .335)), brow = smoothstep(.055, .018, abs(r.y - 7.20 + .5 * (ax - .36) * (ax - .36))) * smoothstep(.10, .18, ax) * smoothstep(.62, .48, ax), lip = smoothstep(.095, .05, abs(r.y - 6.33)) * smoothstep(.26, .20, ax), fore = step(1., r.z);
        vec3 skin = vec3(.50, .385, .335); skin = mix(skin, skin * vec3(.70, .58, .55), .85 * smoothstep(.29, .11, lid) * fore); skin = mix(skin, vec3(.05, .035, .03), max(lash, over * .6) * .85 * fore); skin = mix(skin, vec3(.20, .15, .12), brow * .92 * fore); skin = mix(skin, skin * vec3(.82, .52, .50), lip * step(1.25, r.z));
        float below = max(0., dot(n, normalize(vec3(0., -.80, .60)))), front = max(0., dot(n, normalize(vec3(-.25, .35, .90))));
        col = skin * (vec3(1.15, .84, .56) * below * below * (.20 + 1.0 * exp(-far2 / .009)) + vec3(.96, .95, 1.) * (.08 + .92 * front * front * front)) + COOL * rim * .25; col *= smoothstep(7.95, 7.60, r.y);
    } else if (s == 13) {
        float d = length(vec2(ax - .335, r.y - 6.965)), px = fwidth(d) + .002; vec3 white = vec3(.26, .25, .25) * (1. - .7 * smoothstep(6.98, 7.05, r.y)); col = mix(white, vec3(.10, .085, .075) * (1. + 1.4 * smoothstep(.0, .075, d)), smoothstep(.085 + px, .085 - px, d)); col = mix(col, vec3(.008), smoothstep(.034 + px, .034 - px, d)); col += .7 * smoothstep(.022 + px, .010, length(vec2(r.x - (r.x > 0. ? .315 : -.355), r.y - 7.00)));
        vec3 shut = vec3(.60, .47, .41) * vec3(.80, .72, .70) * (.30 + .55 * n.z * n.z); shut = mix(shut, vec3(.04, .03, .025), mark(r.y - 6.895 + .60 * (ax - .34) * (ax - .34), .024) * .85); col = mix(col, shut, smoothstep(.10, .45, first));
    } else if (s == 12) { // hair
        bool cap = r.z < 1.75; float line = cap ? vn2(vec2(atan(r.x, max(.05, r.y - 6.9)) * 22., r.z * 1.4)) * .6 + .4 * vn2(vec2(atan(r.x, max(.05, r.y - 6.9)) * 60., r.z * 3.)) : .25 + .60 * vn2(vec2(r.x * 30. + r.z * 7., r.y * .35)) + .35 * (h11(r.z * 3.7) - .5), side = smoothstep(.030, .085, abs(pos.x + .012 + .03 * first)); if (cap) line *= smoothstep(.0, .06, ax);
        col = mix(vec3(.24, .205, .19), vec3(.52, .61, .80), side) * (.05 + 1.7 * line * line * line) * (cap ? .35 : 1.) * (.45 + .55 * n.z) + COOL * rim * (cap ? 0. : .10 + .30 * side) + COOL * (.45 * smoothstep(.70, .95, line) * side + (cap ? 0. : .85 * smoothstep(.80, .97, run.x) * (.3 + line)));
        col += (vec3(1., .66, .28) * .85 * exp(-far2 / .0095) + COOL * .35 * exp(-far2 / .012) * side) * (.25 + 1.3 * line);
    } else {
        bool arm = run.y > 45.; float S = run.x, L = arm ? run.y - 60. : run.y, y = r.y, d = S, W, few = 1.25, hand = 0.; float slow = vn1(S * 1.15 + (arm ? 7. + sign(r.x) * 3. : r.x < 0. ? 31.4 : 52.7));
        if (arm) { hand = smoothstep(4.35, 4.9, d); W = .95 * smoothstep(2.15, 2.40, d) * smoothstep(4.5, 4.1, d) * smoothstep(.25, .62, vn1(S * 2.1 + r.x)) + .85 * smoothstep(.7, .0, d); few = mix(1.1, .28, smoothstep(.5, 1., d) * smoothstep(2.2, 1.8, d)); }
        else {
            float bare = smoothstep(-.55, -.80, r.x) * smoothstep(1.2, 1.6, y) * smoothstep(3.0, 2.5, y), knee = smoothstep(12.6, 14.2, S) * smoothstep(17.0, 16.2, S); // bare: a place on her right side that the threads leave free
            #define BAND(a, b, e) (smoothstep(a - e, a + e, S) * smoothstep(b + e, b - e, S))
            W = max(smoothstep(7.4, 5.6, S) * (1. - bare), .60 * BAND(7.6, 9.2, .5)); W = max(W, r.x < 0. ? .85 * BAND(10.7, 11.4, .25) * smoothstep(2., 5., L - S * .3) : .75 * BAND(9.9, 11.6, .5));
            W = max(W, .80 * BAND(17.4, 18.0, .18)); W = max(W, .85 * BAND(19.9, 20.9, .15)); few = mix(1.25, .14, max(knee, bare * .8)); hand = smoothstep(21.0, 21.6, S);
        }
        vec2 a = threads(S, L, 6.8, 1., T), b = threads(S + .37, L, 11., 2., T * 1.2); float I = (a.x * 1.7 + b.x * .45) * few, hot = clamp(a.y + b.y, 0., 1.);
        float close = clamp(W + .07 * smoothstep(.45, .75, slow) * min(few, 1.), 0., 1.);
        float comb = clamp(.62 * vn1(S * 15. + 1.6 * vn2(vec2(L * .30, S * .8)) + 40.) + .58 * vn1(S * 34. + 2.4 * vn2(vec2(L * .30 + 9., S * .8))), 0., 1.); close *= mix(smoothstep(.22, .70, comb + .55 * close - .20), 1., arm ? .35 : .55 * smoothstep(7., 4.5, S));
        col = vec3(.024, .020, .021) + vec3(.235, .150, .088) * exp(-far2 / .045) * (arm || y > .9 ? 1. : .35) * (.45 + .55 * n.z);
        col = mix(col, mix(vec3(.54, .60, .78), vec3(.60, .68, .84), arm ? 0. : smoothstep(8., 6., S)), close * .85) + mix(vec3(.88, .90, 1.02), WARM * 1.25, hot * (1. - .7 * W)) * I * (1. - .75 * hand) * mix(1., .22, W);
        if (hand > 0.) { vec3 q = r * 9.5; vec3 id = floor(q); vec4 h = h41(id.x * 1.7 + id.y * 57.3 + id.z * 113.1); vec3 e = (fract(q) - .5 - (h.xyz - .5) * .6); float big = max(.16, fwidth(q.y) * .7); col += mix(vec3(1., .72, .60), vec3(.95, .97, 1.1), h.w) * exp(-dot(e, e) / (big * big)) * step(.12, h.x) * (.9 + 4.2 * h.w * h.w) * hand * (.7 + .5 * sin(T * (2. + 5. * h.y) + 40. * h.z)); }
        col += COOL * rim * 1.15;
    }
    col += vec3(.70, .88, 1.18) * (2.3 * exp(-far2 / .0046) + .16 * exp(-far2 / .014)) + vec3(1., .70, .38) * .05 * exp(-far2 / .008); // the lamp
    o = vec4(whiteOf(col * w.light.w, T), 1.);
}
