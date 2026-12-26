#version 440
#extension GL_GOOGLE_include_directive : require
// The second drop (Film.cpp): curtains of light that fly in from behind the horizon, along the planet's dark side, over the viewer's
// head. They are a few layers of thin cloth, each drawn out along the way they fly; far away they meet at a point well below the picture.
#include "film_noise.glsl"
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
layout(std140, binding = 0) uniform U {
    vec4 view;  // pixels per unit of the film (its width is 1), width, height, film time
    vec4 from;  // where they come from: x, y; how strong they are; how red the hour is
    vec4 beat;  // since the last beat's flare; its strength; the haze over the horizon; how many curtains
    vec4 ball;  // the planet
    vec4 sky;   // how bright the curtains are, how many single comets fly, the flash of the newest, how many great banks
    vec4 comet[28]; vec4 bank[36]; // three each: its angle, half its width, where it begins, how far it reaches; colour of its head, strength; colour of the rest, its own number; two each: where its head is, which way it lies, half its width; strength, its number + colour of the head, how cold it is (hundredths) + colour of the tail, its cloud
} u;
vec3 hue(float h, float red) // the show's colours: azure, ice, coral, orange, violet; then for a few seconds pale pink, orange, magenta, rose, blue; later coral, orange, crimson, peach, rose
{
    vec3 a = h < .36 ? vec3(.02, .32, 1.35) : h < .62 ? vec3(.20, .66, 1.30) : h < .74 ? vec3(1.35, .26, .17) : h < .82 ? vec3(1.70, .42, .04) : vec3(.72, .20, 1.25);
    vec3 b = h < .34 ? vec3(1.35, .27, .22) : h < .56 ? vec3(1.60, .27, .05) : h < .72 ? vec3(.95, .05, .11) : h < .88 ? vec3(1.30, .34, .27) : vec3(1.10, .12, .34);
    vec3 m = h < .30 ? vec3(1.25, .62, 1.05) : h < .46 ? vec3(1.75, .46, .18) : h < .66 ? vec3(1.15, .22, .72) : h < .84 ? vec3(1.50, .55, .48) : vec3(.40, .48, 1.30);
    return red < .5 ? mix(a, m, red * 2.) : mix(m, b, red * 2. - 1.);
}
// The hour's colours, one running into the next: azure, cyan, lilac, coral; then pink, white lilac, orange, rose, violet; then red, coral, crimson, orange, rose.
vec3 pick(float h, vec3 a, vec3 b, vec3 c, vec3 d, vec3 e) { h = fract(h) * 5.; float f = smoothstep(.28, .72, fract(h)); int i = int(h); return i == 0 ? mix(a, b, f) : i == 1 ? mix(b, c, f) : i == 2 ? mix(c, d, f) : i == 3 ? mix(d, e, f) : mix(e, a, f); }
vec3 pal(float h, float mid_, float low_)
{
    vec3 cold = pick(h, vec3(.0, .15, 1.), vec3(.06, .52, 1.), vec3(.50, .36, 1.), vec3(1., .20, .10), vec3(.02, .22, 1.));
    vec3 pink = pick(h, vec3(1., .38, .78), vec3(.82, .62, 1.), vec3(1., .30, .12), vec3(1., .34, .52), vec3(.50, .32, 1.));
    vec3 hot = pick(h, vec3(1., .09, .055), vec3(1., .26, .19), vec3(1., .07, .16), vec3(1., .17, .035), vec3(1., .22, .28));
    return mix(mix(cold, pink, mid_), hot, low_);
}
// A line wherever the noise passes its middle, w wide everywhere: how steep the noise is there does not matter.
float thin(float x, float w)
{
    float v = vn1(x), g = abs(vn1(x + .04) - vn1(x - .04)) / .08, d_ = abs(v - .5) / max(g, .40) / w;
    return exp(-d_ * d_) * .75 + .25 * exp(-d_ * .8);
}
// One layer of cloth. j: which; many: how much of the sky it covers. The viewer flies through them: whatever hangs there keeps its place in 1 / r + V * T, so
// it shoots out from behind the horizon and is past within a quarter of a second. One piece follows the other.
vec3 sheet(float a, float r, float lz, float j, float T, float many, float mid_, float low_)
{
    float V = 15. + 9. * h11(j * 2.3 + .7), P = 4.6 + .7 * j, W = 1. / r + V * T, ph = W / P + 1.25 * vn1(a * 2.1 + j * 17.3) + .16 * vn1(a * 12. + j * 5.), gen = floor(ph), f = 1. - (ph - gen); // f: 0 at its head, 1 where it ends
    vec2 sd = vec2(h11(j * 3.1 + gen * 1.7 + .3), h11(j * 5.3 + gen * 2.9 + .7)) * 40.;
    float ang = a + .018 * (vn2(vec2(lz * 3.6 + sd.x, a * 4.)) - .5) + .0060 * (vn2(vec2(lz * 11. + sd.y, a * 13.)) - .5) + .0018 * (vn2(vec2(lz * 27. + sd.x, a * 37.)) - .5); // each strand wavers in its own way
    float n1 = fbm2(vec2(ang * 3.6 + sd.x, W * .10 + sd.y), 4), thr = mix(.66, .50, many);
    float body = smoothstep(thr - .06, thr + .26, n1); body *= body; float sheer = .09 * smoothstep(thr - .14, thr + .03, n1);
    // folds and threads; far away, where they would be finer than a pixel, they melt together
    float px = 1. / (u.view.x * max(r, .02)), t1 = vn2(vec2(ang * 24. + sd.y, W * .22)), t2 = vn2(vec2(ang * 66. + sd.x, W * .30)), t3 = vn2(vec2(ang * 165. + sd.y, W * .36));
    float m2 = smoothstep(.5, .12, 66. * px), m3 = smoothstep(.5, .12, 165. * px), calm = smoothstep(.45, .75, vn1(ang * 1.9 + sd.y * 1.7)), comb = .70 * t1 + .23 * mix(.5, t2, m2) + .07 * mix(.5, t3, m3), fold = .16 + 2.2 * pow(smoothstep(.26, .84, comb), 1.5); // here it hangs in smooth broad banks, there in threads
    fold = mix(fold, .32 + .92 * t1, .42 + .37 * calm);
    // every fold begins softly, with its strongest colour; upwards it pales and thins out
    float q = f + .10 * (t2 - .5), tail = smoothstep(.0, .36, q) * (.08 + 1.25 * exp(-max(q - .16, 0.) * 2.6)) * smoothstep(1., .62, f);
    vec3 A = pal(vn1(ang * 2.4 + sd.x * 1.3) * 1.7 + h11(j + gen * .37), mid_, low_), B = mix(A, vec3(dot(A, vec3(.3, .4, .3))) * mix(mix(vec3(.80, 1.05, 1.35), vec3(1.2, 1., 1.15), mid_), vec3(1.35, .75, .72), low_), .24);
    vec3 col = mix(A * 1.30, B * .85, smoothstep(.1, .8, q + .4 * (t1 - .5)));
    float la = ang * 15. + sd.x + .10 * vn1(W * .8 + sd.y), lk = max(mix(.07, .24, vn1(la * .37 + sd.x + W * .5)), 24. * px); // single bright lines, some finer, some softer
    col += mix(A, vec3(1.1, 1.05, 1.25), .22) * thin(la, lk) * smoothstep(.45, .85, vn1(la * .61 + sd.y + W * .4)) * .55;
    return (col * (body * fold + sheer * (.5 + t1)) + vec3(.0)) * tail * 1.45 * smoothstep(.10, .24, r) * (.35 + 1.6 * h11(gen * 3.7 + j) * h11(gen * 3.7 + j) + .5 * vn1(a * 2.3 + sd.y));
}
// One great bank of light (Film.cpp, kBanks): a thick bundle of strands that hides what is behind it. b: its angle, half its width, 1 / r where its head is and
// how much of 1 / r it reaches over. x, y, z: its light; w: how much of it covers.
vec4 bank(float a, float r, float lz, float T, vec4 b, vec4 head, vec4 rest)
{
    float d = (a - b.x) / b.y; if (abs(d) > 2.4) return vec4(0);
    // Inverse distance moves uniformly. A narrow leading tuft opens out
    // behind the head. Give each strand its own length and bend.
    float id = abs(rest.w), l = b.z - 1./r, f = l/b.w;
    if (f < -.32 || f > 1.48) return vec4(0.);
    float u0 = lz*5. + id;
    float bend = .013*(vn1(u0*.7)-.5) + .0030*(vn1(u0*2.6)-.5);
    float angle = a + bend;
    float wave = vn2(vec2(28.*angle+id, l*1.45));
    float hair = vn2(vec2(98.*angle+id+.84*wave,l*2.1));
    float fringe = vn2(vec2(178.*angle+id+1.65*wave,l*2.9));
    float q = f - .16*(wave-.5) - .11*(hair-.5);
    float open_ = .13 + .93*smoothstep(-.10,.95,q);
    float x = ((angle-b.x)/b.y + .38*(wave-.5) + .15*(hair-.5))/open_;
    // Its head is drawn out along its way, and the further out it has come the less of a head there is: never a round spot.
    float far_ = smoothstep(.66,.40,1./b.z);
    float tip = .72*exp(-x*x*2.2 - (q < .20 ? 26. : 7.)*(q-.20)*(q-.20))*far_*(.45+.95*smoothstep(.25,.75,.6*wave+.4*hair));
    float tail = smoothstep(-.24,.44,q)*smoothstep(1.25,.34,q);
    // Silk, not hair: a few soft folds, and running through them some thin bright lines, white in the middle, blue on one side and warm on the other.
    float silk = .74*wave + .20*hair + .06*fringe;
    float evening = smoothstep(144.,146.,T)*smoothstep(152.9,151.5,T), plume = exp(-x*x*mix(1.18,.62,evening))*tail*(.10+1.18*pow(smoothstep(.22,.84,silk),1.4))*mix(1.,.22+1.30*smoothstep(.12,.88,.72*hair+.28*fringe),max(.75*evening,.68))*(.58+.60*smoothstep(.2,.8,fringe)); // combed into strands, never one flat patch with a hard edge
    float xs = (angle-b.x)/b.y, at_ = xs*2.9 + id*3.1 + .10*(vn1(l*1.7+id)-.5) + .018*(vn1(l*6.+id*2.)-.5);
    float px = 2.9/(b.y*u.view.x*max(r,.02)), wide_ = max(mix(.075,.24,vn1(at_*.41+id*2.+l*1.7)), 1.6*px);
    float n0 = thin(at_,wide_), n1 = thin(at_+.09,wide_*1.7), n2 = thin(at_-.09,wide_*1.7);
    float some = smoothstep(.30,.75,vn1(at_*.73+id+l*1.6)), edge_ = exp(-xs*xs*1.1)*tail*some;
    float line_ = n0*edge_, cool_ = n1*edge_, warm_ = n2*edge_;
    float fade = smoothstep(2.4,1.65,abs(d));
    vec3 col = mix(head.rgb,rest.rgb,smoothstep(.10,.70,q+.30*(wave-.5)));
    float sunset = smoothstep(144.,146.,T)*smoothstep(152.9,151.5,T);
    col = mix(col,vec3(1.60,.46,.30),.32*sunset);
    vec3 core = mix(head.rgb,vec3(1.8,1.42,1.65),.29*smoothstep(152.8,151.,T));
    // An orange head glows: yellow in its middle, and a soft light round it.
    float hot_ = smoothstep(1.7,2.3,head.r)*smoothstep(.40,.12,head.b); core = mix(core,head.rgb*1.18,hot_);
    core += hot_*vec3(.75,.62,.0)*tip*tip; float glow_ = hot_*far_*exp(-x*x*.95 - 13.*(q-.12)*(q-.12));
    float energy = head.w*fade*(1.-.22*sunset);
    col += sunset*vec3(.25,.065,.08);
    vec3 pale = mix(vec3(1.05,1.25,1.60),vec3(1.75,1.10,.95),smoothstep(141.5,145.,T));
    vec3 blue_ = mix(vec3(.05,.45,1.45),vec3(.55,.40,1.0),sunset), rose_ = mix(vec3(1.25,.42,.55),vec3(1.8,.30,.16),sunset);
    return vec4((col*plume*(.86+.06*smoothstep(128.,125.4,T)-.26*sunset) + core*tip*1.25 + head.rgb*vec3(.62,.50,1.)*glow_*.75 + (mix(col,pale,.30)*line_*.34 + blue_*cool_*.26 + rose_*warm_*.24)*mix(1.,.42,sunset))*energy, sat((.6*tip+plume+.4*line_)*energy));
}
// One accent of the build-up, as it goes in a third of a second: thin pale blue threads first; then a soft bright puff of light swells round them, rose,
// white hot inside at its height; it drifts off outwards, turns orange and is torn up. b: head x, y, which way it lies, half its width; q: strength of the
// threads, its number, its age, 4 * its life in hundredths + how much cloud goes with it.
vec3 flare(vec2 p, vec4 b, vec4 q, float late, out float hide)
{
    hide = 0.; const float R = .34; float age = q.z, life = floor(q.w / 4.) / 100., big = q.w - 4. * floor(q.w / 4.), seed = floor(q.y) * 7.31, f = age / life, hw = b.w;
    vec2 dir = vec2(sin(b.z), -cos(b.z)), e = p - b.xy; float al = dot(e, dir), ac = dot(e, vec2(cos(b.z), sin(b.z))), r = length(vec2(ac, al + R)), a = atan(ac, al + R), k = r - R, lz = log(max(r, .01));
    float env = smoothstep(0., .022, age) * smoothstep(1., .72, f), young = smoothstep(.075, .015, age) * (1. - .8 * late), peak = smoothstep(.045, .115, age) * smoothstep(.72, .42, f); vec3 s = vec3(0);
    // the air far round it takes on some of its light
    s += (vec3(.013, .009, .010) * peak + vec3(.001, .005, .018)) * min(big, 1.3) * exp(-dot(e, e) / .10) * env;
    if (al < -.22 || abs(ac) > .05 + .26 * min(big, 1.) + (hw * 1.7 + .10) * max(al + R, 0.)) return s; // (nothing more of it reaches here)
    if (big > .05) {
        float swell = smoothstep(0., .14, age), W = (.014 + .018 * big + hw * .40 + (.030 * swell + .08 * age) * min(big, 1.2)) * (1. + 1.3 * max(al, 0.)), L = .045 + (.085 * swell + .22 * age) * min(big, 1.2), y0 = L * .72 + .32 * max(age - .10, 0.);
        W *= 1. + .24 * late;
        L *= 1. + .18 * late;
        vec2 g = vec2(ac * 7.5 + seed, al * 4.6 - age * 4.); float n = fbm2(g, 3) - .44, n2 = vn2(vec2(ac * 34. + seed * 2. + 3. * n, al * 21. - age * 9.)) - .5, st = vn2(vec2(a * 44. + seed + 1.2 * n, lz * 2.4)) - .5, st2 = vn2(vec2(a * 110. + seed * 3., lz * 3.4)) - .5, st0 = vn2(vec2(a * 17. + seed * 5. + .8 * n, lz * 1.5 + seed)) - .5;
        float far_ = length(vec2(ac / (W * (1. - .52 * late) * (1. + .30 * late * max(al, 0.) / .1)), (al - y0) / (al < y0 ? L * .95 : L * (3. - .9 * late)))), D = 1.08 - far_ + 1.35 * n + .10 * n2 + .05 * st + late * (.70 * st0 + .95 * st + .45 * st2 - .52) - 1.15 * smoothstep(.45, 1., f), dens = smoothstep(-.10, .95, D); dens *= dens * (3. - 2. * dens) * .35 + .65; dens *= smoothstep(-.050, .045, al + .10 * n + .03 * st);
        s += vec3(.62, .30, .34) * exp(-far_ * far_ * 1.5) * .34 * (1. - .6 * late) * min(big, 1.3) * env * mix(.4, 1., peak);
        float in_ = D + .55 * st0 + .30 * st + .14 * st2 + .06 * n2, heat = smoothstep(.84, 1.34, in_ + .30 * st0) * peak * smoothstep(.6, 1.4, big);
        vec3 col = mix(vec3(1.02, .52, .86), mix(vec3(1.90, .56, .52), vec3(2.15, .76, .46), smoothstep(-.05, .40, st0 + .5 * st)), smoothstep(.05, .55, in_)); col = mix(col, vec3(1.95, .40, .055), .85 * smoothstep(.42, .75, f) * smoothstep(-.3, .3, n + st + .25)); col = mix(col, vec3(3.3, 2.75, 1.95), heat); col = mix(col, vec3(.42, .66, 1.25), young * .9);
        col = mix(col, vec3(1.75, .30, .24) * (.7 + .6 * smoothstep(.1, .9, in_)) + vec3(.35, .20, .10) * heat, .72 * late); // (at the very end deep red ones)
        float lum = (.62 + .62 * smoothstep(.1, .9, in_) + .10 * st) * mix(.42, 1., smoothstep(.02, .10, age)); s += col * dens * lum * min(big, 1.25) * env; hide = .85 * dens * env * min(big, 1.);
        // here and there within it a drop burns cyan or yellow white
        for (int j = 0; j < 5; j++) { int i = min(j, 2); float h = h11(seed + float(j) * 5.3), h2 = h11(seed + float(j) * 9.1); vec2 o_ = vec2(a * R - (2. * h - 1.) * hw * .26, al - .015 - (.10 * h2 + .25 * age)); float d2 = o_.x * o_.x * 2.6 + o_.y * o_.y * (o_.y > 0. ? .22 : .9); if (big > .85) s += (i == 0 ? vec3(.25, 1.5, 1.9) * (1. - late) : i == 1 ? vec3(2.6, .24, .12) : (vec3(5.5, 4.6, 3.2) * smoothstep(1.0, 1.4, big) + vec3(2.6, 2.0, 1.1)) * (1. - .9 * late)) * exp(-d2 / ((.00006 + .00010 * h2) * (i == 2 ? 2.2 : 1.))) * (.5 + .7 * h2) * min(big, 1.2) * env * peak; }
    }
    // The threads: few, wavering, each split into its colours, red on one side and blue on the other, as light through a prism.
    if (q.x > .01) { int n = hw < .011 ? 1 : hw < .035 ? 2 : hw < .06 ? 3 : hw < .12 ? 5 : 7;
        for (int i = 0; i < n; i++) {
            float h1 = h11(seed + float(i) * 3.7), h2 = h11(seed * 1.3 + float(i) * 7.1), h3 = h11(seed * 1.9 + float(i) * 11.3), at = n == 1 ? 0. : (2. * h11(seed * 2.7 + float(i) * 5.9) - 1.) * hw * .95, off = i == n / 2 ? 0. : .10 * h2 * smoothstep(.02, .10, hw), t = (k - off) / mix(.30, .15, late); if (t < -.06 || t > 1.4) continue;
            float grow = smoothstep(0., .2, t), wave = (.016 * (vn1(lz * 7. + seed + float(i)) - .5) + .008 * (vn1(lz * 17. + h2 * 40. - age * 6.) - .5) + .0022 * (vn1(lz * 41. + h1 * 90.) - .5)) * grow;
            float x = (a - at * (.82 + .3 * min(t, 1.)) - wave) * r, w = (.0007 + .0011 * smoothstep(-.02, .10, t) + .0022 * h2 * h2) * (1. + .7 * late * smoothstep(.0, .15, t)) + .8 / u.view.x, sg = h1 < .5 ? 1. : -1.; vec3 xs = (vec3(x) + vec3(1.15, 0., -1.15) * sg * w * (.25 + .5 * h3)) / w, line = exp(-xs * xs);
            float along = smoothstep(-.05, .05, t) * (exp(-max(t, 0.) * 2.4) + .28 * exp(-max(t, 0.) * .8)) * (.15 + 1.5 * vn1(lz * 11. + h2 * 70.) * vn1(lz * 4. + h1 * 50.)) * (n < 3 ? 1.4 : .25 + 1.3 * h3 * h3) * mix(1., mix(1., .55, min(big, 1.)), peak) * smoothstep(1., .45, f) * smoothstep(1.4, .7, t);
            vec3 tint = h3 < .28 ? vec3(.35, .75, 1.9) : h3 < .62 ? vec3(2.4, 1.05, .75) : vec3(2.1, 1.75, 1.6); tint = mix(tint, vec3(.45, 1.05, 2.1), young * .85); line = mix(line, vec3(line.g), .35); tint = mix(tint, vec3(2.0, .50, .28), .7 * smoothstep(.55, .9, f));
            tint = mix(tint, h3 < .3 ? vec3(1.9, 1.0, .95) : vec3(2.5, .30, .05), .85 * late);
            s += (line * tint * .82 + mix(vec3(1.1, .40, .36), vec3(.06, .36, 1.2), max(young, step(h3, .28)) * (1. - late)) * exp(-abs(x) / .0105) * .36) * along * q.x * env;
            float y = k - off - .006; s += mix(vec3(2.5, .25, .12), vec3(.2, 1.1, 1.9), max(young * .8, step(.75, h1)) * (1. - late)) * .8 * exp(-(x * x + y * y * .07) / (.000005 + .000012 * h1)) * (.1 + h2) * q.x * env;
        } }
    return s;
}
// The air that burns past the ship as it comes down: one closed sleeve of glowing cloth all round the way it flies. Everything in it keeps its place in 1 / r + V * T: at 20
// a second it is born at the horizon, is over the viewer's head a fifth of a second later, and the next one follows. j: which layer; rgb: its light, a: how much it hides.
vec4 rush(float a, float r, float j, float T, float mid_, float low_, float full, float entry)
{
    float V = 22. + 6. * j, W = 1. / r + V * T, P = 5. - .9 * j, px = 1. / (u.view.x * max(r, .02));
    // At sunset the folds open up into broad fronts. Keep their radial travel unchanged.
    float spread = entry * low_ * (1. - smoothstep(151.65,152.95,T));
    a *= 1. - .20 * spread;
    if (entry > 0.) {
        // Deflect the entire front before partitioning it into generations.
        // This bends the tips as well as the material behind them.
        float gust = vn2(vec2(a * 13. + j, W * 1.45));
        a += entry * (.027 * (gust - .5) + .010 * (vn2(vec2(51. * a + gust, W * 3.6)) - .5));
    }
    float ph = W / P + 2.6 * vn1(a * 1.35 + j * 17.3) + .55 * vn1(a * 6.5 + j * 5.) + .16 * vn1(a * 23. + j * 9.), gen = floor(ph), f = 1. - (ph - gen); // f: 0 at its head (nearest the horizon), 1 where it thins out
    vec2 sd = vec2(h11(j * 3.1 + gen * 1.7 + .3), h11(j * 5.3 + gen * 2.9 + .7)) * 40.;
    float along = W * .55 + sd.x, ang = a + .075 * (vn2(vec2(along * .8, a * 3.)) - .5) + .026 * (vn2(vec2(along * 2.3, a * 9.)) - .5) + .0085 * (vn2(vec2(along * 6.1, a * 26.)) - .5); // (its threads waver, and the wavering flies along with them)
    // Shear in the moving sheet's coordinates. A tuft splits into strands, all
    // carried by the same front. Filter the finest scale as it recedes.
    float tuft = .5, fibre = .5;
    if (entry > 0.) {
        vec2 flow = vec2(ang * 68. + sd.y, along * 4.1);
        tuft = vn2(flow);
        float curl = vn2(flow * vec2(2.37, 1.91) + 1.8 * tuft);
        ang += entry * ((tuft - .5) * .017 + (curl - .5) * .008);
        float strands = vn2(vec2(ang * 235. + sd.y + 2.1 * curl, along * 4.8 + tuft));
        fibre = mix(.5, strands, 1. - smoothstep(.35, 1.05, px * 235.));
    }
    float m = fbm2(vec2(ang * 3.1 + sd.x, W * .42 + sd.y), 5), body = smoothstep(mix(.50, .33, full), mix(.92, .80, full), m + .16 * (vn1(ang * 9. + sd.y) - .5));
    float t1 = vn2(vec2(ang * 15. + sd.y, along * 1.5)), t2 = vn2(vec2(ang * 41. + sd.x + 1.4 * m, along * 2.2)), t3 = vn2(vec2(ang * 112. + sd.y + 3. * t1, along * 2.8)), t4 = vn2(vec2(ang * 310. + sd.x + 3. * t2, along * 3.2)), m2 = smoothstep(.5, .12, 41. * px), m3 = smoothstep(.5, .12, 112. * px), m4 = smoothstep(.5, .12, 310. * px);
    float comb = .44 * t1 + .28 * mix(.5, t2, m2) + .18 * mix(.5, t3, m3) + .10 * mix(.5, t4, m4), fold = .13 + 1.95 * pow(smoothstep(.28, .84, comb), 1.7);
    float shreds = .46 * (tuft - .5) + .54 * (fibre - .5);
    body = mix(body, smoothstep(.24, .75, m + .055 * (t1 - .5)), .34 * spread);
    fold = mix(fold, .75 + .40 * t1, .22 * spread);
    fold *= max(.04, 1. + 1.36 * shreds);
    float q = f + .15 * (t1 - .5) + .13 * (t2 - .5) + .07 * (t3 - .5), born = smoothstep(.0, .16, f), head = born * smoothstep(-.02, .20, q) * exp(-max(q - .16, 0.) * 5.5), tail = born * smoothstep(.0, .40, q) * smoothstep(1., .35, f);
    float hu = vn1(ang * 2.1 + sd.x * 1.3) * 1.7 + h11(j + gen * .37); vec3 A = pal(hu, mid_, low_), g_ = vec3(dot(A, vec3(.3, .4, .3)));
    vec3 pale = mix(A, g_ * mix(mix(vec3(.72, 1.05, 1.55), vec3(1.15, 1., 1.20), mid_), vec3(1.62, .84, .74), low_), .64 - .40 * smoothstep(152.4, 153.6, T)); // the tail is paler, the head burns
    float hot = smoothstep(.62, .86, vn1(ang * 2.6 + sd.y * 1.7)), end8 = smoothstep(152.4, 153.6, T); A = mix(A, mix(vec3(1., .10, .10), vec3(1., .20, .42), h11(gen * 5.1 + j)), .75 * end8); vec3 fire = mix(A * 1.5, mix(vec3(2.2, .72, .34), mix(vec3(2.6, .62, .22), vec3(2.9, .26, .10), end8), low_), max(hot * .8, .6 * end8));
    float strong = .22 + 2.5 * smoothstep(.25, .95, h11(gen * 3.7 + j)) * smoothstep(.15, .80, vn1(a * 2.3 + sd.y));
    { float day = entry * (1. - low_); strong = mix(strong, .22 + .62 * smoothstep(0., 2.5, strong - .22), .85 * day); head *= mix(1., smoothstep(-.02, .55, q + .30 * (fibre - .5) + .22 * (tuft - .5)), .8 * day); } // by day no front burns so bright that its soft edge is lost
    float d_ = body * fold * tail; vec3 c = pale * d_ * strong * 1.25 + fire * body * head * (.10 + 1.25 * fold) * (.40 + 1.2 * hot) * strong * .72;
    if (entry > 0.) {
        float flame = smoothstep(.45, .86, hot + .24 * shreds);
        vec3 ice = pick(hu, vec3(.01,.16,1.2), vec3(.012,.77,1.25), vec3(.52,.16,1.2), vec3(1.2,.18,.055), vec3(.015,.30,1.2));
        vec3 silk = mix(.56 * ice + .44 * pale, pale, mid_);
        vec3 tip = mix(1.5 * ice, vec3(2.85,.64,.075), flame);
        tip = mix(tip, fire, mid_);
        vec3 salmon = mix(vec3(1.28,.32,.38), vec3(1.65,.41,.15), t1 * t1);
        silk = mix(silk, salmon, low_);
        tip = mix(tip, mix(vec3(1.65,.44,.52), vec3(2.35,.47,.13), flame), low_);
        float fringe = smoothstep(0.,.08,f) * (1. - smoothstep(.80,1.,f));
        float crest = mix(head * (1. - smoothstep(.78,1.,f)), head * .70 + .42, low_) * fringe;
        float heat = mix(strong, .45 + .66 * strong, low_);
        vec3 front = silk * d_ + tip * body * crest * (.14 + 1.10 * fold) * (.36 + 1.3 * hot) * .69;
        c = mix(c, front * heat, entry);
    }
    { // Where it burns brightest it must not run together into one flat patch with a hard edge: it is pressed together softly and stays combed into strands.
        float x = max(c.r, max(c.g, c.b)); c *= mix(1., .40 + 1.15 * smoothstep(.22, .80, .60 * comb + .40 * fibre), entry * (1. - low_) * smoothstep(.45, 1.3, x)) * (1. - .28 * smoothstep(124.7, 125.3, T) * smoothstep(128.2, 126.8, T)); }
    float near_ = smoothstep(.13, .27, r);
    c += mix(mix(vec3(.010, .034, .085), vec3(.060, .035, .080), mid_), vec3(.135, .034, .046), low_) * 1.1 * m * m * t1 * f * (1. - f) * (1. - .9 * end8); // thin smoke between them, carried along too
    return vec4(c * near_, sat(.85 * d_ * min(strong, 1.2)) * near_);
}
void main()
{
    float T = u.view.w, red = u.from.w, low_ = smoothstep(.62, 1., red), mid_ = red * (1. - low_), many = u.beat.w; vec2 p = (uv * u.view.yz - .5 * u.view.yz) / u.view.x + vec2(.5, .28125), d = p - u.from.xy; d.y -= .255 * smoothstep(.11, .59, abs(d.x)); // (towards the sides they lie down)
    float r = max(length(d), 1e-4), a = atan(d.x, -d.y), beat = u.beat.y * exp(-u.beat.x * 7.) ;
    vec3 c = vec3(0); float all_ = 0.;
    float entry = smoothstep(124.1,124.55,T) * (1. - smoothstep(152.4,153.,T));
    if (u.from.z > .001) {
        float lz = log(r);
        for (int i = 0; i < 5; i++) {
            float weight = i < 3 ? 1. : 1. - entry;
            if (weight > 0.) c += sheet(a, r, lz, float(i), T, many, mid_, low_) * .52 * u.sky.x * weight;
        }
        float sunset = smoothstep(143.7,145.5,T)*smoothstep(152.95,151.4,T);
        float dusk = smoothstep(151.8,153.0,T);
        float ignition = smoothstep(124.12,124.6,T)*smoothstep(128.,125.5,T);
        c *= mix(.45+.82*ignition,.88,sunset)*(1.-.35*dusk)*.55;
        c = mix(c,mix(vec3(.90,.30,.46),vec3(1.30,.36,.27),smoothstep(.10,.75,c.r))*c.r,.50*sunset);
        all_ = min(dot(c, vec3(.4)), 1.);
        { float L = max(c.r, max(c.g, c.b)); c *= .16 + 1.68 * L / (.60 + L); } // deep between them, bright within
        // thin cloud between them, drawn out the same way, dark
        float cl = fbm2(vec2(a * 4. + .5 * vn1(lz * 3.), lz * 1.3 - T * .45), 5), cl2 = fbm2(vec2(a * 15., lz * 1.8 - T * .5 + 4.), 4);
        float veil = smoothstep(.40, .78, cl) * (.35 + 1.3 * cl2 * cl2);
        vec3 back = mix(vec3(.0012, .004, .012) + vec3(.012, .030, .080) * veil, vec3(.014, .002, .006) + vec3(.20, .018, .042) * veil, red); back = mix(back, vec3(.012, .007, .016) + vec3(.15, .060, .13) * veil, mid_);
        c += back * (.32 + .68 * all_)*(1.-.90*dusk) * smoothstep(.02, .30, r);
        c *= 1. + 1.1 * beat;
        // low towards both sides the curtains lie flat, in long bands
        float low = smoothstep(.30, .03, abs(p.y - .47)) * smoothstep(.16, .5, abs(p.x - .5)); float band = fbm2(vec2(p.x * 2.6 + sign(p.x - .5) * T * -3.4, p.y * 19. + 2. * p.x + 3. + T * .8), 5);
        c += low * (1.-.83*dusk) * smoothstep(.42, .80, band) * mix(mix(vec3(.03, .10, .42), vec3(.70, .36, .62), smoothstep(.66, .84, band)), mix(vec3(.70, .16, .16), vec3(1.35, .62, .52), smoothstep(.55, .75, band)), red) * mix(.42, .85, red);
        // the light behind the horizon
        float gl = 1.9 * (1. - .6 * smoothstep(124.3, 124.6, T) * smoothstep(127.6, 126.2, T)) * exp(-r / .105), sk1 = vn2(vec2(a * 9. + 3., lz * 1.1 - T * .9)), sk2 = vn2(vec2(a * 31. + 7., lz * 1.6 - T * 1.7)), sk3 = fbm2(vec2(a * 5., lz * 4. - T * 1.2), 4), streak = .10 + 1.55 * pow(smoothstep(.18, .86, .50 * sk1 + .28 * sk2 + .34 * sk3), 1.5), g2 = 1.35 * exp(-pow(r / .27, 1.6)) * streak * mix(1., .55, smoothstep(.10, .40, abs(a))); g2 *= 1. - .45 * smoothstep(125.4, 126.4, T) * smoothstep(139., 138., T); c += mix(mix(vec3(.0, .30, 1.25), vec3(.40, .40, 1.25), mid_), vec3(.80, .26, .38), low_) * gl * u.beat.z * (.9 + 1.4 * beat) + mix(mix(vec3(.0, .150, .74), vec3(.07, .09, .50), mid_), vec3(.17, .016, .040), low_) * g2 * u.beat.z * (.45 + .7 * beat);
        float white; { vec2 e = (p - vec2(.505, .475)) / vec2(.21, .070); float ho = exp(-pow(dot(e, e), .80)) * (.75 + .5 * vn2(vec2(p.x * 13. + T * .3, p.y * 5. - T * .5))); // where it is hottest: low over the middle of the horizon
          ho *= 1. - .62 * smoothstep(124.3, 124.6, T) * smoothstep(129., 126.5, T); c += ho * mix(mix(vec3(.16, .52, 1.35), vec3(.85, .62, 1.35), mid_), vec3(1.55, .72, .88), low_) * u.beat.z * mix(.30, .62, max(mid_, low_)) * (.8 + .9 * beat);
          white = max(u.beat.z - 1.3, 0.); e = (p - vec2(.50, .478)) / vec2(.17, .030); c += vec3(2.6, 3.0, 3.3) * exp(-dot(e, e)) * white * .8; } // the second half begins with a white flash there
        // short rays that stand on the horizon round that light
        float fr = fbm2(vec2(a * 7. + T * .10, T * 3.6), 4), fr2 = vn2(vec2(a * 31. + 3. * fr, T * 5.5 + lz)), fr3 = vn2(vec2(a * 83. + 5. * fr2, T * 7. + lz * 2.)), up = .15 + .25 * smoothstep(.25, .80, .6 * fr + .4 * fr2), rays = exp(-pow(r / up, 2.6)) * smoothstep(.10, .24, r) * (.25 + .75 * smoothstep(.30, .85, .5 * fr + .3 * fr2 + .25 * fr3)) * .75 * mix(.25, 1., smoothstep(.55, .44, p.y));
        c += rays * mix(mix(mix(vec3(.04, .32, 1.4), vec3(.50, .40, 1.3), mid_), mix(vec3(.45, .62, 1.3), vec3(1.2, .70, 1.15), mid_), fr2 * fr2), mix(vec3(1.4, .28, .36), vec3(1.4, .62, .78), fr2 * fr2), low_) * u.beat.z * (.55 + .9 * beat);
        c += rays * vec3(1.5, 2.2, 2.7) * white * smoothstep(.34, .18, r) * 1.6;
        // Let the planet show through. The low cloud is stretched across the
        // direction of travel; its smaller tongues peel off with the passing air.
        if (entry > 0.) {
            c *= 1. - entry * mix(.31,.08,low_);
            float path = 1. / r + 25. * T;
            float wisps = vn2(vec2(61. * a + 2. * band, path * 1.45));
            float banks = smoothstep(.35,.82,.58 * band + .42 * wisps);
            c *= 1. - entry * low * .69;
            c += entry * low * banks * banks * mix(vec3(.01,.21,.90),vec3(1.1,.26,.24),red)
               * (.24 + .75 * smoothstep(.58,.87,wisps)) * (1. + beat);
        }
        c *= u.from.z;
    }
    // the burning air itself, the further layers first; on every pulse it flares up
    { float over8 = smoothstep(152.6, 154.4, T), run = smoothstep(124.5, 125.1, T) * smoothstep(157.4, 155.4, T) * max(smoothstep(.02, .3, u.from.z), step(150., T)), full = .42 + .22 * low_ + .12 * smoothstep(138.9, 139.2, T) + .10 * smoothstep(127., 125.4, T) - 1.12 * smoothstep(152.3, 153.05, T) - .55 * smoothstep(154.4, 156.6, T); if (run > .001) {
      for (int i = 0; i < 3; i++) { vec4 l = rush(a, r, float(i), T, mid_, low_, full, entry); c = c * (1. - .72 * l.a * run) + l.rgb * run * (.78 + 1.5 * beat) * (1. + .8 * over8); } } }
    for (int i = 0; i < int(u.sky.w); i++) { vec4 b = bank(a, r, log(r), T, u.bank[3 * i], u.bank[3 * i + 1], u.bank[3 * i + 2]); b *= mix(1., .55, smoothstep(125.6, 126.6, T) * smoothstep(152.2, 151.4, T)); c = c * (1. - .60 * b.a) + b.rgb * (1. + .8 * beat); }
    // Light fans up from just beyond the visible horizon. Its source
    // stays below the frame even on the taller output formats.
    if (T > 124.1 && T < 154.4) {
        float warm = smoothstep(141.4,144.,T), ignite_ = smoothstep(126.2,125.4,T), crest = smoothstep(152.75,153.16,T)*smoothstep(153.57,153.25,T);
        float h = max(.68-p.y,.03), ang = atan(p.x-.505,h);
        float w = vn2(vec2(ang*14.,T*4.2));
        float flake = vn2(vec2(ang*47.+w*2.,h*7.-T*5.));
        float end_ = .20 + (.15+.038*crest)*(.62*w+.38*flake);
        float fan = exp(-ang*ang*(mix(7.5,3.9,max(warm,ignite_))+2.2*crest))*smoothstep(end_+.11,end_-.09,h);
        fan *= smoothstep(.105,.192,h)*(.67+.35*flake);
        float wave = exp(-169.*(p.y-.477)*(p.y-.477))*exp(-abs(p.x-.505)*3.4);
        fan *= .18 + 1.25*pow(smoothstep(.20,.88,.62*w+.42*flake),1.6); float strength = .78*u.beat.z*smoothstep(.0,.35,u.from.z)*(1.-.68*smoothstep(124.3,124.55,T)*smoothstep(127.6,126.2,T));
        c += mix(vec3(.004,.19,1.6)*mix(1.,.62,smoothstep(125.4,126.4,T)),vec3(1.76,.37,.56),warm)*strength*
             (fan*(.16+.94*w+.44*flake)+wave*.23);
    }
    // Hot spots above the horizon, with darkness between the passing fronts.
    float enter = smoothstep(124.12,124.65,T)*smoothstep(128.,125.4,T);
    float nearSky = smoothstep(.61,.40,p.y);
    float last = smoothstep(151.,153.,T);
    float haze = exp(-pow(abs(p.x-.5)/mix(.17,.265,enter),2.)-pow(abs(p.y-.463)/.077,2.));
    c *= mix(1.,mix(.36,.30,last)+.72*nearSky,smoothstep(124.,126.,T));
    c += mix(vec3(.05,.36,1.50),vec3(.95,1.25,1.75),exp(-pow(abs(p.x-.5)/.075,2.)-pow(abs(p.y-.470)/.040,2.)))*haze*u.from.z*(.30+.45*enter)*(.45+.95*vn2(vec2(a*26.,T*2.2)))*smoothstep(138.,136.,T);
    c += vec3(.038,.063,.175)*enter*(.16+.84*nearSky)*(1.+.45*beat)*(.14+.95*all_);
    // Night stands between the bundles: what is dim sinks away, what is bright keeps its full colour. In the middle of the horizon, where all of it comes from, it burns white.
    { float on8 = smoothstep(125.2, 127., T) * smoothstep(154., 152.8, T), L8 = max(c.r, max(c.g, c.b)), g8 = dot(c, vec3(.3, .4, .3)); vec3 deep8 = max(mix(vec3(g8), c, 1.22), 0.) * mix(.62, 1.12, smoothstep(.04, .55, L8)); c = mix(c, deep8, on8);
      vec2 e8 = (p - vec2(.505, .466)) / vec2(.085, .017), e9 = (p - vec2(.505, .462)) / vec2(.23, .060); float flick = .70 + .6 * vn2(vec2(a * 22., T * 3.)); float red8 = smoothstep(141.4, 144.5, T);
      c += on8 * u.from.z * (exp(-dot(e8, e8)) * mix(vec3(.30, .60, 1.0), vec3(2.6, 1.75, 1.95) * .85, red8) + exp(-dot(e9, e9)) * mix(vec3(.05, .36, 1.35), vec3(1.15, .40, .55), red8) * .55 * flick) * (1. + .7 * beat); }
    if (entry > 0.) {
        float warm = smoothstep(141.4,144.5,T);
        float power = max(c.r, max(c.g,c.b));
        float light = smoothstep(.025,.37,power);
        float after = smoothstep(138.1,138.97,T);
        vec3 blue = c * mix(.66 + .06 * after,1.18,light) * vec3(.98,1.05,1.10);
        // Diffuse light between strands comes from the same moving air.
        // At the blackout the emission vanishes along with the front.
        float airPhase = 1. / r + 22. * T;
        float vapor = vn2(vec2(4.6 * a, airPhase * .38));
        float fog = .48 + .54 * vapor + .38 * vn2(vec2(15. * a + vapor, airPhase * .84));
        blue += u.from.z * mix(vec3(.0025,.004,.007) * fog * (.18 + .82 * light), vec3(.005,.008,.015) * (.62 + light), after);
        vec3 rose = c * vec3(.89,1.03,.99) + vec3(.025,.006,.010) * u.from.z;
        c = mix(c, mix(blue,rose,warm), entry);
        // Thin the foreground gas as the sight line clears the actual sphere.
        // Only short, flattened tongues survive out there, under the horizon.
        vec3 ray = normalize(vec3(p - vec2(.5,.28125),u.ball.w));
        float limb = length(cross(ray,u.ball.xyz)) - 1.;
        float clear = smoothstep(-.005,.062,limb);
        float flow = 1. / r + 26. * T;
        float drift = vn2(vec2(6. * a,flow * .72));
        float streak = vn2(vec2(68. * a + 2. * drift, flow * 1.1));
        float plume = smoothstep(.40,.83,.57 * drift + .43 * streak);
        c *= 1. - entry * clear * mix(.82,.54,warm) * (1. - .79 * plume);
    }
    // the accents
    for (int i = 0; i < int(u.sky.y); i++) { float hide; vec3 l = flare(p, u.comet[2 * i], u.comet[2 * i + 1], smoothstep(150., 152., T), hide); c = c * (1. - hide) + l; }
    // As the curtains lift, the last ribbons fade on leaving the limb.
    if (T > 152.5) {
        vec3 ray = normalize(vec3(p - vec2(.5,.28125),u.ball.w));
        float limb = length(cross(ray,u.ball.xyz)) - 1.;
        c *= 1. - .94 * smoothstep(152.5,153.6,T) * smoothstep(.0,.052,limb);
    }
    // At the very end short spikes of light still stand on the horizon where all of it came from.
    { float w_ = smoothstep(153., 153.6, T) * smoothstep(157.6, 155.6, T); if (w_ > 0. && r < .5) { float n1 = vn2(vec2(a * 34., T * 2.6)), n2 = vn2(vec2(a * 95. + 5., T * 3.4)), up_ = max(r - .235, 0.), reach_ = .012 + .042 * n1 * n1 * n1 + .014 * n2;
        c += w_ * smoothstep(.03, .235, r) * exp(-up_ / reach_) * (.12 + 1.2 * smoothstep(.40, .80, .55 * n1 + .5 * n2)) * exp(-a * a * 9.) * smoothstep(.30, .62, vn2(vec2(a * 13. + 2., T * 1.1))) * mix(vec3(1.05, .62, 1.05), vec3(1.75, .42, .42), n2) * .7 * smoothstep(.452 - .10 * a * a, .428 - .10 * a * a, p.y); } }
    c += vec3(.002, .006, .020) * smoothstep(.46,.25,p.y)*u.sky.z * (1. - .8 * smoothstep(140., 150., T));
    // very bright light keeps its colour, and turns white only at the end (film_final.frag would bleach it: this undoes that beforehand)
    // As it breaks loose all of it is vivid: azure, cyan and rose, hardly any grey; just before, only blue.
    { float vivid = smoothstep(124.1, 124.5, T) * smoothstep(127.5, 125.4, T), early = smoothstep(124.1, 124.2, T) * smoothstep(124.62, 124.5, T); float g_ = dot(c, vec3(.3, .4, .3)); c = max(mix(vec3(g_), c, 1. + .32 * vivid), 0.) * mix(vec3(1.), vec3(.96, 1.10, 1.02), vivid); { float open3 = smoothstep(124.53, 124.6, T) * smoothstep(126.4, 125.3, T) * smoothstep(.56, .34, p.y); c = mix(c, vec3(.62, 1.02, 1.22) * g_, .34 * open3) * (1. + .75 * open3); } c = mix(c, vec3(.10, .62, 1.9) * g_ * 1.2, .85 * early * u.from.z); }
    c = max(c, 0.); float top = max(c.r, max(c.g, c.b)) + 1e-5; c = top * pow(c / top, vec3(1.18)); vec3 shown = c / top * (1. - exp(-top * 1.25)); shown = mix(shown, vec3(1. - exp(-top * .8)), mix(.12, .34, smoothstep(123., 125., T)) * smoothstep(2.2, 6., top));
    // In the hot phase adjacent streams share one luminous volume. The
    // fraction occupied by gas varies on a longer scale than individual folds.
    float hotAir = entry * smoothstep(141.7,144.3,T);
    if (hotAir > 0.) {
        float depth = 1. / r + 24. * (T - 144.);
        float shear = vn2(vec2(5. * a + 23.,depth * .25));
        vec2 q = vec2(3.45 * a + .55 * (shear - .5),depth * .52);
        float gas = .67 * vn2(q) + .23 * vn2(q * vec2(2.3,1.95) + vec2(8.,0.)) + .10 * shear;
        // Fine divisions within the hot, broad fronts share their travel.
        float wisps = vn2(vec2(14. * q.x + shear * 2., q.y * 2.4));
        // Threads run through the whole of it, fine ones where the picture can hold them.
        float hairs = vn2(vec2(58. * a + 3. * shear + .8 * wisps, q.y * 3.1));
        gas += .15 * (wisps - .5) + .10 * (hairs - .5);
        float retreat = smoothstep(151.75,152.82,T);
        float fill = smoothstep(.255,.745,gas - .14 * retreat);
        float depthFade = smoothstep(.20,.39,r);
        shown = mix(shown * mix(1., mix(.92, 1.34, fill), hotAir * depthFade), shown * .13 + vec3(.0275,.0078,.0165), hotAir * depthFade * smoothstep(.10, .60, 1. - fill) * .95); // between them a soft maroon, never black
    }
    o = vec4(-log(1. - min(shown, .97)) / 1.18, 0.);
}
