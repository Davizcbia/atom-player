#version 440
#extension GL_GOOGLE_include_directive : require
// Every line of light of the beginning, as one curved strip: the wings of the one who is made of light, the ribbons that come from outside and wind round the two.
layout(location = 0) out vec2 at;          // across, along
layout(location = 1) flat out vec4 look;   // kind, chance, its length, chance
layout(location = 2) out vec4 way;         // how far from the body, how much of it is drawn, how bright, side
#include "ph_pose.glsl"
#include "dw_now.glsl"
const int WINGS = 1342, ARCS = 140, COILS = 24, SEG = 44; // and 900 grains of dust
vec2 curve(vec2 a, vec2 b, vec2 c, vec2 d, float t) { float s = 1. - t; return a * s * s * s + b * 3. * s * s * t + c * 3. * s * t * t + d * t * t * t; }
vec2 aim(float deg) { return vec2(cos(radians(deg)), sin(radians(deg))); }
// How the threads of her wings run, from the uppermost (0) to the innermost (1): six of them from root to end, first stretched, then bent like sickles.
void feather(float up, float curl, out vec2 A, out vec2 B, out vec2 C, out vec2 D)
{
    const vec2 K[48] = vec2[48](
        vec2(.10, .31), vec2(.30, .46), vec2(.55, .45), vec2(1.00, .33), vec2(.10, .27), vec2(.32, .35), vec2(.62, .34), vec2(1.00, .20), vec2(.10, .22), vec2(.32, .26), vec2(.58, .20), vec2(.96, .04),
        vec2(.10, .19), vec2(.32, .23), vec2(.58, .13), vec2(.92, -.04), vec2(.07, .145), vec2(.27, .16), vec2(.50, .06), vec2(.76, -.14), vec2(.05, .120), vec2(.21, .095), vec2(.36, .04), vec2(.375, -.10),
        vec2(.10, .33), vec2(.33, .45), vec2(.62, .42), vec2(1.05, .335), vec2(.10, .28), vec2(.32, .335), vec2(.64, .335), vec2(1.02, .185), vec2(.10, .225), vec2(.32, .25), vec2(.58, .18), vec2(1.00, .01),
        vec2(.10, .20), vec2(.34, .27), vec2(.60, .16), vec2(1.00, -.15), vec2(.07, .155), vec2(.29, .19), vec2(.52, .10), vec2(.74, -.07), vec2(.05, .135), vec2(.21, .125), vec2(.38, .06), vec2(.385, -.15));
    float y = clamp(up, 0., 1.) * 4.999, f = fract(y); int n = int(y) * 4; f = mix(f, f * f * (3. - 2. * f), .5);
    A = mix(mix(K[n], K[n + 4], f), mix(K[n + 24], K[n + 28], f), curl); B = mix(mix(K[n + 1], K[n + 5], f), mix(K[n + 25], K[n + 29], f), curl);
    C = mix(mix(K[n + 2], K[n + 6], f), mix(K[n + 26], K[n + 30], f), curl); D = mix(mix(K[n + 3], K[n + 7], f), mix(K[n + 27], K[n + 31], f), curl);
}
void main()
{
    int i = gl_InstanceIndex; if (u.a.w < -37.05 && i < WINGS) i += WINGS; /* Direct3D counts from 0 wherever a draw begins (Phoenix.cpp: who) */ float T = u.a.w, v = float(gl_VertexIndex >> 1) / float(SEG), x = float(gl_VertexIndex & 1) * 2. - 1., depth = 0., bright = 1., drawn = 1., thick = 1., kind = 0., len = 1., side = (i & 1) == 0 ? -1. : 1.; vec4 h = h41(float(i) + .5), g = h41(float(i) * 1.7 + 91.);
    gl_Position = vec4(0, 0, -1, 1); at = vec2(x, v); look = vec4(0); way = vec4(0); vec4 body; vec2 A, B, C, D, p, p1; vec2 bulge = vec2(0.); float reach = 1.;
    if (i < WINGS) {
        body = w.light; if (body.w <= 0.) return; float open = w.more.x, curl = w.more.y; int j = i / 2;
        if (i >= WINGS - 2) { // the light of her breast lies in the air behind her
            vec2 q = vec2((v - .5) * 1.7 - .012, i == WINGS - 1 ? .20 : .33); A = B = C = D = q; p = q; p1 = q + vec2(.001, 0.); kind = 7.; depth = .72; len = 1.; thick = 1.; bright = 1.;
        } else if (j < 460) { // threads that go out from her back, over and down, many of them close together like the barbs of a feather: a spark runs out along every one
            float u0 = (float(j) + h.x) / 460., n = floor(u0 * 21.), u1 = (n + .5 + .5 * (h11(n * 7.7 + 3.) - .5)) / 21., beat = sin(T * .80 - u0 * 1.1); vec2 a0, b0, x0;
            feather(u0, curl, a0, b0, C, D); feather(mix(u0, u1, .40), curl, A, B, C, x0); feather(mix(u0, u1, .55), curl, A, x0, x0, D); A = a0 + vec2(-.05 + .05 * g.x, .012 * (g.y - .5) - .045 * h.z * h.z * smoothstep(.72, 1., u0)); B = mix(b0, B, .5);
            D += (vec2(h.y, g.y) - .5) * vec2(.05, .035) + vec2(0., .014 * beat * (1. - u0)); C += vec2(0., .008 * beat); reach = mix(.42, 1., sqrt(h.w)) * mix(.12, 1., open); len = 1.; thick = .16 + .20 * g.z; bright = (.30 + .40 * g.w) * mix(1., .55, smoothstep(.80, 1., u0)); depth = .68; kind = 0.;
        } else if (j < 468) { // loose threads and strings of dots round her legs
            int n = j - 460; float out1; bool dots = side > 0. && n < 3;
            if (side > 0.) { if (n < 2) { A = vec2(.045, -.165 - .01 * float(n)); D = vec2(.030 + .012 * float(n), -.315 + .03 * float(n)); out1 = .046 - .012 * float(n); } else if (n == 2) { A = vec2(.095, .06); D = vec2(.072, -.075); out1 = .040; } else if (n < 5) { A = vec2(.100, .11 - .03 * h.x); D = vec2(.092, .02 - .03 * h.y); out1 = .010 + .014 * h.z; } else { A = vec2(.045, -.15 - .10 * h.x); D = A - vec2(.006, .07); out1 = .010 + .018 * h.z; } }
            else { if (n < 3) { A = vec2(.022, -.095 - .01 * h.x); D = vec2(.012, -.165 + .015 * h.y); out1 = .022 + .013 * float(n); } else if (n < 5) { A = vec2(.085, .08 - .04 * h.x); D = vec2(.055, -.02 - .03 * h.y); out1 = .012 + .014 * h.z; } else { A = vec2(.012, -.24 - .05 * h.x); D = A - vec2(0., .05); out1 = .010 + .012 * h.z; } }
            out1 *= 1. + .10 * sin(T * .7 + h.w * 9.); B = A + vec2(out1 * 1.2, -.012); C = D + vec2(out1 * 1.7, .045); kind = 8.; thick = dots ? .34 : .24; bright = dots ? .72 : .26; len = .2;
        } else if (j < 520) { // fine hair of light that hangs from their lower edge
            feather(.80 + .20 * h.x, curl, A, B, C, D); D += (D - C) * (.15 + .9 * h.z) + vec2(.05 * (h.y - .5) + .008 * sin(T * .9 + h.x * 5.), 0.); reach = .3 + .7 * open; kind = 5.; thick = .45; bright = .10 + .16 * h.w; depth = .68; len = .5;
        } else if (j < 590) { // long veils of rosy dust that go on through the ring of fire
            float n = floor(h.x * 6.); feather(n * .125 + .05 * (h.y - .5) + (n > 4.5 ? .05 : 0.), curl, A, B, C, D); vec2 way1 = D - C; C += way1 * .35; D += way1 * (.55 + .7 * h.z) + vec2(0., .012 * sin(T * .7 + n)); reach = .1 + .9 * open; kind = 6.; thick = 1.4 + 4.6 * h.z * g.x; bright = .45 + .6 * h.w; depth = .69; len = 1.5;
        } else { // long feathers that hang, first bent like sickles, then stretched
            int n = (j - 590) % 10, m = n < 5 ? 0 : n < 8 ? 1 : 2; float k = (h.x - .5) * 2., beat = sin(T * .8);
            if (m == 0) { A = mix(vec2(.10, .17), vec2(.10, .19), curl); B = mix(vec2(.36, .15), vec2(.34, .20), curl); C = mix(vec2(.60, -.02), vec2(.665, -.02), curl); D = mix(vec2(.744, -.188), vec2(.614, -.291), curl); }
            else if (m == 1) { A = vec2(.10, .18); B = mix(vec2(.40, .15), vec2(.36, .24), curl); C = mix(vec2(.68, -.03), vec2(.66, .13), curl); D = mix(vec2(.919, -.28), vec2(.97, -.18), curl); }
            else { A = vec2(.10, .16); B = mix(vec2(.26, .14), vec2(.27, .17), curl); C = mix(vec2(.38, .02), vec2(.41, .03), curl); D = mix(vec2(.385, -.14), vec2(.41, -.19), curl); }
            D.y += .012 * beat; reach = .2 + .8 * open; len = 1.; bulge = normalize(vec2(.55, 1.)) * k * (m == 0 ? .025 : .017) * mix(1., 1.1, curl); thick = .55; kind = 1.; bright = (m == 0 ? .17 : m == 1 ? mix(.11, .025, curl) : .035) * (.3 + 1.2 * h.y * h.y); depth = .67;
        }
        if (kind != 7.) { A = A * 1.127 + vec2(0., .008); B = B * 1.127 + vec2(0., .008); C = C * 1.127 + vec2(0., .008); D = D * 1.127 + vec2(0., .008); } // measured in other units: now in her heights
        A.x *= side; B.x *= side; C.x *= side; D.x *= side; bulge.x *= side;
    } else {
        body = w.couple; if (body.w <= 0.) return; int j = i - WINGS;
        if (j < ARCS) { // from all sides ribbons come to them, thin and full of dust; the first four one can follow
            float ts = j < 4 ? (j == 0 ? -53.4 : j == 1 ? -53.0 : j == 2 ? -49.3 : -48.7) : -47.6 + 9.6 * pow((float(j) - 3.) / float(ARCS - 4), .62); drawn = (T - ts) / (1.4 + .9 * h.x); if (drawn <= 0.) return; kind = 2.; float a = 6.2832 * fract(float(j) * .381966 + .11), low = smoothstep(.35, -.35, sin(a)), s1 = cos(a) < 0. ? -1. : 1., L = 1.60 + .8 * h.y, turn = (h.z < .28 * (1. - low) ? .7 : -1.) * s1 * (.25 + 1.0 * h.z), wave = (g.x - .5) * 1.1;
            D = vec2(.04 + .20 * cos(a) + .10 * (h.w - .5), .20 + .24 * sin(a) + .12 * (g.y - .5)); C = D + aim(degrees(a + wave)) * L * (.28 + .14 * g.w); B = D + aim(degrees(a + turn * .45 - wave * .5)) * L * .72; A = D + aim(degrees(a + turn)) * L * 1.15;
            thick = .60 + .80 * g.w * g.w; bright = .30 + .55 * h.w * h.w; side = s1;
            if (j == 0) { A = vec2(-1.16, -1.02); B = vec2(-.96, -.10); C = vec2(-.46, -.02); D = vec2(-.10, .25); } else if (j == 1) { A = vec2(1.98, .02); B = vec2(1.35, .30); C = vec2(.70, .08); D = vec2(.10, .26); depth = .64; } else if (j == 2) { A = vec2(-1.90, -.70); B = vec2(-1.2, -.15); C = vec2(-.70, .30); D = vec2(-.10, .27); } else if (j == 3) { A = vec2(2.05, -.52); B = vec2(1.40, -.02); C = vec2(.90, .30); D = vec2(.10, .30); depth = .64; }
            if (j < 4) { thick = 1.05; bright = 1.05; } else if (g.z < .5) depth = .64;
            len = distance(A, D) * 1.15;
        } else if (j < ARCS + COILS) { // sparks run round them in wide flat rings and draw their light after them
            j -= ARCS; float ts = -47.4 + 6.0 * pow(float(j) / float(COILS), .8); if (T < ts) return; kind = 3.; bool high = j % 4 == 3; float y0 = high ? mix(.12, .36, h.z) : mix(-.40, .08, fract(float(j) * .618 + .3)), R = high ? .24 + .13 * h.x : mix(.15, .50, smoothstep(-.44, -.20, y0)) * (.58 + .50 * h.x), speed = 2.6 + 1.6 * h.y, span = min(speed * (T - ts), 6.0 + 3. * g.y), f0 = g.x * 6.2832 + speed * (T - ts);
            #define RING(s) (vec2(mix(.10, .02, smoothstep(-.4, -.1, y0)) + .05 * (g.z - .5) + R * cos(f0 - span * (s)), y0 + R * (.085 + .06 * g.w) * sin(f0 - span * (s)) + (high ? .55 : .10) * (h.w - .5) * R * 2. * cos(f0 - span * (s))))
            p = RING(v); p1 = RING(v + .01); depth = .5 + .14 * sin(f0 - span * v); len = R * span; thick = .85 + .6 * h.w; bright = .75 + .5 * g.w; drawn = T - ts;
        } else { // dust in the air
            float on = smoothstep(-51.5, -48.5, T); if (h.w > on) return; kind = 4.; if (v > .03) return; float life = 3. + 3. * g.x, n = floor(T / life + h.x), a = fract(T / life + h.x); vec4 k = h41(float(i) * .61 + n * 3.7);
            p = (k.xy - .5) * vec2(3.2, 1.8) + .06 * vec2(sin(T * .4 + k.z * 6.), a); p1 = p + vec2(.0001, 0.); bright = sin(a * 3.1416) * (.35 + 1.4 * k.w * k.w * k.w) * (.6 + .4 * sin(T * (4. + 7. * k.z) + 40. * k.w)); thick = .30 + .22 * k.w; v = v > 0. ? 1. : 0.; at.y = v;
        }
    }
    if (kind < 2.5 || (kind > 4.5 && kind != 7.)) { p = curve(A, B, C, D, v * reach) + bulge * sin(3.1416 * pow(v, 2.6)); p1 = curve(A, B, C, D, (v + .01) * reach) + bulge * sin(3.1416 * pow(min(1., v + .01), 2.6)); }
    if (kind < .5) { vec2 wv = vec2(0., .0036 * smoothstep(0., .12, v)); p += wv * sin(abs(p.x) * 27. - T * 1.1 + p.y * 34. + h.y * 1.5); p1 += wv * sin(abs(p1.x) * 27. - T * 1.1 + p1.y * 34. + h.y * 1.5); }
    if (kind > 1.5 && kind < 2.5) p += .012 * vec2(sin(v * 9. + T * .8 + h.x * 9.), cos(v * 7. - T * .6 + h.y * 9.)) * (1. - v);
    vec2 s0 = body.xy + vec2(p.x, -p.y) * body.z, s1 = body.xy + vec2(p1.x, -p1.y) * body.z, d = s1 - s0; d = length(d) > 1e-7 ? normalize(d) : vec2(1, 0);
    float scale = body.z / .187, R1 = (kind > 4.5 ? .00062 : kind > 3.5 ? .00105 : kind > 2.5 ? .0024 : kind > 1.5 ? .0040 * mix(1., .45, v * v) : .00062) * thick * u.a.z * pow(scale, kind > 1.5 ? 1. : .6), R = kind > 1.5 && kind < 4.5 ? max(R1, kind > 3.5 ? 1.1 : 1.6) * (kind > 3.5 ? 1. : 1.7) : max(R1, .85) * 1.6; bright *= kind > 1.5 && kind < 4.5 ? 1. : min(1., R1 / .53 / 1.6);
    if (kind == 7.) R = .62 * body.z * u.a.z;
    if (kind > 1.5 && kind < 4.5) len *= body.z * u.a.z / (2. * R); // in its own widths
    if (kind > 3.5 && kind < 4.5) s0 += d * (v * 2. - 1.) * R / u.a.z;
    look = vec4(kind, h.x, len, g.x); way = vec4(kind < 1.5 || kind > 4.5 ? abs(p.x) : length(p - vec2(.05, .25)), drawn, bright * body.w * (1. - blind(T)), side); gl_Position = seen(s0 + vec2(-d.y, d.x) * x * R / u.a.z, depth);
}
