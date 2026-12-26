// Smooth chance 0 .. 1 out of the eddies' block: one look instead of four numbers worked out.
float sm(vec2 p) { return clamp(.5 + .30 * textureLod(eddy, vec3(p * .19, .37), 0.).x, 0., 1.); }
// Grain i now: where (as the camera sees it), its light, how hot it is, its radius. False: there is none.
vec4 wayAt4(int j, int side, float s, float v)
{
    float x = clamp(s, 0., 1.) * float(TS - 1); int a = min(int(x), TS - 2); x -= float(a);
    int k = v < kV[1] ? 0 : v < kV[2] ? 1 : 2; float y = (v - kV[k]) / (kV[k + 1] - kV[k]);
    return mix(mix(way.w[cell(j, side, a, k)], way.w[cell(j, side, a, k + 1)], y), mix(way.w[cell(j, side, a + 1, k)], way.w[cell(j, side, a + 1, k + 1)], y), x);
}
// How much comes off the wing at place s at second t.
float shed(float s, float t, float side)
{
    float k = side * 37. + 11., bend = (sm(vec2(s * 2.3 + k, t * .55)) - .5) * 1.5 + (sm(vec2(s * 6.1 + k * 2., t * 1.3)) - .5) * .55;
    float a = 1. - abs(2. * sm(vec2(s * 6.5 + bend * 1.5 + k, t * .28 + 7.)) - 1.), b = 1. - abs(2. * sm(vec2(s * 17. + bend * 3.1 + k * 3., t * .6)) - 1.), c = sm(vec2(s * 41. + bend * 6. + k, t * 1.1)), puff = sm(vec2(s * 3.1 + k * 5., t * 1.4 + 20.));
    float out1 = e.life.w * .5; return (.05 + 2.3 * pow(a, 4.5) + 1.2 * pow(b, 5.) * (.3 + a)) * (.35 + 1.3 * c) * mix(1., .25 + 1.6 * smoothstep(.25, .75, puff), .8) * mix(.16, 1.25, smoothstep(.20, .52, s + .10 * (puff - .5)));
}
bool grain(uint i, out vec3 p, out float I, out float hot, out float r)
{
    p = vec3(0); I = hot = r = 0.; float T = u.a.w; vec4 h = rnd(i, 0u); // what stays the same for this place in the row
    float all = e.much.x + e.much.y + e.much.z + e.much.w, pick = (float(i) + .5) / e.pic.z * all; bool line = pick >= e.much.x && pick < e.much.x + e.much.y; // what it is stays the same too: threads live long
    // How long a place in the row takes until its next grain never changes (or all of them would jump about while the rows of numbers go over into one another); how long the grain is seen does.
    const float SHORT = 1.0, LONG = 5.0; float L = line ? mix(LONG * .62, LONG, h.x) : mix(SHORT, LONG, h.x * h.x); float lasts = min(L, line ? mix(e.life.y * .62, e.life.y, h.x) : mix(e.life.x, e.life.y, h.x * h.x)); float ph = h.y * L * 7., n = floor((T + 100. + ph) / L), te = n * L - ph - 100.;
    // What a stroke throws off is much more than what a wing sheds as it glides: some of the grains wait for it.
    { float q = fract(h.x * 7.31 + h.y * 3.17), q2 = fract(h.x * 13.7 + h.y * 29.3); if (te > 5.6 && te < 7.92 && q < .85) te = 7.92 + .90 * q2; else if (te > 48.6 && te < 50.7 && q < .62) te = 50.72 + .62 * q2; else if (te > 61.7 && te < 63.95 && q < .85) te = 63.95 + .62 * q2; else if (te > 130.6 && te < 132.7 && q < .85) te = 132.7 + .95 * q2; else if (te > 229. && te < 231.1 && q < .85) te = 231.1 + .85 * q2; }
    float a = T - te; if (a < 0.) return false;
    float x = round(e.when.x * 60.) - te * 60.; int j = int(x); if (j < 0 || j + 2 >= TM) return false; x -= float(j);
    vec4 g = rnd(i, uint(n) + 1u), g2 = rnd(i, uint(n) + 90001u);
    int side = g.x < .5 ? 0 : 1; float s, v, w = 1.; int kind;
    if (pick < e.much.x) { // off a feather's face: from its middle on, more from its end; where along the wing: more from the hand
        kind = 0; s = 1. - pow(g.z, .72) * .97; v = mix(e.look.z, 1.04, 1. - g.w * g.w);
        // It does not come off evenly: in streams that wander over the wing, split and thin out, with next to nothing between them, and in puffs.
        w = shed(s, te, float(side)); { float plume = smoothstep(37.5, 39., te) * smoothstep(52.6, 51.8, te) + smoothstep(113., 114.5, te) * smoothstep(126., 125., te) + .8 * smoothstep(230.6, 231.2, te) * smoothstep(234.6, 233.6, te); float cloud = smoothstep(113., 114.5, te) * smoothstep(126., 125., te) + smoothstep(50.4, 50.8, te) * smoothstep(53.4, 52.8, te) + smoothstep(38.6, 39.4, te) * smoothstep(42.6, 41.8, te) + smoothstep(8.6, 9.0, te) * smoothstep(12.8, 11.8, te); w = mix(w, 1.15 * pow(w, 2.1), max(plume * mix(.85, .30, cloud), .85 * u.wake.x)); w = mix(w, .55 + .45 * w, .25 * cloud); }
        // Most of it is combed into fine strands, each from one feather's end, wandering a little, no two as bright.
        if (h11(g.y * 911.7 + 3.) < mix(.46, .26, smoothstep(37.5, 39., te) * smoothstep(54.6, 52.8, te) + .9 * smoothstep(50.3, 50.8, te) * smoothstep(53.4, 52.8, te) + 1.2 * smoothstep(8.6, 9.0, te) * smoothstep(12.8, 11.8, te) + 1.7 * smoothstep(113., 114.5, te) * smoothstep(127., 126., te) + smoothstep(230.6, 231.2, te) * smoothstep(235.6, 234.6, te))) { float F = 30., f0 = s * F, m = floor(f0) + float(side) * 71., c = floor(f0) + .5 + .95 * (h11(m + 5.) - .5) + 1.4 * (vn1(te * .55 + m * 3.7) - .5) + .30 * (vn1(te * 2.3 + m * 1.9) - .5), own = h11(m * 1.7 + 9.); s = clamp((c + (f0 - floor(f0) - .5) * mix(.10, .34, own)) / F, .02, 1.); w *= (.16 + 2.7 * own * own * own) * (.45 + 1.1 * vn1(te * 1.3 + m * 2.9)); v = mix(1.035, .90, g.w * g.w); } // as it comes close one sees them one by one: tall flames, with nearly nothing between
    } else if (pick < e.much.x + e.much.y) { // threads: one from the last feather's tip, others from here and there along the edge; where they start wanders, they are of all widths, and beaded
        kind = 1; float q = floor(g.z * 19.), m = q * 13.7 + float(side) * 57., thin = h11(m + 3.), wide = .006 + .055 * thin * thin * thin;
        if (q < 1.5) { s = .985 + .010 * bell(g2).x; w = .55 + .9 * vn1(te * 1.9 + m); }
        else { s = .08 + .90 * (q - 1.5) / 17. + .07 * (vn1(te * .35 + m) - .5) + .025 * (vn1(te * 1.9 + m) - .5) + bell(g2).x * wide * .7 * (.4 + vn1(te * 1.1 + m * 2.)); w = (.35 + 1.5 * thin) * (.30 + 1.3 * vn1(te * .8 + m * 2.1)); }
        w *= .30 + 1.5 * pow(vn1(te * 8.3 + m), 2.) + .35 * vn1(te * 23. + m); v = mix(1.03, .88, g.w * g.w * wide * 8.);
    } else if (pick < e.much.x + e.much.y + e.much.z) { kind = 2; side = 2; s = g.z; v = mix(.45, 1.04, g.w); w = .4 + 1.2 * sm(vec2(s * 9., te * 2.7)); }
    else { kind = 3; s = 1. - g.z * .97; v = mix(e.look.z, 1.04, g.w); w = (.3 + 1.4 * smoothstep(.3, .8, sm(vec2(s * 5. + float(side) * 30., te * 1.7)))) * step(.35, h.w); }
    if (side < 2 && te < 9.8 && te > 7.) w *= mix(smoothstep(.12, .62, s) * 1.5, 1.6, smoothstep(8.3, 8.8, te)); // when it leaps up most of it streams off the hands
    if (side < 2 && te > 50.2 && te < 55.) w *= (.25 + 1.05 * smoothstep(.25, .60, s)) * (1. + 1.3 * smoothstep(50.7, 50.95, te) * smoothstep(51.75, 51.45, te)); // over the hall the middle stays clear
    // It glows up, holds, and dies at a time of its own.
    if (te > 7.8 && te < 9.8) lasts = min(lasts, 3.0 + 1.6 * h.x);
    float end = lasts * mix(.55, 1., g2.x), life = smoothstep(0., line ? .014 : mix(.032, .16, u.wake.x), a) * (1. - smoothstep(end * (line ? .45 : .30), end, a)); if (life <= 0.) return false;
    { float stay = clamp(w * 1.6, .10, 1.); if (fract(g2.w * 7.13 + g.x * 3.7) > stay) return false; w /= stay; }
    // Threads start on individual vanes, just inside their tips.
    // Do not extrapolate beyond the last point on the feather.
    if (side < 2) {
        float shaft=round(clamp(s,0.,1.)*float(TS-1))/float(TS-1);
        s=mix(s,shaft,line ? mix(.42,.94,g2.z) : .20);
        v=min(v,.956+.041*g2.x);
    }
    vec4 A = wayAt4(j, side, s, v), B = wayAt4(j + 1, side, s, v), at = mix(A, B, x); vec3 vel = (A.xyz - B.xyz) * 60.; float lit = at.w; if (lit < .004) return false;
    p = at.xyz; vec3 b3 = bell(g2.wxyz);
    if (side < 2) p += (at.xyz - wayAt4(j, side, 0., .5).xyz) * .22 * mix(mix(.35, 3.2, smoothstep(37.5, 38.8, T) * smoothstep(51., 49.8, T) + smoothstep(113.8, 114.8, T) * smoothstep(118., 117.2, T)), 1., u.wake.x) * (1. - exp(-a * 1.6)); // what the wings push away goes on outwards for a while: the curtain grows wider than they are
    // Thrown off with a little of the wing's own way, soon stopped by the air.
    float k = e.air.w, gone = (1. - exp(-k * a)) / k; float wild = kind == 3 ? 2.6 : 1.; float quick = length(vel); vec3 way1 = vel * e.go.x * (kind == 3 ? .5 + 1.1 * g2.w : .75 + .5 * g2.w);
    float loose1 = kind == 3 ? 1. : kind == 1 ? .5 : 1. + 3. * step(.93, g2.z); p += (way1 + b3 * (e.go.y + .020 * quick) * loose1 + (kind == 3 ? b3 * (e.more.x + .10 * quick) : vec3(0))) * gone; p.y += e.go.z * a * a * .5 * (.6 + .8 * g2.y);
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
        vec3 c = textureLod(eddy, where * f1 + slow, 0.).xyz * e.air.x + textureLod(eddy, where * f2 + slow * 2. + .37, 0.).xyz * e.air.y;
        if (blend>0.) {
            vec3 finer = textureLod(eddy, where * fNext + slow, 0.).xyz * e.air.x
                       + textureLod(eddy, where * (fNext * 2.73) + slow * 2. + .37, 0.).xyz * e.air.y;
            c = mix(c, finer, blend);
        }
        if (e.more.z != 0.) { vec3 d = where - u.f.xyz - round1; float rr = length(d.xy); c += vec3(d.y, -d.x, 0.) * e.more.z / (.35 + rr * rr) + vec3(d.xy, 0.) * -.10 * abs(e.more.z) / (.5 + rr); } // in a tight turn all of it is drawn round the bird
        where += c * on * dt; t0 = t1;
    }
    p = where; if (kind == 3) p += b3 * .02 * a;
    p -= u.f.xyz;
    if (te > 7.8 && te < 9.9 && T < 14.) { float k0 = p.z / u.c.x, mid0 = -.022 * k0; p.x = mid0 + (p.x - mid0) * mix(1., mix(.80, .46, smoothstep(8.15, 8.75, te)), smoothstep(.10, 1.1, a)); p.y -= k0 * .030 * a * a * (.3 + g2.y); } // what it leaves when it leaps up draws together
    // For the first few centimetres of the plume the vane entrains
    // the air. Release smoothly into the ballistic trajectory.
    if (side<2 && a<.105) {
        float now=clamp(round(e.when.x*60.)-T*60.,0.,1.);
        vec3 shaft=mix(wayAt4(0,side,s,v),wayAt4(1,side,s,v),now).xyz-u.f.xyz;
        p=mix(shaft,p,.38+.62*smoothstep(0.,.105,a));
    }
    float landed = 1.;
    // At 218 s it falls through the ground: its fire falls after it, splashes over the ground to both sides and sinks into it.
    if (T > 217.9 && T < 222. && te < 219.35) {
        float fall = max(0., min(a, T - 217.95)), g = -.266 * p.z / u.c.x, k1 = p.z / u.c.x; p.y -= .62 * fall * fall * (.45 + 1.1 * g2.y); float under = g - p.y;
        if (under > 0.) { // it heaps up: higher at the sides than in the middle, in waves that sink
            // Ease into impact. A hard sign switch used to teleport embers
            // across the projected centre as the phoenix banks.
            float contact = smoothstep(0., .073, under) * smoothstep(217.90,218.12,T);
            float to = 2.*smoothstep(-.085,.085,p.x-u.centre.x*k1)-1.;
            float run = 1. - exp(-under * 1.6);
            p.x += contact*(to * run * (.05 + .85 * g2.x * g2.x) + .06 * b3.x);
            float x1 = p.x / k1, heap = .012 + .125 * smoothstep(.30, .85, vn2(vec2(x1 * 11. + 2.7, .55 * T))) * smoothstep(.04, .22, abs(x1 + .012)) + .03 * smoothstep(.4, .8, vn2(vec2(x1 * 31., .9 * T + 9.)));
            heap *= .55 + .9 * vn2(vec2(x1 * 75. + 5., 1.4 * T)); float up1 = pow(g2.w, 2.1) * (1. + .5 * b3.y * g2.z); p.x += contact * k1 * .020 * (vn2(vec2(x1 * 40., up1 * 7. - T)) - .5) * up1 * 2.;
            p.y = mix(p.y,g + k1 * heap * up1 * 1.25 * (.25 + .75 * min(1., run * 4.)) * mix(1., .12, smoothstep(219.0, 221.2, T)),contact); landed = mix(1.,mix(.34, .10, smoothstep(219.2, 221., T)) * (.35 + 1.3 * g2.z * g2.z),contact); }
    }
    float lot = h.z, big = 1. + e.life.w * pow(h.w, 18.) * 2.6; if (kind == 3) big = 1.5 + 1.6 * h.z * h.z;
    if (kind == 3 && T > 126.8 && T < 131.) { // large sparks between us and it
        float near = smoothstep(126.8, 127.4, T) * smoothstep(131., 130.2, T); if (fract(h.w * 37.7) > mix(1., .03, smoothstep(0., .12, near))) return false; big *= mix(1., 3.5 + 8. * pow(fract(h.w * 91.3), 3.), near); w *= mix(1., 2.5, near); }
    r = e.life.z * (.75 + .5 * lot) * big; float flick = 1. + e.look.w * (sin(T * (7. + 13. * h.w) + lot * 60.)) * (kind == 3 || big > 1.3 ? 1. : .35);
    if (kind < 2) { float wide = smoothstep(113., 114., T) * smoothstep(126., 125., T); w *= mix(.75, 1.15, wide) + mix(1.5, .25, wide) * exp(-a * 2.6); } // just shed it burns brightest
    I = landed * lit * w * life * flick * e.pic.w * (.45 + 1.1 * h.z * h.z + e.life.w * 3.5 * pow(h.w, 18.)) * (kind == 3 ? 1.6 : 1.);
    hot = clamp(e.look.x * (.74 + .26 * exp(-a * 1.3)) + .22 * (g.w - .5) + .25 * pow(h.w, 14.), 0., 1.); return I > 1e-5;
}
