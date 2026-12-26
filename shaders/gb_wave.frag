#version 440
#extension GL_GOOGLE_include_directive : require
// How high every place of the cloth lies above the smooth shape: waves that run through it, wrinkles, and at first the pieces it rises in.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
#include "gb.glsl"
vec2 g2(vec2 p) { float a = 6.2831853 * h21(p); return vec2(cos(a), sin(a)); }
float gn(vec2 p) { vec2 i = floor(p), f = p - i, w = f * f * f * (f * (f * 6. - 15.) + 10.); return 1.4 * mix(mix(dot(g2(i), f), dot(g2(i + vec2(1, 0)), f - vec2(1, 0)), w.x), mix(dot(g2(i + vec2(0, 1)), f - vec2(0, 1)), dot(g2(i + vec2(1, 1)), f - vec2(1, 1)), w.x), w.y); }
void main()
{
    vec2 m = uv * 3. - 1.5; float T = u.clock.z;
    vec2 q = m * 1.5 + vec2(.13 * T, -.05 * T); vec2 bend = vec2(gn(q * .7 + 9.), gn(q * .7 - 5.)) * .55;
    float big = gn(q + bend) + .45 * gn(q * 1.9 - bend * 1.4 + vec2(-.11 * T, .07 * T));
    vec2 k = m * 4.6 + bend * 2.2 + vec2(.10 * T, .16 * T); float a = gn(k), b = gn(k * vec2(2.3, 1.7) + a * .8 + vec2(-.2 * T, .1 * T)), c = gn(k * 4.7 + b);
    float fine = a * .55 + (.5 - abs(b)) * .34 + c * .10;
    float z = m.x * cos(u.turn.x) - m.y * sin(u.turn.x); float in1 = exp(-pow(length(m) / max(u.last.w, .05), 4.)); // they start in the middle and spread
    float h = (u.pull.z * big + u.pull.w * fine * mix(.22, 1., smoothstep(.75, -.35, z))) * in1; // fewer wrinkles on the side towards us
    if (u.more.x < 2.) { // It comes in pieces, as measured: a few stand there at full height first, then each grows sideways until they have closed up.
        float t = u.more.x, n = gn(m * 2.6 + 3.1) * .34 + gn(m * 6.3) * .26 + gn(m * 14.) * .16, when = 9.;
        // the block at the front corner (1, -1): straight edges
        vec2 e = max(vec2(.78 - m.x, m.y + .64), 0.); float a = max(e.x / .80, e.y / .46); when = min(when, a > 0. ? a + .15 : -.12);
        // the lump in the middle, those at the left corner, at the back and at the right edge
        vec4 lump[7] = vec4[](vec4(.38, -.12, .36, .02), vec4(-.95, -.95, .13, -.10), vec4(-.52, -.72, .20, .0), vec4(-.38, .62, .06, .12), vec4(.98, .30, .10, .30), vec4(-.95, .15, .10, .34), vec4(.30, .98, .08, .46));
        for (int i = 0; i < 7; i++) { float d = length(m - lump[i].xy) - lump[i].z * (1. + .8 * n); when = min(when, lump[i].w + max(d, -.04) / mix(.30, .43, smoothstep(.3, 1., t)) + n * .62 * smoothstep(0., .16, d)); } // their tops are even, their edges ragged
        when = min(when, 1.20 + n * .30); float late = max(when - t, 0.); h -= 8.5 * pow(late / .95, 1.85);
    }
    o = vec4(h, 0, 0, 1);
}
