vec3 eddyAt(vec3 p) { return (textureLod(eddy, p, 0.).xyz - 511. / 1023.) * 8.; } // in ten bits a direction (Embers.cpp): half the size, read twice as fast
// Smooth chance 0 .. 1 out of the eddies' block: one look instead of four numbers worked out.
float sm(vec2 p) { return clamp(.5 + .30 * eddyAt(vec3(p * .19, .37)).x, 0., 1.); }
// Grain i now: where (as the camera sees it), its light, how hot it is, its radius. False: there is none.
vec4 wayAt4(int j, int side, float s, float v)
{
    float x = clamp(s, 0., 1.) * float(TS - 1); int a = min(int(x), TS - 2); x -= float(a);
    int k = v < kV[1] ? 0 : v < kV[2] ? 1 : 2; float y = (v - kV[k]) / (kV[k + 1] - kV[k]);
    return mix(mix(way.w[cell(j, side, a, k)], way.w[cell(j, side, a, k + 1)], y), mix(way.w[cell(j, side, a + 1, k)], way.w[cell(j, side, a + 1, k + 1)], y), x);
}
// How much of a stroke's sheet there is at second t: at its great beats close by the wing throws off all it has at once, a thin sheet that keeps the wing's own shape; far off a little of that at every beat.
float sheet(float t)
{
    float near = smoothstep(8.2, 8.6, t) * smoothstep(9.9, 9.4, t) + smoothstep(50.3, 50.7, t) * smoothstep(52.6, 52.0, t) + smoothstep(63.7, 64.0, t) * smoothstep(65.4, 64.9, t) + smoothstep(116.6, 117.2, t) * smoothstep(120.6, 119.8, t) + smoothstep(132.4, 132.8, t) * smoothstep(134.6, 133.9, t) + smoothstep(230.9, 231.3, t) * smoothstep(233., 232.3, t);
    float ground = smoothstep(213.6, 214.4, t) * smoothstep(224.5, 223.5, t); return clamp(max(near, .55 * smoothstep(11.5, 13., t)), 0., 1.) * (1. - ground);
}
// The strokes themselves: then nothing waits on the feathers.
bool stroke(float t) { return t > 7.95 && t < 8.95 || t > 50.7 && t < 51.5 || t > 63.95 && t < 64.75 || t > 117. && t < 119.6 || t > 132.65 && t < 133.8 || t > 231.05 && t < 232.1; }
float fineness = 0.; // of the grain just worked out: 1, dust of a sheet, hardly ever seen by itself
// Its folds: broad bands of light that wander over it, as light gathers in a crumpled cloth, with fine veins beside them (s along the wing, t: when that part was thrown off, so each stays where it is in the sheet).
float folds(float s, float t, float side)
{
    float strand = smoothstep(7.8, 8.0, t) * smoothstep(10.2, 9.8, t) + smoothstep(230.8, 231.1, t) * smoothstep(234., 233.4, t); // at the first leap and the last stroke they are long strands
    vec2 q = vec2(s * mix(6.5, 10., strand) + side * 23., t * mix(9., 2.0, strand)); q += (vec2(sm(q * .45 + 3.), sm(q * .45 + 31.)) - .5) * 5.; // the chance hardly leaves its middle: a line where it crosses that, thin or broad by how steep it is there
    float a = max(0., 1. - abs(sm(q) - .5) * 9.), b = max(0., 1. - abs(sm(q * 2.7 + 9.) - .5) * 11.), wide = smoothstep(.40, .68, sm(q * .6 + 57.));
    return mix(.26, .06, strand) + 4.4 * a * a * (.35 + wide) + 1.3 * b * b * (.15 + a) + .60 * wide;
}
// How much comes off the wing at place s at second t.
float shed(float s, float t, float side)
{
    float k = side * 37. + 11., bend = (sm(vec2(s * 2.3 + k, t * .55)) - .5) * 1.5 + (sm(vec2(s * 6.1 + k * 2., t * 1.3)) - .5) * .55;
    float a = 1. - abs(2. * sm(vec2(s * 6.5 + bend * 1.5 + k, t * .28 + 7.)) - 1.), b = 1. - abs(2. * sm(vec2(s * 17. + bend * 3.1 + k * 3., t * .6)) - 1.), c = sm(vec2(s * 41. + bend * 6. + k, t * 1.1)), puff = sm(vec2(s * 3.1 + k * 5., t * 1.4 + 20.));
    float out1 = e.life.w * .5; return (.13 + 1.9 * pow(a, 4.) + 1.1 * pow(b, 4.) * (.3 + a)) * (.40 + 1.2 * c) * mix(1., .25 + 1.6 * smoothstep(.25, .75, puff), .8) * mix(mix(.16, .80, sheet(t)), 1.25, smoothstep(.20, .52, s + .10 * (puff - .5)));
}
// How high the fire stands over the ground it fell on, at place x (shares of the picture's width from its middle).
float hump(float x, float c, float w) { x = (x - c) / w; return exp(-x * x); }
float swell(float x, float T)
{
    x /= 1. + .17 * (T - 218.6);
    float y = .046 + .040 * hump(x, -.375, .055) + .090 * hump(x, -.325, .075) + .056 * hump(x, -.156, .052) + .046 * hump(x, .25, .07) + .088 * hump(x, .37, .085) + .076 * hump(x, .50, .09);
    return y * mix(.45, 1., smoothstep(217.9, 219., T)) * (.84 + .32 * sm(vec2(x * 9. + 3., T * .8))) * mix(1., .10, smoothstep(218.7, 220.7, T));
}
bool grain(uint i, out vec3 p, out float I, out float hot, out float r)
{
    p = vec3(0); I = hot = r = 0.; float T = u.a.w; vec4 h = rnd(i, 0u); // what stays the same for this place in the row
    float all = e.much.x + e.much.y + e.much.z + e.much.w, pick = (float(i) + .5) / e.pic.z * all; bool line = pick >= e.much.x && pick < e.much.x + e.much.y; // what it is stays the same too: threads live long
    // How long a place in the row takes until its next grain never changes (or all of them would jump about while the rows of numbers go over into one another); how long the grain is seen does.
    const float SHORT = 1.0, LONG = 5.0; float L = line ? mix(LONG * .62, LONG, h.x) : mix(SHORT, LONG, h.x * h.x); float lasts = min(L, line ? mix(e.life.y * .62, e.life.y, h.x) : mix(e.life.x, e.life.y, h.x * h.x)); float ph = h.y * L * 7., n = floor((T + 100. + ph) / L), te = n * L - ph - 100.;
    // What a stroke throws off is much more than what a wing sheds as it glides: some of the grains wait for it.
    { float q = fract(h.x * 7.31 + h.y * 3.17), q2 = fract(h.x * 13.7 + h.y * 29.3); if (te > 5.6 && te < 7.92 && q < .85) te = 7.92 + .90 * q2; else if (te > 48.6 && te < 50.7 && q < .62) te = 50.72 + .62 * q2; else if (te > 61.7 && te < 63.95 && q < .85) te = 63.97 + .52 * q2; else if (te > 130.6 && te < 132.7 && q < .85) te = 132.7 + .95 * q2; else if (te > 229. && te < 231.1 && q < .85) te = 231.1 + .85 * q2; }
    float a = T - te; if (a < 0.) return false;
    // Many do not leave at once: they stay on the feather, run out along it, and go from its end. So the wing itself is covered with fire, and what trails behind it comes out of it.
    // (They used to be seen only once they were behind it, as if something lay between.)
    float stays = pick < e.much.x && fract(h.x * 5.71 + h.w * 11.3) < (stroke(te) ? .08 : .55) ? .35 + .95 * fract(h.y * 9.17 + h.z * 3.1) : 0., ran = 1.; bool sits = false;
    if (stays > 0.) { if (a < stays) { sits = true; ran = a / stays; te = T; a = 0.; } else { te += stays; a -= stays; } }
    float x = round(e.when.x * 60.) - te * 60.; int j = int(x); if (j < 0 || j + 2 >= TM) return false; x -= float(j);
    vec4 g = rnd(i, uint(n) + 1u), g2 = rnd(i, uint(n) + 90001u);
    // It glows up, holds, and dies at a time of its own.
    if (te > 7.8 && te < 9.8) lasts = min(lasts, 3.0 + 1.6 * h.x);
    float end = lasts * mix(.55, 1., g2.x), life = (sits ? smoothstep(0., .25, ran) : stays > 0. ? 1. : smoothstep(0., line ? .014 : mix(.032, .16, u.wake.x), a)) * (1. - smoothstep(end * (line ? .45 : .30), end, a)); if (life <= 0.) return false;
    int side = g.x < .5 ? 0 : 1; float s, v, w = 1.; int kind; bool thread = false; float flat_ = 0.;
    if (pick < e.much.x) { // off a feather's face: from its middle on, more from its end; where along the wing: more from the hand
        kind = 0; s = 1. - pow(g.z, .72) * .97; v = mix(mix(min(e.look.z, .34), e.look.z, closeBy(te)), 1.03, mix(pow(g.w, .75), 1. - g.w * g.w, closeBy(te))); /* off all of the feather, not only its end */ if (stays > 0.) v = .25 + .80 * fract(g.w * 7.77 + g2.x); /* it leaves wherever it has got to: all at the very end, they drew a line round the wing */ if (sits) v = mix(max(.02, v - .30 - .25 * g.w), v, ran);
        // It does not come off evenly: in streams that wander over the wing, split and thin out, with next to nothing between them, and in puffs.
        bool combed = false; w = shed(s, te, float(side)); float cloth = sheet(te); { float plume = smoothstep(37.5, 39., te) * smoothstep(52.6, 51.8, te) + smoothstep(113., 114.5, te) * smoothstep(126., 125., te) + .8 * smoothstep(230.6, 231.2, te) * smoothstep(234.6, 233.6, te); float cloud = smoothstep(214., 215.2, te) * smoothstep(222., 221., te) + smoothstep(113., 114.5, te) * smoothstep(126., 125., te) + smoothstep(50.4, 50.8, te) * smoothstep(53.4, 52.8, te) + smoothstep(38.6, 39.4, te) * smoothstep(42.6, 41.8, te) + smoothstep(8.6, 9.0, te) * smoothstep(12.8, 11.8, te); w = mix(w, 1.15 * pow(w, 2.1), max(plume * mix(.85, .30, cloud), .85 * u.wake.x)); w = mix(w, .55 + .45 * w, .25 * cloud); w = mix(w, .85 + .25 * w, .80 * smoothstep(218.9, 219.4, te) * smoothstep(221.6, 220.5, te)); } // as it rises again its fire is one full sheet first, the streams come out of it later
        w = mix(w, folds(s, te, float(side)) * (.55 + .45 * w) * (1. + .7 * smoothstep(.90, .985, s + .05 * (sm(vec2(te * 7., 3.)) - .5))), .85 * cloth); // a great stroke's sheet: veined, and brightest where the wing's end drew its edge
        // Some of it goes in strands that wander over the wing, of all widths; the rest is a veil that comes off everywhere, and the air itself draws it into threads farther back.
        // (Nearly half was combed into thirty even strands, each from one feather's end: they stood in a row like the teeth of a comb)
        if (h11(g.y * 911.7 + 3.) < (1. - .82 * cloth) * mix(.52, .14, smoothstep(37.5, 39., te) * smoothstep(54.6, 52.8, te) + .9 * smoothstep(50.3, 50.8, te) * smoothstep(53.4, 52.8, te) + 1.2 * smoothstep(8.6, 9.0, te) * smoothstep(12.8, 11.8, te) + 1.7 * smoothstep(113., 114.5, te) * smoothstep(127., 126., te) + smoothstep(230.6, 231.2, te) * smoothstep(235.6, 234.6, te) + 1.2 * smoothstep(214., 215.2, te) * smoothstep(222., 221., te))) { float F = 37., f0 = s * F, m = floor(f0) + float(side) * 71., c = floor(f0) + .5 + 2.4 * (h11(m + 5.) - .5) + 5.0 * (vn1(te * .43 + m * 3.7) - .5) + 1.7 * (vn1(te * 1.6 + m * 1.9) - .5) + .5 * (vn1(te * 4.7 + m * 2.3) - .5), own = h11(m * 1.7 + 9.); s = clamp((c + (f0 - floor(f0) - .5) * mix(.04, .75, own * own * own)) / F, .02, 1.); w *= (.70 + 2.6 * own * own) * 4.2 * smoothstep(.25, .75, vn1(te * .9 + m * 2.9)); combed = thread = true; v = mix(1.03, .74, g.w); } // as it comes close one sees them one by one: tall flames, with nearly nothing between
        if (!combed && fract(g2.z * 5.31 + g.y * 3.3) < .90 * cloth) { flat_ = 1.; v = .955 + .035 * g.w; } /* drawn out of the wing's hind edge: from all over the feathers it would be as thick as they are long, and its bands would blur into one another */
        if (!combed) w *= mix(.34, 1., clamp(closeBy(te) + smoothstep(8.6, 9., te) * smoothstep(12.8, 11.8, te) + 1.1 * cloth, 0., 1.));
    } else if (pick < e.much.x + e.much.y) { // threads: one from the last feather's tip, others from here and there along the edge; where they start wanders, they are of all widths, and beaded
        kind = 1; float q = floor(g.z * 19.), m = q * 13.7 + float(side) * 57., thin = h11(m + 3.), wide = .005 + .075 * thin * thin * thin;
        if (q < 1.5) { s = .955 + .030 * bell(g2).x; w = .35 + .8 * vn1(te * 1.9 + m); }
        else { s = .08 + .90 * h11(m * 1.31 + 17.) + .20 * (vn1(te * .31 + m) - .5) + .06 * (vn1(te * 1.7 + m) - .5) + bell(g2).x * wide * .7 * (.4 + vn1(te * 1.1 + m * 2.)); w = (.55 + 1.3 * thin) * 1.9 * smoothstep(.30, .75, vn1(te * .55 + m * 2.1)); } // anywhere on it, each for a while
        w *= .30 + 1.5 * pow(vn1(te * 8.3 + m), 2.) + .35 * vn1(te * 23. + m); v = mix(1.03, .74, g.w);
    } else if (pick < e.much.x + e.much.y + e.much.z) { kind = 2; side = 2; s = g.z; v = mix(.45, 1.04, g.w); w = .4 + 1.2 * sm(vec2(s * 9., te * 2.7)); }
    else { kind = 3; s = 1. - g.z * .97; v = mix(e.look.z, 1.04, g.w); w = (.3 + 1.4 * smoothstep(.3, .8, sm(vec2(s * 5. + float(side) * 30., te * 1.7)))) * step(.35, h.w); }
    if (side < 2 && te < 9.8 && te > 7.) w *= mix(smoothstep(.12, .62, s) * 1.5, 1.6, smoothstep(8.3, 8.8, te)); // when it leaps up most of it streams off the hands
    if (side < 2 && te > 50.2 && te < 55.) w *= (.25 + 1.05 * smoothstep(.25, .60, s)) * (1. + 1.3 * smoothstep(50.7, 50.95, te) * smoothstep(51.75, 51.45, te)); // over the hall the middle stays clear
    { float stay = clamp(w * 1.6, .10, 1.); if (fract(g2.w * 7.13 + g.x * 3.7) > stay) return false; w /= stay; }
    // Threads start on individual vanes, just inside their tips.
    // Do not extrapolate beyond the last point on the feather.
    if (side < 2) {
        float shaft=round(clamp(s,0.,1.)*float(TS-1))/float(TS-1);
        s=mix(s,shaft,0.); // not from the shafts only
        if (sits) { s = clamp(s + (g2.z - .5) * mix(.09, .02, ran), .03, .995); w *= mix(.42, .0, closeBy(T)) * mix(.45, 1., ran); }
        w *= smoothstep(.015, .11, s); // spread over the feathers, drawn together towards their ends; close by the feathers themselves are to be seen
        v=min(v,.956+.041*g2.x);
    }
    vec4 A = wayAt4(j, side, s, v), B = wayAt4(j + 1, side, s, v), at = mix(A, B, x); vec3 vel = (A.xyz - B.xyz) * 60.; float lit = at.w; if (lit < .004) return false;
    p = at.xyz; vec3 b3 = bell(g2.wxyz);
    if (side < 2) p += (at.xyz - mix(way.w[cell(j, side, 0, 0)], way.w[cell(j, side, 0, 1)], .7142857).xyz) * .22 * mix(mix(.35, 3.2, smoothstep(37.5, 38.8, T) * smoothstep(51., 49.8, T) + smoothstep(113.8, 114.8, T) * smoothstep(118., 117.2, T)), 1., u.wake.x) * (1. - exp(-a * 1.6)); // what the wings push away goes on outwards for a while: the curtain grows wider than they are
    // Thrown off with a little of the wing's own way, soon stopped by the air.
    float k = e.air.w, gone = (1. - exp(-k * a)) / k; float wild = kind == 3 ? 2.6 : 1.; float quick = length(vel); vec3 way1 = vel * e.go.x * (kind == 3 ? .5 + 1.1 * g2.w : .75 + .5 * g2.w);
    float loose1 = kind == 3 ? 1. : kind == 1 || thread ? .30 : mix(1. + 3. * step(.93, g2.z), mix(.14, .75, step(.72, g2.z) * smoothstep(.86, .97, s)), flat_); // a sheet is thin: only what comes loose from it scatters
    p += (way1 + b3 * (e.go.y + .020 * quick) * loose1 + (kind == 3 ? b3 * (e.more.x + .10 * quick) : vec3(0))) * gone; p.y += e.go.z * a * a * .5 * (.6 + .8 * g2.y);
    // The air carries it: in broad eddies first, then in finer ones. What was close together stays together for a while, then is drawn out and folded.
    vec3 round1 = vec3(u.centre.xy / max(u.centre.z, .01), u.c.x / max(u.centre.z, .01)); // where the bird is now
    const int STEPS = 4; float t0 = 0.; vec3 where = p; 
    // All three wind scales in flight.txt are stationary in space.
    // Blend velocities when the scale changes, never world coordinates.
    const float middle=1./.90;
    bool dive = T >= 214. && T <= 219.;
    float f1 = (dive || e.air.z<middle) ? 1. : middle;
    float fNext = (dive || e.air.z>=middle) ? 1.25 : middle;
    float blend = clamp((e.air.z-f1)/(fNext-f1),0.,1.);
    if (blend>=1.) { f1=fNext; blend=0.; }
    float f2=f1*2.73;
    for (int m = 0; m < STEPS; m++) {
        float t1 = a * pow(float(m + 1) / float(STEPS), 1.5), dt = t1 - t0, mid = .5 * (t0 + t1), on = 1. - exp(-mid * 4.5); vec3 slow = vec3(.013, .021, .017) * (te + mid);
        vec3 c = eddyAt(where * f1 + slow).xyz * e.air.x + eddyAt(where * f2 + slow * 2. + .37).xyz * e.air.y;
        if (blend>0.) {
            vec3 finer = eddyAt(where * fNext + slow).xyz * e.air.x
                       + eddyAt(where * (fNext * 2.73) + slow * 2. + .37).xyz * e.air.y;
            c = mix(c, finer, blend);
        }
        if (e.more.z != 0.) { vec3 d = where - u.f.xyz - round1; float rr = length(d.xy); c += vec3(d.y, -d.x, 0.) * e.more.z / (.35 + rr * rr) + vec3(d.xy, 0.) * -.10 * abs(e.more.z) / (.5 + rr); } // in a tight turn all of it is drawn round the bird
        where += c * on * dt; t0 = t1;
    }
    p = where; if (kind == 3) p += b3 * .02 * a;
    p -= u.f.xyz;
    if (sits) p *= 1. - .020 / max(p.z, .3); // on the side we see
    if (te > 7.8 && te < 9.9 && T < 14.) { float k0 = p.z / u.c.x, mid0 = -.022 * k0; p.x = mid0 + (p.x - mid0) * mix(1., mix(.80, .46, smoothstep(8.15, 8.75, te)), smoothstep(.10, 1.1, a)); p.y -= k0 * .030 * a * a * (.3 + g2.y); } // what it leaves when it leaps up draws together
    // For the first few centimetres of the plume the vane entrains
    // the air. Release smoothly into the ballistic trajectory.
    if (side<2 && a<.105 && closeBy(T) > .5) { // (elsewhere it made them wait at the edge)
        float now=clamp(round(e.when.x*60.)-T*60.,0.,1.);
        vec3 shaft=mix(wayAt4(0,side,s,v),wayAt4(1,side,s,v),now).xyz-u.f.xyz;
        p=mix(shaft,p,.38+.62*smoothstep(0.,.105,a));
    }
    if (side < 2 && T > 219.2 && T < 223.) { // under it the sheet turns into smoke the longer it hangs
        float e4 = smoothstep(219.2, 219.7, T) * smoothstep(223., 221.8, T) * smoothstep(.15, 1.1, a); vec2 q4 = p.xy + vec2(0., .10) * T;
        p.xy += e4 * (eddyAt(vec3(q4 * .55, T * .10)).xy * .085 + eddyAt(vec3(q4 * 1.6 + .31, T * .17)).xy * .055 + eddyAt(vec3(q4 * 4.1 + .63, T * .28)).xy * .024);
    }
    float landed = 1.;
    // Gliding down to the ground (214 .. 218.5 s): what the wings leave comes past us, spreads and hangs below their ends, next to the body it stays thin; the air turns it over in puffs of three sizes, and a few plumes stream off up and back.
    // (It stood over the wings as an upright box before, with straight sides)
    if (side < 2 && T > 213.8 && T < 218.9) {
        float on = smoothstep(213.8, 215.2, T) * smoothstep(218.9, 218.2, T), low = on * smoothstep(215.2, 216.6, T), go = (1. - exp(-a * 2.6)) * (sits ? 0. : 1.), far = smoothstep(.10, .95, s), own = sm(vec2(s * 6. + float(side) * 31., te * .9)), way2 = side == 0 ? -1. : 1.;
        if (dot(way.w[cell(0, side, TS - 1, 0)].xyz - way.w[cell(0, side, 0, 0)].xyz, vec3(1., 0., 0.)) * way2 < 0.) way2 = -way2; // which side of the picture this wing is on
        p.y -= low * go * far * (.02 + .46 * g2.y) * (.35 + 1.1 * own); p.x += low * way2 * go * far * .26 * g2.z * own;
        float plume = exp(-pow((s - .50 - .05 * float(side)) / .055, 2.)) + .8 * exp(-pow((s - .93) / .05, 2.)) * float(way2 > 0.); p.xy += on * smoothstep(217., 216.2, T) * plume * min(a, 1.6) * (way2 > 0. ? vec2(.34, .24) : vec2(.20, .36));
        vec2 q3 = p.xy + vec2(0., .05) * T; float e3 = on * go;
        vec3 r1 = eddyAt(vec3(q3 * .62, T * .08)); p.xy += e3 * r1.xy * .062; vec3 r2 = eddyAt(vec3(q3 * 1.75 + .31, T * .15)); p.xy += e3 * r2.xy * .046; p.xy += e3 * eddyAt(vec3(q3 * 4.4 + .63, T * .28)).xy * .021;
        float fold3 = .5 + .32 * r1.z + .28 * r2.z; // the same two looks say where it is folded
        landed = mix(1., .28 + 1.5 * smoothstep(.25, .95, fold3), on * (sits ? .4 : 1.));
    }
    // At 218 s it falls through the ground: its fire falls after it, splashes over the ground to both sides and sinks into it.
    if (T > 217.9 && T < 222. && te < 219.35) {
        float fall = max(0., min(a, T - 217.95)), g = -.266 * p.z / u.c.x, k1 = p.z / u.c.x; p.y -= .62 * fall * fall * (.45 + 1.1 * g2.y); { vec2 at1 = p.xy / k1; float hold = smoothstep(.02, .45, fall); p.xy += k1 * hold * (eddyAt(vec3(at1 * 2.7 + .13, T * .16)).xy * .030 + eddyAt(vec3(at1 * 7.9 + .57, T * .27)).xy * .012); } float under = g - p.y; landed *= mix(1., .16 + .5 * g2.z * g2.z * g2.z, smoothstep(.12, .55, fall));
        if (under > 0.) { // it heaps up: higher at the sides than in the middle, in waves that sink
            // Ease into impact. A hard sign switch used to teleport embers
            // across the projected centre as the phoenix banks.
            float contact = smoothstep(0., .073, under) * smoothstep(217.88,218.24,T);
            float to = 2.*smoothstep(-.085,.085,p.x-u.centre.x*k1)-1.;
            float run = 1. - exp(-under * 1.6);
            p.x += contact*(to * run * (.05 + .85 * g2.x * g2.x) + .06 * b3.x);
            // A bank of fire as the recording has it: one tall crest at the left, a low hump, a broad swell at the right; all of it rolls outwards and sinks, and the air curls its edge.
            // (Its height came from noise on a lattice before: between the lattice's points the slopes were straight, a row of tents)
            float x1 = p.x / k1, heap = swell(x1, T), rim = step(.86, fract(g2.y * 7.31 + h.x * 3.7)), off1 = step(.93, fract(g2.y * 13.7 + h.x * 9.1)), up1 = mix(pow(g2.w, .80), 1. - .30 * g2.w * g2.w, rim), y1 = heap * up1 * (.25 + .75 * min(1., run * 4.));
            // Puffs of three sizes, each carried by the one before it: what was a smooth hill becomes smoke that turns over.
            vec2 q1 = vec2(x1, y1), roll = vec2(sign(x1) * -.045, .02) * (T - 218.); float edge = smoothstep(.0, .07, y1);
            q1 += eddyAt(vec3((q1 + roll) * 2.1, T * .09)).xy * .018 * edge; q1 += eddyAt(vec3((q1 + roll) * 5.7 + .31, T * .17 + .3)).xy * .0135 * edge; q1 += eddyAt(vec3((q1 + roll) * 14.3 + .63, T * .31 + .7)).xy * .0060 * edge;
            q1 += b3.xy * mix(.0016, .0075, g2.z * g2.z) * edge; if (off1 > .5) q1 += vec2(b3.z * .02, abs(b3.x) * .035) * (.4 + (T - 218.) * .7) * edge; // some of it is thrown off as sparks
            float fold1 = .5 + .32 * eddyAt(vec3((q1 + roll) * vec2(3.1, 4.3) + .17, T * .12)).x + .26 * eddyAt(vec3((q1 + roll) * vec2(8.3, 11.) + .47, T * .2)).y; // hot folds, and hollows between them
            p.x += contact * k1 * (q1.x - x1); p.y = mix(p.y, g + k1 * max(0., q1.y), contact);
            landed = mix(landed, mix(.46, .10, smoothstep(219.1, 220.8, T)) * (.30 + 1.15 * g2.z * g2.z) * (.16 + 1.75 * smoothstep(.22, .95, fold1)), contact); }
        { float k5 = p.z / u.c.x, h5 = p.y / k5 + .266; landed *= mix(1., 1. - smoothstep(.10, .19, h5), smoothstep(.26, .36, abs(p.x / k5)) * smoothstep(218.15, 218.5, T)); } // no pillar of it at the edge of the picture
    }
    fineness = flat_; if (flat_ > 0. && !sits) w *= smoothstep(.02, .15, a); /* not while it still lies on the edge it comes from: that drew a line round the wing */ float lot = h.z, big = 1. + e.life.w * pow(h.w, 18.) * 2.6; if (kind == 3) big = 1.5 + 1.6 * h.z * h.z;
    if (kind == 3 && T > 126.8 && T < 131.) { // large sparks between us and it
        float near = smoothstep(126.8, 127.4, T) * smoothstep(131., 130.2, T); if (fract(h.w * 37.7) > mix(1., .03, smoothstep(0., .12, near))) return false; big *= mix(1., 3.5 + 8. * pow(fract(h.w * 91.3), 3.), near); w *= mix(1., 2.5, near); }
    r = e.life.z * (.75 + .5 * lot) * big; float flick = 1. + e.look.w * (sin(T * (7. + 13. * h.w) + lot * 60.)) * (kind == 3 || big > 1.3 ? 1. : .35);
    if (kind < 2) { float wide = smoothstep(113., 114., T) * smoothstep(126., 125., T); w *= mix(.95, 1.15, wide) + mix(.55, .25, wide) * exp(-a * 1.4) * (sits ? 0. : 1.); } // just shed it burns brightest
    I = landed * lit * w * life * flick * e.pic.w * (.45 + 1.1 * h.z * h.z + e.life.w * 3.5 * pow(h.w, 18.)) * (kind == 3 ? 1.6 : 1.);
    hot = clamp(e.look.x * (.74 + .26 * exp(-a * 1.3)) + .22 * (g.w - .5) + .25 * pow(h.w, 14.), 0., 1.); return I > 1e-5;
}
