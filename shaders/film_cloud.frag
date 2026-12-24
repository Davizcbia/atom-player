#version 440
#extension GL_GOOGLE_include_directive : require
// The easter egg's film part (Film.cpp): the planet's clouds, worked out once into a cube map (nothing is read from a picture).
// r: how thick the cloud is, g: fields of small heaped clouds, b: its fine grain, a: high thin veils.
#include "film_noise.glsl"
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
layout(std140, binding = 0) uniform U { vec4 face; } u; // which side of the cube; y: 1 (every loop's length goes with it: with lengths known beforehand the compilers write each loop out, and the graphics driver then sits on it for half a minute)
#define N(n) int(u.face.y * float(n) + .5)
vec3 dirOf(vec2 a) { a = a * 2. - 1.; int face = int(u.face.x + .5);
    if (face == 0) return vec3(1, -a.y, -a.x); if (face == 1) return vec3(-1, -a.y, a.x); if (face == 2) return vec3(a.x, 1, a.y);
    if (face == 3) return vec3(a.x, -1, -a.y); if (face == 4) return vec3(a.x, -a.y, 1); return vec3(-a.x, -a.y, -1); }
vec3 turnA(vec3 p, vec3 a, float g) { float c = cos(g), s = sin(g); return p * c + cross(a, p) * s + a * dot(a, p) * (1. - c); }
// Value noise and its slope.
vec4 nd(vec3 p) { vec3 i = floor(p), f = fract(p), w = f * f * f * (f * (f * 6. - 15.) + 10.), dw = 30. * f * f * (f * (f - 2.) + 1.);
    float a = h31(i), b = h31(i + vec3(1, 0, 0)), c = h31(i + vec3(0, 1, 0)), d = h31(i + vec3(1, 1, 0)), e = h31(i + vec3(0, 0, 1)), g = h31(i + vec3(1, 0, 1)), h = h31(i + vec3(0, 1, 1)), k = h31(i + vec3(1, 1, 1));
    float k1 = b - a, k2 = c - a, k3 = e - a, k4 = a - b - c + d, k5 = a - c - e + h, k6 = a - b - e + g, k7 = -a + b + c - d + e - g - h + k;
    return vec4(a + k1 * w.x + k2 * w.y + k3 * w.z + k4 * w.x * w.y + k5 * w.y * w.z + k6 * w.z * w.x + k7 * w.x * w.y * w.z,
                dw * vec3(k1 + k4 * w.y + k6 * w.z + k7 * w.y * w.z, k2 + k5 * w.z + k4 * w.x + k7 * w.z * w.x, k3 + k6 * w.x + k5 * w.y + k7 * w.x * w.y)); }
// The wind on the ball: eddies of every size, each carried by the bigger ones, along a slope field on the surface (so the air is
// neither made nor lost), and belts that blow round the globe. t: how long ago.
vec3 wind(vec3 p, float t, int octaves)
{
    vec3 g = vec3(0); float a = 1., f = 1.55; mat3 M = mat3(1.);
    for (int i = 0; i < N(octaves); i++) { g += a * f * (nd(M * p * f + float(i) * 7.7 + 1.3 + t * vec3(.22, .13, -.17) * (1. + float(i))).yzw * M); a *= .385; f *= 2.05; M = R3 * M; }
    float lat = p.y; return cross(p, g) * .62 + cross(vec3(0, 1, 0), p) * (.42 * cos(lat * 6.5) - .10);
}
// Noise of many sizes round 0, about -1 .. 1; keep: how strong each finer size is against the last.
float slope(vec3 i, vec3 f) { return dot(h33(i) * 2. - 1., f); }
float gn(vec3 p) { vec3 i = floor(p), f = fract(p), w = f * f * f * (f * (f * 6. - 15.) + 10.); const vec2 e = vec2(0, 1); // noise from slopes: no squares to be seen in it
    return mix(mix(mix(slope(i, f), slope(i + e.yxx, f - e.yxx), w.x), mix(slope(i + e.xyx, f - e.xyx), slope(i + e.yyx, f - e.yyx), w.x), w.y),
               mix(mix(slope(i + e.xxy, f - e.xxy), slope(i + e.yxy, f - e.yxy), w.x), mix(slope(i + e.xyy, f - e.xyy), slope(i + e.yyy, f - e.yyy), w.x), w.y), w.z); }
float fb(vec3 p, int o, float keep) { float a = 1., s = 0., n = 0.; for (int i = 0; i < N(o); i++) { s += a * gn(p); n += a * a; p = R3 * p * 2.03 + 3.7; a *= keep; } return s * 4.4 / sqrt(n); }
// How near the middle of a cell: 1 there, 0 between.
float cell(vec3 p) { vec3 is = floor(p), fs = p - is; float f1 = 9.; for (int x = -N(1); x <= N(1); x++) for (int y = -N(1); y <= N(1); y++) for (int z = -N(1); z <= N(1); z++) { vec3 g = vec3(x, y, z), r = g + .1 + .8 * h33(is + g) - fs; f1 = min(f1, dot(r, r)); } return 1. - min(sqrt(f1), 1.); }
// A stretch of weather round a place: 1 in its middle, 0 a good way off.
float at(vec3 d, vec3 c, float w) { vec3 e = d - normalize(c); return exp(-dot(e, e) / (w * w)); }
void main()
{
    vec3 d = normalize(dirOf(uv));
    // Where the air here came from: back along the wind. Big clouds keep their shape long and are drawn out far, small ones not.
    float eye = 0., arms = 0.; vec3 q = d;
    for (int i = 0; i < N(9); i++) { // a few storms wind it up further
        vec3 c = h33(vec3(float(i) * 5.7 + 1.3, 4.1, 8.9)) * 2. - 1.; c.y = sign(c.y) * mix(.25, .80, abs(c.y)); c = normalize(c);
        float w = mix(.08, .21, h11(float(i) + 2.5)), r = length(q - c) / w, up = c.y > 0. ? 1. : -1.; q = normalize(turnA(q, c, 3.4 * exp(-r * 1.15) * up));
        arms += exp(-r * r * .5); eye += exp(-r * r * 90.);
    }
    q = normalize(turnA(q, normalize(vec3(.30, -.73, .61)), 2.4 * exp(-length(q - normalize(vec3(.30, -.73, .61))) / .09)));
    vec3 turned = q, q1 = d, q2 = d;
    for (int i = 0; i < N(26); i++) q = normalize(q - wind(q, float(i) * .009, 4) * .009);
    for (int i = 0; i < N(9); i++) { q1 = normalize(q1 - wind(q1, float(i) * .005, 5) * .005); if (i == 2) q2 = q1; }
    // q: long ago, q1: a while ago, q2: just now
    // Where the show flies over them the clouds are worked out more finely. Fine noise smeared out along the wind draws them into threads.
    float along = max(max(at(d, vec3(.10, -.75, .65), .62), at(d, vec3(-.20, -.35, .90), .62)), max(at(d, vec3(-.55, .0, .80), .62), at(d, vec3(-.80, .35, .50), .62))); along = smoothstep(.10, .45, along);
    vec3 blow = wind(d, 0., 4); float Ls = 0., Lc = 0.;
    if (along > 0.) for (int i = 0; i < N(26); i++) { float w = 1. - float(i) / 26., x = float(i) - 8.7; vec3 p1 = normalize(d - blow * .0055 * x), p2 = normalize(d - blow * .0030 * x), p3 = normalize(d - blow * .0024 * (float(i) - 5.3));
        float n2 = vn3(R3 * p2 * 125.) - .5, n3 = vn3(R3 * p2 * 290.) - .5; Ls += w * (.20 * (vn3(R3 * p1 * 52.) - .5) + .30 * n2 + .26 * n3); if (i < 16) Lc += (1. - float(i) / 16.) * (.36 * (vn3(R3 * p3 * 125.) - .5) + .32 * (vn3(R3 * p3 * 290.) - .5)); }
    float lat = abs(d.y), belt = .05 * exp(-pow((lat - .10) / .12, 2.)) - .07 * exp(-pow((lat - .40) / .14, 2.)) + .08 * smoothstep(.55, .85, lat); // wet by the equator, dry further on, wet again
    float big = fb(q * 2.0 + 4., 3, .5), mid = fb(q * vec3(6., 8., 6.) + 9., 4, .55), strand = fb(q1 * vec3(17., 22., 17.) + 2., 7, .66), rag = fb(q2 * 70. + 5., 5, .70);
    float wet = big * .62 + mid * .36 + belt * 2. + .20 * arms - .24; // how much water the air holds
    // the weather where the show looks: a storm, open sea with small clouds, a front, banks of cloud
    vec3 dw = normalize(d + .10 * (vec3(vn3(d * 4.), vn3(d * 4. + 9.), vn3(d * 4. + 17.)) - .5) + .05 * (q - d));
    float crumbs = at(dw, vec3(-.12, -.24, .96), .25), calm = 0.;
    const vec4 kW[21] = vec4[](vec4(.27, -.80, -.52, .32), vec4(.50, -.78, -.36, .20), vec4(.09, -.99, .05, .22), vec4(.52, -.84, .18, .14), vec4(.34, -.93, -.12, .10), vec4(.45, -.82, .38, .11), vec4(.15, -.94, .32, .10), vec4(.33, -.66, .68, .09), vec4(.27, -.53, .80, .20), vec4(.0, -.58, .82, .13),
        vec4(-.12, -.24, .96, .25), vec4(-.45, -.30, .84, .13), vec4(-.63, .01, .77, .16), vec4(-.30, .21, .93, .27), vec4(-.23, .49, .84, .26), vec4(-.58, .60, .55, .34), vec4(-.56, .33, .76, .19), vec4(-.74, .0, .67, .10), vec4(-.77, .50, .30, .20), vec4(-.74, .62, .24, .24), vec4(-.62, .52, .58, .16));
    const float kTo[21] = float[](.42, .30, .75, .60, -.30, -.42, -.10, -.05, .55, .10, -1.0, -.25, .35, .62, .75, .42, .45, .0, .30, -.55, .48);
    for (int i = 0; i < N(21); i++) { float g = at(dw, kW[i].xyz, kW[i].w); wet = mix(wet, kTo[i] + .45 * wet, .92 * smoothstep(.12, .75, g)); calm = max(calm, smoothstep(.1, .8, g) * smoothstep(.4, .9, kTo[i])); }
    // how deep the cloud is: torn at every size down to the smallest, so that it frays out and is never flat inside
    float th = fb(q * vec3(16., 26., 16.) + 31., 7, .68), m = wet + (.22 * strand + .30 * th + .17 * rag) * (1. - .35 * calm);
    float thick = smoothstep(-1.25, 1.75, m); // (a long way from nothing to full: the sky seldom has hard edges)
    thick *= 1. - .85 * min(eye, 1.); thick += .05 * calm;
    // fields of small torn clouds over the open sea, thinning out and gathering again
    float open_ = smoothstep(.30, -.12, m), field = max(.8 * smoothstep(.05, .55, fb(q * 3.4 + 23., 3, .5)) * smoothstep(.97, .60, lat), smoothstep(.12, .5, crumbs));
    vec3 hp = q2 + .016 * (vec3(vn3(q2 * 60.), vn3(q2 * 60. + 9.), vn3(q2 * 60. + 17.)) - .5) + .007 * (vec3(vn3(q2 * 170.), vn3(q2 * 170. + 9.), vn3(q2 * 170. + 17.)) - .5);
    vec3 hq = q2 + .034 * (vec3(vn3(q2 * 34.), vn3(q2 * 34. + 9.), vn3(q2 * 34. + 17.)) - .5) + .016 * (vec3(vn3(q2 * 95.), vn3(q2 * 95. + 9.), vn3(q2 * 95. + 17.)) - .5); // (the larger ones are pulled about more: torn, with arms)
    float crowd = fb(q1 * 9. + 7., 3, .6), tear = fb(q2 * 110. + 13., 5, .75), t1 = cell(hq * 23.) * 1.75 - 1.05 + .13 * crowd + .17 * tear, t2 = cell(hp * 47. + 5.) * 1.5 - 1.02 - .10 * crowd + .20 * tear;
    // On that way: rows of small clouds that run out from many middles like spokes, and next to them open sea full of single torn crumbs.
    float rows_ = smoothstep(.12, .70, at(dw, vec3(-.20, -.38, .90), .27)), torn = smoothstep(.10, .60, at(dw, vec3(-.42, -.10, .90), .29)) * (1. - smoothstep(.15, .5, at(dw, vec3(-.74, -.13, .66), .18))), spokes = 0., crumb = 0., sheet = 0., grain = 0.;
    if (along > 0.) {
        float f60 = fb(d * 60. + 5., 5, .72), big2 = fb((d + .03 * (vec3(vn3(d * 20.), vn3(d * 20. + 9.), vn3(d * 20. + 17.)) - .5)) * vec3(7., 15., 7.) + 9., 5, .55);
        vec3 qs = normalize(turned - blow * .10); float ts = fb(qs * vec3(14., 24., 14.) + 31., 7, .70);
        float smooth_ = max(smoothstep(.15, .7, at(dw, vec3(-.74, -.13, .66), .15)), .7 * smoothstep(.15, .7, at(dw, vec3(-.80, .52, .25), .26))), bank = smoothstep(.12, .6, at(dw, vec3(-.62, .24, .74), .15)); // (a stretch of plain bright haze, and a bank of thick cloud after it)
        float wide2 = fb(qs * vec3(5., 8., 5.) + 47., 4, .55); // whole tongues of cloud with open sea between them
        sheet = smoothstep(-1.3, 2.0, 1.15 * wet + .85 * wide2 + (.70 * ts + .55 * Ls + .26 * f60) * (1. - .72 * smooth_) - .05 + .60 * smooth_ + .9 * bank - .75 * smoothstep(.15, .8, at(dw, vec3(.12, -.90, .42), .30))); grain = .12 * f60 + .10 * Ls;
        if (rows_ > 0.) { vec3 p = d * 12. + .55 * vec3(vn3(d * 15.), vn3(d * 15. + 5.), vn3(d * 15. + 11.)), is = floor(p), o_ = vec3(0);
            for (int x = -N(1); x <= N(1); x++) for (int y = -N(1); y <= N(1); y++) for (int z = -N(1); z <= N(1); z++) { vec3 g = is + vec3(x, y, z), e = p - g - .1 - .8 * h33(g); float r2 = dot(e, e); o_ += e / (sqrt(r2) + .02) * exp(-r2 * 9.); }
            o_ = normalize(o_ - d * dot(o_, d) + 1e-5); vec3 b = d + .006 * (vec3(vn3(d * 80.), vn3(d * 80. + 9.), vn3(d * 80. + 17.)) - .5); float s1 = 0., s2 = 0.;
            for (int i = -N(4); i <= N(4); i++) { float w = 1. - abs(float(i)) / 5.; s1 += w * (vn3(R3 * (b + o_ * float(i) * .0017) * 330.) - .5); s2 += w * (vn3((b + o_ * float(i) * .0013) * 520.) - .5); }
            spokes = s1 / 0.540 * .8 + s2 / 0.502 * .6; float G = smoothstep(-1.6, 1.7, .38 * spokes * smoothstep(1.4, -.3, big2) + 1.10 * big2 + .55 * wet + .30 * f60 + .35 * Ls); sheet = mix(sheet, G, rows_); grain = mix(grain, .10 * spokes, rows_); }
        if (torn > 0.) { vec3 wn = normalize(blow), b = d + .014 * vec3(gn(d * 34.), gn(d * 34. + 9.), gn(d * 34. + 17.)) + .012 * vec3(gn(d * 85.), gn(d * 85. + 9.), gn(d * 85. + 17.)); b -= wn * dot(b, wn) * .35;
            float A = smoothstep(-.5, 1.3, 2.7 * (cell(b * vec3(45., 53., 45.)) - .54) + .42 * fb(d * 70., 4, .72) + .55 * Lc + .52 * fb(d * 7. + 7., 4, .6) - .06); crumb = min(1.2 * pow(A, 1.3), 1.); grain = mix(grain, .18 * Lc, torn); } }
    float heap = max(smoothstep(-.06, .50, t1), .62 * smoothstep(.0, .45, t2) * smoothstep(-.5, .8, crowd)) * open_ * field;
    // here and there a thin sheet has curdled into small cells and ripples
    float curd = smoothstep(.10, .75, fb(q1 * 5.5 + 41., 3, .55)) * smoothstep(-.35, .05, m) * smoothstep(.80, .30, m), grid = cell((hp + .006 * vec3(sin(q1.y * 260. + 9. * crowd))) * vec3(92., 118., 92.) + 3.);
    thick = mix(thick, thick * (.35 + 1.15 * smoothstep(.25, .75, grid)), .75 * curd);
        heap = mix(heap, crumb * torn * smoothstep(.85, .45, sheet), along); thick = mix(thick, sheet * (1. - .75 * torn * smoothstep(.75, .35, sheet)), along);
    float veil = smoothstep(-.5, 1.7, th + .9 * mid + .5 * strand) * smoothstep(-1., .1, wet);
    float det = mix(.30 * strand + .32 * rag, 2. * grain, along);
    o = vec4(sat(thick), sat(heap), sat(.5 + det * .5), sat(veil));
}
