#version 440
#extension GL_GOOGLE_include_directive : require
#include "film_hoop.glsl"
layout(location = 0) in vec3 st;
layout(location = 1) in vec2 spot;
layout(location = 2) in vec3 edge2;
layout(location = 3) in vec3 away_;
layout(location = 4) in float ring;
layout(location = 0) out vec4 o;
float vn1(float x) { float i = floor(x), f = fract(x); f = f * f * (3. - 2. * f); return mix(h11(i), h11(i + 1.), f); }
float vn2(vec2 p) { vec2 i = floor(p), f = fract(p); f = f * f * (3. - 2. * f); float a = i.x + i.y * 57.31; return mix(mix(h11(a), h11(a + 1.), f.x), mix(h11(a + 57.31), h11(a + 58.31), f.x), f.y); }
// Later inside the tube: hardly any light between the lines. Many of them are hair-thin, all round their circle, each with a few gleams that slide
// along it; now and then a broad soft ribbon of fine strands with one long gleam. x: how much light (film_ramp.glsl), y: pale light of its own.
vec2 hairs(float q, float th, float fs, float many, float on, float T)
{
    float room = smoothstep(.36, .10, fs * many); if (room <= 0.) return vec2(0.); // (where they lie closer than the pixels, none: they would break up into dots)
    float x = q * many, i = floor(x), h = h11(i * 1.37 + many), h2 = h11(i * 2.11 + many * 3.), h3 = h11(i * 3.7 + many * 5.), h4 = h11(i * 5.3 + many * 7.); if (h > on) return vec2(0.);
    float w = mix(.0060, .0155, h4 * h4), ww = max(w, 1.12 * fs), d = abs(fract(x) - .5 - (h2 - .5) * .7) / many, line = exp(-d * d / (ww * ww) * 1.6) * w / ww;
    float n = 3. + floor(h3 * 4.), a = fract(th / TAU * n + h2 * 7. + T * mix(-.05, -.22, h4)), g = (a - .5) / (mix(.05, .17, h3 * h3) * mix(.8, 1., smoothstep(55., 64., T))), gleam = exp(-g * g * 1.8), faint = (.02 + .16 * h4 * h4 * h4) * mix(.3, 1., smoothstep(55., 64., T));
    float a2 = fract(th / TAU * (n + 2.) + h4 * 5. + T * mix(-.03, -.16, h2)), g2 = (a2 - .5) / .16; faint += .30 * exp(-g2 * g2 * 2.);
    // Uneven packets drift along each closed orbit. The phase matches at
    // the seam and the soft wing dies before it can touch the next cell.
    float packet = exp(-g * g * .48);
    float b = mix(.28, 1.78, h2 * h2 * h2);
    float halo = exp(-d * d / (ww * ww) * .12) * min(w / ww, 1.)
                 * (1. - smoothstep(.32,.5,abs(fract(x) - .5)));
    float spark = gleam * (.58 + .42 * cos(3.1 * g + h * TAU));
    return room * b * vec2(line * (.44 * faint + 1.10 * gleam) + .81 * halo * packet,
        .018 * line * faint + (line + .39 * halo) * mix(.13,2.65,h4*h4) * spark);
}
vec2 ribbon(float q, float th, float fs, float T, float off)
{
    float x = q * .95 + off, i = floor(x), h = h11(i * 1.9 + off * 3. + 2.), h2 = h11(i * 2.7 + off * 5. + 4.), h3 = h11(i * 4.3 + off * 7. + 6.); if (h > .62) return vec2(0.);
    float w = mix(.07, .20, h3), d = (fract(x) - .5 - (h2 - .5) * .4) / .95 / w; float body = exp(-d * d * 1.6);
    float str = .5 + .55 * (vn1(q * 13. + i * 3.) - .5) + .55 * (vn1(q * 29. + i * 9.) - .5) + .8 * (vn1(q * 71. + i * 5.) - .5) * smoothstep(.5, .1, fs * 71.) + .6 * (vn1(q * 170. + i) - .5) * smoothstep(.5, .1, fs * 170.);
    float lane = floor(q * 29. + i * 9.), a = fract(th / TAU * 2. + h2 + T * mix(-.03, -.10, h) + .035 * (vn1(q * 29. + i * 9.) - .5)), up = smoothstep(.0, .17, a) * smoothstep(.58, .14, a), far_ = .22 + .14 * sin(th * 3. + h * 9.);
    float glint = smoothstep(.34,.94,.5 + .5 * cos(4. * TAU * a + 4. * h3));
    float burst = up * (.38 + 1.15 * glint);
    return body * (.60 + .70 * sat(str) * sat(str)) *
        vec2(.66 * far_ + 2.2 * burst, 2.34 * burst * burst * smoothstep(.45,.9,str) * body * body);
}
// Rings of light round the tube, one to a cell: each with its own width and strength, stronger along a part of its way.
float rings(float q, float th, float fs, float many, float T)
{
    float room = smoothstep(.45, .15, fs * many); if (room <= 0.) return 0.;
    float x = q * many, i = floor(x), h = h11(i * 1.71 + many), h2 = h11(i * 2.93 + many * 2.), h3 = h11(i * 4.17 + many * 3.), w0 = mix(.06, .24, h3 * h3), w = max(w0, .85 * fs * many), d = fract(x) - .5 - (h2 - .5) * .5, line = exp(-d * d / (w * w)) * min(1., w0 / w + .15);
    float arc = th - T * mix(.20,.48,h3) + h2 * TAU;
    float broad = smoothstep(-.82,.91,cos(3. * arc + .84 * sin(5. * arc + h)));
    float flash = pow(.5 + .5 * cos(9. * arc + 2. * sin(3. * arc)),4.);
    return room * line * (.10 + 1.25 * h * h * h) * (.25 + .8 * broad + 1.23 * broad * flash);
}
void main()
{
    float away = away_.x, own = away_.y;
    if (st.z > .5) { // the funnel's faint outer skin: a few thin streaks and hardly any blue between them
        float T_ = u.view.w, q_ = own - T_ * .06, fs_ = max(fwidth(own), 1e-5), e_ = abs(edge2.x), f_ = edge2.z, on_ = smoothstep(42.6, 44., T_) * smoothstep(51.2, 50.2, T_) * smoothstep(0., .12, f_) * smoothstep(1., .7, f_);
        float c_ = exp(-e_ / .16) * smoothstep(0., .05, e_), few = rings(q_, st.y + 3., fs_, 4., T_) + .8 * rings(q_ + .4, st.y, fs_, 9., T_); // (only where it is seen along itself)
        o = vec4(vec3(.14, .20, .26) * few * few * c_, c_ * (.16 + 1.15 * few)) * on_ * u.g.x; return; }
    // (fs: how much of the skin one line can at least be wide; seen from outside the light is soft, so not a pixel but a six hundredth of the picture)
    float edge = abs(edge2.x), s = st.x, near = nearSide(edge2.x), T = u.view.w, in_ = u.beat.w, fr = max(fwidth(ring), 1e-5), fs = fr * mix(1., max(1., u.view.x * .00155), smoothstep(39., 39.5, T) * smoothstep(53., 52., T)), q = ring - T * .10 - 1.7 * smoothstep(47.8, 40.8, T) * smoothstep(5.2, 2.4, own); // (by the planet they stay behind while the camera comes round)
    vec3 r = normalize(vec3(spot, u.ball.w)), c = u.ball.xyz; float b = dot(r, c), hid = smoothstep(1.012, .994, dot(c, c) - b * b) * step(0., b);
    float ends = smoothstep(0., mix(mix(.7, .10, smoothstep(48., 49.4, T)), .2, smoothstep(60., 66., T)), s) * (1. - smoothstep(u.beat.y - .6, u.beat.y + .5, s)) * (1. - smoothstep(u.g.z - .5, u.g.z, s)) * (1. - mix(.8 * smoothstep(48.5, 51., T), mix(.1, 1., smoothstep(57., 60., T)), in_) * (1. - smoothstep(52.4, 53., T) * smoothstep(60., 57., T)) * smoothstep(mix(7.5, 6.6, smoothstep(57., 60., T)), 8., s) * (1. - smoothstep(62., 67., T))), thick = min(1. / (edge + .16), 4.);
    // fine rings, each octave left out spot it would be finer than the pixels
    float n = .5 + .85 * (vn1(q * 5.) - .5) + .55 * (vn1(q * 13. + 4.) - .5) * smoothstep(.5, .1, fs * 13.) + .22 * (vn1(q * 41. + 9.) - .5) * smoothstep(.5, .1, fs * 41.) + .14 * (vn1(q * 113. + 2.) - .5) * smoothstep(.5, .1, fs * 113.);
    float round_ = .72 + .28 * sin(st.y * 1. + s * .7 + T * .3) + .16 * sin(st.y * 3. - T * .5 + s * 2.);
    // Only how much light there is; film_ramp.glsl gives it its colour.
    float late = smoothstep(58., 64., T), deep_ = smoothstep(51.2, 55.5, T), dn = mix(mix(.11, .24, late), .085, deep_) * u.g.y + mix(mix(.56, .30, late), .40, deep_) * (.12 * (1. - .6 * deep_) + mix(1.75 * sat(n) * sat(n), 2.9 * pow(sat(n), 4.), deep_)) * round_ * (.45 + .40 * thick) * u.g.y + .60 * pow(thick / 4., 4.) * u.g.y;
    { float calm = smoothstep(64., 71., T); dn = mix(dn, u.g.y * (.30 + .75 * smoothstep(.25, .85, vn1(q * 2.2 + 3.)) + .55 * smoothstep(.62, .95, vn1(q * 9. + 5.)) * vn1(q * 3.1)) * (.6 + .4 * round_), .85 * calm); }
    dn *= mix(mix(.10, .5, late), 1., smoothstep(2.6, 5.4, s));
    float p = pulseAt(s), comb = smoothstep(.28, .80, n), core_ = smoothstep(.62, .92, n + .5 * (vn1(q * 31. + 6.) - .5));
    float lines_ = .5 + .9 * (vn1(q * 23. + 1.) - .5) * smoothstep(.5, .1, fs * 23.) + .8 * (vn1(q * 61. + 4.) - .5) * smoothstep(.5, .1, fs * 61.) + .5 * (vn1(q * 150. + 7.) - .5) * smoothstep(.5, .1, fs * 150.), wash = smoothstep(51.8, 53.2, T);
    dn += mix(mix(.45, 1.3, late) + 2.0 * comb + 2.2 * core_, 2.15 + 2.6 * (lines_ - .5) + 1.0 * smoothstep(.60, .92, lines_) + .5 * (comb - .4) + .3 * core_, wash) * p * mix(.55, .95, in_) * (1. + 1.3 * smoothstep(5.2, 6.6, s) * smoothstep(51.5, 52.5, T) * smoothstep(55., 53.6, T)) * (.8 + .10 * thick) * (1. - 1.6 * in_ * (1. - in_));
    dn *= mix(1., 1. - mix(.96, 1., smoothstep(55., 59., T)) * near, in_);
    // Seen from outside. The skin is thin, so there is more of it to look through towards the outline: a broad soft brightening, fullest a little
    // inside, that thins out again to nothing at the outline itself. No line is drawn there.
    float o_ = 1. - in_; if (o_ > .001) { float w = s - (waist() - 5.06) * smoothstep(2., 4., s); // counted so that the waist is always at 5.06
    float bell2 = smoothstep(43.6, 44.6, T) * smoothstep(51., 50., T), near_ = exp(-pow((w - 4.9) / 1.3, 2.)), d = edge2.z * (1. - sqrt(max(1. - edge * edge, 0.))), waist_ = exp(-pow((w - 5.05) / .75, 2.)), soft = smoothstep(.0, mix(.013 - .007 * bell2, .0028, waist_), d), q3 = sat((n - .47) / .62);
    float first = (1. - smoothstep(43.5, 45.5, T)) * smoothstep(5., 4.2, s);
    float pinch = .85 * exp(-pow((w - 5.12) / .42, 2.)); // at the waist all the light runs through two points
    float hair = vn1(q * 58. + 3.) * smoothstep(.5, .1, fs * 58.) * vn1(st.y * 9. + floor(q * 58.) * 7.3), body = (.05 + .36 * smoothstep(4.6, 6., w) + (1.45 - .75 * bell2) * q3 * q3 + 1.1 * hair * hair * (1. - smoothstep(4.6, 5.4, w))) * (.55 + .75 * near_) * round_, gather = mix(1.6, 3.3, smoothstep(1.6, 4.6, s) * (.35 + .65 * max(near_, .9 * smoothstep(4.8, 5.6, s) * smoothstep(43., 46., T)))) * exp(-d / mix(.010, .006, waist_)) * (.35 + .9 * sat(n)) * (1. + 1.6 * waist_);
    gather += mix(1.7, .35, smoothstep(43.9, 43.0, T)) * exp(-pow((w - 5.08) / .16, 2.)) * (.20 + 1.3 * q3); // the waist itself is always lit
    if (T < 43.9) { float f1 = smoothstep(43.9, 43.0, T), arcs = smoothstep(.70, .93, vn1(q * 27. + 3.)) * (.25 + .9 * vn1(st.y * 2.4 + floor(q * 27. + 3.) * 5.1)) * smoothstep(.5, .15, fs * 27.); // in its first seconds thin arcs all over the lower bell, and blue light between them up through the waist
      float fresh = smoothstep(39.6, 39.2, T); body = mix(body, mix(.10, .30, fresh) + .20 * q3 * q3 + .30 * smoothstep(4.7, 5.3, s) + mix(1.2, .5, fresh) * arcs, f1); gather *= mix(1., .55 / (1. + 1.2 * waist_) * (1. + 3.2 * p * smoothstep(2.6, 3.6, s)), f1); pinch = max(pinch, f1 * smoothstep(1.4, 2.8, s) * .85);
      gather += 4.2 * f1 * p * smoothstep(.05, .11, u.beat.x) * smoothstep(1.8, 3.2, s) * smoothstep(5.0, 4.5, s) * exp(-d / .009) + 1.5 * f1 * p * near * smoothstep(.05, .11, u.beat.x) * smoothstep(2.1, 3.7, s) * smoothstep(5., 4.4, s); } // where the climbing rings turn over at the top they run together into one pale crest
    // Between the beats the waist is calm: one thin bright ring and haze.
    float calm = smoothstep(43.6, 44.4, T) * smoothstep(51., 50., T) * (1. - smoothstep(.07, .13, u.beat.x) * (1. - smoothstep(.45, .62, u.beat.x)));
    float arcs2 = smoothstep(.72, .95, vn1(q * 24. + 11.)) * (.2 + vn1(st.y * 2.1 + floor(q * 24. + 11.) * 3.7)) * smoothstep(.5, .15, fs * 24.);
    body = body * (1. - .45 * calm * near_) + bell2 * smoothstep(1.6, 2.6, s) * smoothstep(5.4, 4.6, w) * (.10 + 1.5 * arcs2); gather *= 1. - .55 * calm * near_ * (1. - .7 * exp(-pow((w - 5.08) / .08, 2.)));
    gather += bell2 * 2.4 * exp(-d / .0045) * smoothstep(1.8, 3., s) * smoothstep(5.6, 4.8, w); pinch = max(pinch, .6 * bell2); // the threads crowd at both sides of the bell
    // A few broad soft bands, not many lines; within them only a little grain runs along.
    float grain = .5 * (vn1(q * 38. + 2.) - .5) * smoothstep(.5, .1, fs * 38.) + .4 * (vn1(q * 97. + 5.) - .5) * smoothstep(.5, .1, fs * 97.), fine = .5 + .95 * (vn1(q * 5.2 + 2.) - .5) + .75 * (vn1(q * 12.5 + 7.) - .5) * smoothstep(.5, .1, fs * 12.5) + .55 * waist_ * (vn1(q * 26. + 1.) - .5) * smoothstep(.5, .1, fs * 26.) + .30 * grain + .10 * waist_, cf = smoothstep(.42, .80, fine), way = .25 / (edge + .10) * (.16 + 1.10 * cf) * (1.1 - .72 * smoothstep(.55, .95, edge) * (1. - smoothstep(4.4, 5.3, s))) * (1. + .7 * smoothstep(5., 5.8, s)) * (1. + .25 * grain);
 float climb = smoothstep(.06, .13, u.beat.x) * smoothstep(43.8, 42.6, T), lines = smoothstep(.56, .90, .5 + .9 * (vn1(q * 15. + 7.) - .5) + .5 * (vn1(q * 33. + 1.) - .5) * smoothstep(.5, .1, fs * 33.));
 way = mix(way, mix((mix(.17, .09, smoothstep(1.6, 3., s)) + .56 * smoothstep(.40, .92, fine) + .10 * grain) * (.85 + .15 * thick), .035 + .40 * lines, climb), first); // at first the whole bell by the planet is full of light
    float out2 = smoothstep(5.8, 6.8, s), ring_ = (1. + 1.2 * smoothstep(6.2, 7.1, s)) * mix(1., .10 + 1.25 * cf * cf * cf, out2) * mix(1., .5, smoothstep(5.8, 6.4, s)) * mix(1., mix(.72, 1., first), smoothstep(4.2, 2.6, s)); // far out in the funnel only a few thin lines, as bright as before
    float pulse_ = 3.7 * way * smoothstep(0., .25, way) * p * ring_ * mix(1., mix(mix(mix(.12, .85, first), .75, smoothstep(43., 45., T)), mix(1.15, .80, first), near), smoothstep(4.6, 3.6, s)); // (by the planet mostly the near side, or the two would fill each other's gaps)
    // Leave gaps between adjacent turning strands rather than a band
    // of constant thickness around both sides of the lower bell.
    float bend = bell2*smoothstep(1.1,2.8,s)*smoothstep(5.1,4.6,w);
    gather *= mix(1., .11+1.38*cf*cf, bend);
    body *= mix(1., .42+.82*cf, bend);
    pulse_ *= mix(1., .65+.68*cf, bend);
    gather += 1.85*waist_*exp(-d/.008)*(.45+.75*cf);
    { float aside = smoothstep(.030, .004, d), band_ = near_ * (1. - aside) * smoothstep(39.3, 39.8, T) * smoothstep(51., 49., T); body *= 1. - .55 * band_; gather *= 1. - .60 * band_; }
    dn = mix(dn, ((body + gather) * mix(low(s), 1., .55 * o_) * u.g.y * 1.3 + pulse_) * soft * mix(edge2.y, 1., pinch), o_);
    }
    { float way_in = smoothstep(50.6, 51.4, T) * smoothstep(53.4, 52.4, T); float thread_ = sat(.5 + .8 * (vn1(q * 19. + 3.) - .5) + .7 * (vn1(q * 47. + 8.) - .5) * smoothstep(.5, .1, fs * 47.) + .5 * (vn1(q * 121. + 1.) - .5) * smoothstep(.5, .1, fs * 121.));
        dn += way_in * p * (.34 + 1.5 * smoothstep(.42, .95, thread_) * smoothstep(.2, .6, n) + .35 * comb) * smoothstep(0., .03, edge2.z * (1. - sqrt(max(1. - edge * edge, 0.)))) * mix(1., .08, in_ * near); } // on the way in the ring stays as bright as before
    // The moment of the beat itself, seen from outside: for a tenth of a second the whole bell round the planet is full of light, in broad and fine
    // bands that run round it, with cyan between them; the half on the viewer's side passes in front of the planet and covers it.
    float up_ = .050 * smoothstep(52.9, 52.6, T) * smoothstep(1.6, 3.4, s); // (on the first beats it stays longer on the upper part)
    float flashed = 0., flashLit = 0.; float last5 = smoothstep(51.9, 52.02, T), flash = max(p, .95 * last5 * smoothstep(-.02, .015, u.beat.x)) * (1. - smoothstep(52.3, 52.7, T)) * (1. - smoothstep(.075 + mix(up_, -.005, last5), .135 + mix(1.2 * up_, -.012, last5), u.beat.x)) * smoothstep(5.2 + 2.2 * last5, 4.4 + 1.6 * last5, s);
    if (flash > .001) {
        float side = step(0., edge2.x) * 17., turn = sin(st.y + .6 + s * .25), k = mix(1., .90, smoothstep(43.2, 44.6, T)), d = edge2.z * (1. - sqrt(max(1. - edge * edge, 0.)));
        float broad = vn2(vec2(q * 5. + side, turn * .9)), mid_ = vn2(vec2(q * 16. + side * 2., turn * 1.3 + 5.)), thin = vn2(vec2(q * 47. + side, turn * 2. + 9.)), hairs = mix(.5, vn2(vec2(q * 140., turn * 3. + 3.)), smoothstep(.5, .12, fs * 140.));
        float band = sat(.50 + .30 * (broad - .5) + .85 * (mid_ - .5) + 1.05 * (thin - .5) * smoothstep(.5, .12, fs * 47.) + .40 * (hairs - .5));
        float lit = mix(1.02, .74, smoothstep(43.2, 44.6, T)) + .42 * smoothstep(.25, .60, band) + mix(1.55, 1.8, smoothstep(43.2, 44.6, T)) * smoothstep(.54, .84, band) + 1.7 * exp(-d / .014) * smoothstep(.6, 2., s);
        lit *= mix(.55, 1.45, near); // the near half, which arches over the planet, is the bright one
        // A handful of broad smooth bands, pale yellow inside and cyan at their sides, with clear gaps between them; the near half carries
        // them right across the planet. Later on, when the camera is on its way round, they lie over it as a thinner veil.
        float first_ = smoothstep(52.9, 52.6, T), veil_ = smoothstep(43.4, 45.5, T); if (first_ > 0.) {
            float w_ = q - mix(.62, .30, veil_) * log(1. + exp(-3. * (s - 2.5))), m1 = vn2(vec2(w_ * 7.5 + side, turn * .8 + 2.)), m2 = vn2(vec2(w_ * 17. + side * 3., turn * 1.1 + 6.)), t1 = .5 + .85 * (m1 - .5) + .75 * (m2 - .5) + .34 * (thin - .5) * smoothstep(.5, .12, fs * 47.) + .16 * (hairs - .5);
            float wide_ = smoothstep(.28, .62, t1), hot_ = smoothstep(.50, .80, t1);
            float full0 = smoothstep(51.6, 52., T); lit = mix(lit, mix(.34, 1., near) * (.62 + .75 * full0 + 1.38 * wide_ * (1. - .45 * full0) + mix(2.7, 2.2, veil_) * hot_ * (1. - .72 * full0)) + mix(3.4, mix(10., 3.2, veil_), smoothstep(.055, .09, u.beat.x)) * (1. - .75 * full0) * exp(-d / .015) * smoothstep(1.2, 2.6, s), first_); float full_ = smoothstep(51.6, 52., T); lit = lit * mix(1., mix(.30, .75, full_) + mix(.70, .25, full_) * smoothstep(1.0, 2.6, s), veil_ * first_) + first_ * full_ * mix(.4, 1.5, near); } // (the last beat before it goes in floods all of it)
        lit *= mix(1., mix(2.1, 1., near), smoothstep(48., 49.4, T)); flashed = flash * smoothstep(0., .005, d) * mix(edge2.y, 1., .8); flashLit = lit * k * mix(1., .52, smoothstep(51.5, 52., T)); flashLit = mix(flashLit, mix(1.18, 1.02, near) + 1.25 * (band - .5) + 1.35 * (broad - .5) + .55 * smoothstep(3., 6., s) + .8 * exp(-d / .02), .80 * last5); dn = mix(dn, flashLit, flashed); // (later both walls are lit alike)
    }
    { float up2 = o_ * smoothstep(39.6, 41., T) * smoothstep(50.5, 48.5, T) * mix(1., .35, smoothstep(43.6, 45.4, T)) * smoothstep(5.5, 6.6, s); // the far funnel stands full of blue light, fine pale lines in it
      dn += up2 * u.g.y * (.22 + .55 * sat(n) + .9 * smoothstep(.62, .95, .5 + .9 * (vn1(q * 27. + 5.) - .5) + .6 * (vn1(q * 64.) - .5) * smoothstep(.5, .1, fs * 64.)) * (.3 + .9 * vn1(st.y * 1.7 + floor(q * 27. + 5.) * 3.1))) * smoothstep(0., .012, edge2.z * (1. - sqrt(max(1. - edge * edge, 0.)))); }
    dn *= 1. - .62 * o_ * sat(p) * smoothstep(5.6, 6.6, s) * smoothstep(.30, .52, u.beat.x) * smoothstep(46., 48., T); // far out the ring is only a thin pale line
    float ring2 = p * o_ * smoothstep(43.4, 45.5, T) * smoothstep(51.4, 50.4, T) * smoothstep(4., 4.8, s) * smoothstep(7.6, 6.4, s); // the climbing ring is a bundle of such bands too
    if (ring2 > .001) { float side = step(0., edge2.x) * 17., b1 = .5 + .85 * (vn1(q * 8. + side) - .5) + .75 * (vn1(q * 19. + side * 2.) - .5) + .2 * (vn1(q * 52. + side) - .5) * smoothstep(.5, .12, fs * 52.); dn = mix(dn, dn * .45, ring2) + ring2 * (.75 + 1.0 * smoothstep(.25, .75, b1) + .8 * smoothstep(.52, .90, b1)) * mix(.75, 1.1, near); }
    dn += .45 * smoothstep(5., 7.2, s) * smoothstep(50., 51.6, T) * (1. - smoothstep(52.8, 53.9, T)) * (.25 + .9 * sat(n)) * (1. - .96 * near * in_); // on the way in, the far mouth is full of light
    float early = smoothstep(38.8,39.3,T)*smoothstep(44.3,43.3,T);
    float crest = early*smoothstep(.032,.074,u.beat.x)*smoothstep(.168,.113,u.beat.x);
    float scallop = smoothstep(.18,.86,vn1(q*8.6+1.7)+.39*(vn1(q*21.)-.5));
    float bell = smoothstep(1.4,2.8,s)*smoothstep(5.35,4.33,s);
    dn += crest * bell * (.35 + 1.12*scallop) * smoothstep(.01,.18,edge);
    dn *= 1. - .42*crest*bell*(1.-.6*scallop);
    dn *= 1. - .26*early*smoothstep(4.6,2.6,s)*sat(p);
    // Behind the climbing wave a broader arc remains briefly visible.
    float climb = smoothstep(44.,46.,T)*smoothstep(51.,50.,T)*
                  smoothstep(-.003,.035,u.beat.x)*smoothstep(.163,.075,u.beat.x);
    dn += climb*(.41+1.14*scallop)*smoothstep(.7,2.1,s)*smoothstep(5.95,4.3,s)
          *smoothstep(.045,.34,edge)*(.25+.75*near);
    float deep = smoothstep(51.,53.7,T)*smoothstep(62.,58.,T);
    float spread = smoothstep(51.4,53.6,T)*smoothstep(55.8,54.2,T);
    dn *= mix(1.,(.32+.50*comb)*mix(.55,1.,smoothstep(2.6,4.6,s)),deep*(1.-sat(p*1.2)));
    dn += spread*(.14+.39*comb)*(.5+.5*round_)*(1.-near);
    dn *= 1. - .43 * smoothstep(43., 46., T) * smoothstep(51.6, 50., T) * smoothstep(.075, .13, u.beat.x) * smoothstep(.19, .15, u.beat.x) * smoothstep(4., 2., s);
    // On the way in: blue air between the lines of the far part, the mouth itself full of pale light, and a gleam low on the right where the rings turn away.
    { float way2 = smoothstep(52., 53.4, T) * smoothstep(61., 56.5, T) * (1. - near); if (way2 > 0.) {
        vec2 g_ = (spot - vec2(mix(.146, .195, smoothstep(52.2, 55.8, T)), mix(.06, .125, smoothstep(52.2, 53.6, T)))) / vec2(.055, .075);
        dn += way2 * (.55 * smoothstep(4.6, 5.8, s) * (.55 + .6 * comb) + .9 * smoothstep(6.3, 7.4, s) * smoothstep(56.5, 53.4, T));
        dn += way2 * p * 1.6 * exp(-dot(g_, g_)); } }
    // The back-wall lights vanish on the near wall. Evaluate the
    // derivative before branching so grazing pixels keep their coverage.
    float edgeWidth = max(fwidth(edge2.x), 1e-6);
    float pale = 0.; vec3 glow_ = vec3(0); { float lateIn = smoothstep(50.4, 54.4, T); if (lateIn > 0.) {
        vec2 L = vec2(0.);
        float beat = 0.;
        if (edge2.x < .03) {
        L = vec2(.09 * vn1(q * 1.7 + 4.) * (.5 + .5 * round_) * smoothstep(1., 3.5, s), 0.); float knot = smoothstep(.30, .75, vn1(q * 2.3 + 9.)); float near_ = smoothstep(4.6, 1.5, s), t2 = st.y + .35 * vn1(q * 3.);
        float thin_ = (1. - .42 * smoothstep(66., 72., T)) * mix(1., .45 + .55 * smoothstep(3.6, 5.2, s), smoothstep(56., 53.5, T)); // (fewer and fewer of them later on; at first few by the planet)
        L += hairs(q, t2, fs, 9., mix(.40, .55, near_) * thin_, T) + hairs(q + .37, t2 + 2., fs, 19., mix(.12, .42, near_) * (.4 + .9 * knot) * thin_, T) + .7 * hairs(q + .11, t2 + 4., fs, 41., mix(.05, .34, near_) * (.3 + knot) * thin_, T) + hairs(q + .23, t2 + 5., fs, 73., .10 * smoothstep(2.6, 4.2, s) * smoothstep(70., 62., T), T);
        if (T > 54.) L += (ribbon(q, st.y, fs, T, 0.) * smoothstep(mix(1.6, .8, smoothstep(66., 72., T)), mix(3.4, 2.0, smoothstep(66., 72., T)), s) + ribbon(q, st.y + 1.7, fs, T, 17.5) * smoothstep(mix(2.6, 1.6, smoothstep(66., 72., T)), mix(4.6, 2.8, smoothstep(66., 72., T)), s)) * vec2(1., mix(.10, 1., smoothstep(60., 67., T))) * smoothstep(54., 63., T) * mix(.55, 1., smoothstep(62., 66., T));
        L *= 1. - .50 * smoothstep(3.3, 5.0, s) * smoothstep(54., 55.5, T) * smoothstep(62., 58., T); // (towards the far mouth few of them stand out)
        L *= 1. - .62 * smoothstep(4.4, 2.9, s) * smoothstep(51.8, 52.6, T) * smoothstep(56.5, 54., T); // (just through the wall, it is dark round the planet)
        L.x += .10 * round_ * smoothstep(.55, .8, vn1(q * 9. + 5.));
        // Soft blue light lies in broad bands between the lines, and some of them carry one long pale gleam.
        { float soft7 = smoothstep(54.5, 58., T) * smoothstep(83., 80., T) * smoothstep(1.3, 3.2, s); if (soft7 > 0.) { float w7 = smoothstep(.36, .82, vn1(q * 1.35 + 2.) + .22 * (vn1(q * 7.) - .5)), x7 = q * 1.9 + .3, i7 = floor(x7), h7 = h11(i7 * 2.3 + 1.), g7 = h11(i7 * 3.9 + 4.), d7 = (fract(x7) - .5 - (h7 - .5) * .4) / mix(.07, .17, g7), a7 = fract(st.y / TAU * 2. + h7 + T * mix(-.02, -.07, g7)), run7 = smoothstep(.0, .22, a7) * smoothstep(.62, .22, a7);
            float str7 = .55 + .9 * (vn1(q * 34. + 3.) - .5) * smoothstep(.5, .1, fs * 34.) + .8 * (vn1(q * 83.) - .5) * smoothstep(.5, .1, fs * 83.), band7 = exp(-d7 * d7) * step(.40, g7) * sat(str7);
            float dusk7 = smoothstep(69., 74., T); // (later it grows dark between them again)
            L.x += soft7 * (mix(.28, .13, dusk7) * w7 * (.7 + .5 * round_) + band7 * (mix(.38, .28, dusk7) + mix(1.6, 1.3, dusk7) * run7)); L.y += soft7 * smoothstep(60., 63., T) * band7 * band7 * run7 * run7 * mix(.7, .35, dusk7); } }
        float b1 = vn1(q * 5.3 + 3.) - .5, b2 = vn1(q * 13. + 8.) - .5, b3 = (vn1(q * 34. + 1.) - .5) * smoothstep(.5, .1, fs * 34.), b4 = (vn1(q * 83. + 6.) - .5) * smoothstep(.5, .1, fs * 83.), b5 = (vn1(q * 190.) - .5) * smoothstep(.5, .1, fs * 190.);
        float band = .5 + .85 * b1 + .95 * b2 + .62 * b3 + .42 * b4 + .22 * b5; beat = p * (1.15 + 2.1 * smoothstep(.22, .90, band) + 1.7 * smoothstep(.84, 1.12, band + .25 * b3)); { float fine4 = .5 + .45 * b1 + .95 * b2 + 1.15 * b3 + .7 * b4; beat = mix(beat, p * (.95 + 1.7 * smoothstep(.30, .72, fine4) + 1.9 * smoothstep(.62, .98, fine4)), smoothstep(57., 55., T)); } // (as it comes in, a bundle of thin rings)
        // Towards the far mouth it is full of blue light, ring on ring, with pale streaks; when the camera has just come in, a pale mist lies there.
        float m_ = smoothstep(3.3, 5.4, s) * smoothstep(63., 55.5, T); if (m_ > 0.) { float st1 = .5 + .60 * b1 + .62 * b2 + .62 * b3 + .50 * b4 + .30 * b5, lane = floor(q * 61. + 1.), a_ = fract(st.y / TAU * 3. + h11(lane) + T * mix(-.05, -.16, h11(lane + 7.)));
            float run_ = smoothstep(0., .05, a_) * smoothstep(.50, .08, a_); float fine_ = smoothstep(.50, .80, .5 + 1.1 * b4 + .8 * b5 + .35 * b3); L.x += m_ * mix(1., .66, smoothstep(55.5, 53.8, T)) * (.20 + .20 * smoothstep(5., 6.6, s) + .42 * smoothstep(.30, .90, st1) + (.22 + .85 * run_) * fine_ * smoothstep(.36, .66, st1)); L.y += m_ * 1.0 * fine_ * fine_ * smoothstep(.50, .74, st1) * run_ * run_;
            float mist = smoothstep(6.1, 7.6, s) * smoothstep(56.2, 53.2, T); L.x += .8 * mist * (.6 + .6 * st1); glow_ = mix(vec3(.03, .27, .50), vec3(.46, .68, .74), smoothstep(6.8, 7.8, s)) * mist * mist * (.55 + .7 * st1) * 1.15; }
        { float in2 = smoothstep(52.5, 53.2, T) * smoothstep(58.5, 55., T); glow_ += vec3(.0, .035, .085) * in2 * smoothstep(3.6, 5.6, s) * min(L.x, 1.6); // (the first seconds are more azure)
}
        // At its outline, where a ring turns over to the near side, its light runs together and pales. (The near side itself lies in front of everything: film_final.frag.)
        float back_ = smoothstep(-.05, .03, edge2.x), hem_ = smoothstep(.0, .06, abs(edge2.x)) * smoothstep(0., .016 * u.view.x, abs(edge2.x) / edgeWidth);
        float traveling = .5 + .5 * cos(st.y * 6. + q * 4. - T * 1.6);
        float current = smoothstep(53.,55.,T) * (1. - sat(p));
        L.x *= mix(1.,.41 + .77 * traveling,current);
        float wave = .5 + .5 * cos(14. * st.y + 2. * q - T * 2.1);
        L.y *= mix(1.,.38 + (.87 + 1.78 * wave * wave) * traveling * traveling,current);
        L *= (1. - back_) * hem_; beat *= (1. - back_) * mix(.4, 1., hem_);
        glow_ *= (1. - back_) * hem_;
        }
        dn = mix(dn, max(L.x, beat) + .25 * min(L.x, beat), lateIn); dn = mix(dn, max(dn, flashLit), flashed); pale = L.y * lateIn; glow_ *= lateIn; } }
    // The near wall, before the camera until it has come through: by the planet nothing of it is seen, from a planet's radius above it on a blue haze of rings, paler and
    // milkier towards the narrow part, the more so the closer the camera is. Where the skin turns over to the far side all its rings run together: a pale crest, at last peach.
    { float go_ = smoothstep(39.0, 39.35, T) * smoothstep(56.6, 54.4, T); if (go_ > 0.) { float k_ = own, close_ = smoothstep(49., 52.4, T), k2 = k_ + 2.2 * (spot.y + .04) * smoothstep(50., 51.2, T) * mix(1., .45, smoothstep(52.3, 52.7, T));
        float from_ = 5.05 - .55 * smoothstep(41., 46., T) + .55 * smoothstep(50.2, 51.9, T) + .35 * smoothstep(51.9, 52.3, T) - 1.40 * smoothstep(52.3, 52.78, T), soft_ = mix(.60, .20, smoothstep(50.6, 52.2, T)), up_ = smoothstep(from_ - soft_, from_ + soft_, k2), nk_ = smoothstep(from_ - .1, from_ + 1.4, k2), rim2 = smoothstep(50.8, 52.4, T) * exp(-(k2 - from_ - .15) * (k2 - from_ - .15) / .030); // (where the haze begins; at last its first ring is the brightest)
        float c1 = vn1(q * 5.7 + 11.) - .5, c2 = vn1(q * 14.3 + 2.) - .5, c3 = (vn1(q * 37. + 8.) - .5) * smoothstep(.5, .1, fs * 37.), c4 = (vn1(q * 92. + 3.) - .5) * smoothstep(.5, .1, fs * 92.), silk = .5 + .7 * c1 + .75 * c2 * mix(.5, 1., smoothstep(50.5, 52., T)) + (.6 * c3 + .45 * c4) * mix(.25, 1., max(smoothstep(50.5, 52., T), 1. - near));
        float line_ = smoothstep(.76, .96, vn1(q * 19. + 5.) ) * smoothstep(.5, .15, fs * 19.) * smoothstep(.25, .8, vn1(st.y * 1.9 + floor(q * 19. + 5.) * 4.7 - T * .4)), d_ = max(edge2.z, .16) * (1. - sqrt(max(1. - edge * edge, 0.)));
        float air_ = smoothstep(-.03, .11, edge2.x) * smoothstep(.04, .30, away) * go_ * mix(.45, 1., smoothstep(43., 46., T)) * smoothstep(53.0, 52.58, T); // (from then on: film_final.frag)
         float veil_ = air_ * rim2;  air_ *= up_; dn += air_ * p * (.9 + 2.3 * smoothstep(.25, .85, silk)) * smoothstep(50., 51.6, T); // (the beat runs over the near wall too)
         // (what is right before the lens is not seen)
         dn += air_ * mix(.42 + .75 * sat(silk) + 1.5 * line_, .25 + .45 * sat(silk) + 1.2 * line_, close_); glow_ += air_ * close_ * mix(vec3(.02, .10, .12), vec3(.27, .46, .36), nk_) * (.45 + 1.1 * sat(silk) + .5 * line_); glow_ += veil_ * mix(vec3(.95, .66, .50), vec3(.26, .50, .46), smoothstep(-.20, -.06, spot.y)) * (.5 + .9 * sat(silk)); dn += .8 * veil_;
        { float early_ = go_ * smoothstep(47., 44., T) * (1. - near) * smoothstep(waist() + .3, waist() - .3, s) * smoothstep(.0, 1.2, s); dn += early_ * (.16 + .62 * sat(silk) * sat(silk) + 1.1 * line_); } // (at first the whole bell is full of lines)
        // (the crest: the skin seen along itself, so its own rings show through it; it fades away towards the planet, and nothing is drawn where no ring is)
        float crest_ = go_ * smoothstep(53.1, 52.5, T) * smoothstep(mix(2.4, 3.9, smoothstep(43., 47., T)), 5.6, k_) * exp(-d_ / mix(.0035, .0060, close_)) * sat(mix(.15, .30, close_) + 1.25 * silk * silk + .9 * line_) * smoothstep(.04, .30, away); dn += crest_ * mix(2.6, 1.7, close_); glow_ += crest_ * mix(crest_ * vec3(.10, .45, .60), mix(vec3(.30, .72, .90), mix(vec3(.45, .82, .95), vec3(1.70, 1.10, .80), smoothstep(.25, .0, d_ * 40.) * smoothstep(53.4, 52.4, T)), smoothstep(5.0, 6.6, k_)), close_); } }
    // Two broad pale strands stand out on the far wall as the camera comes in: one turning over close above the planet, one round the narrow part.
    { float in5 = smoothstep(50.6, 51.6, T) * smoothstep(54.8, 53.8, T) * smoothstep(.02, -.06, edge2.x); if (in5 > 0.) {
        float at1 = 2.85 + .55 * smoothstep(51.8, 52.4, T) + .50 * smoothstep(52.5, 53.5, T), at2 = 3.95 + 1.5 * smoothstep(51.1, 52.35, T) - .75 * smoothstep(52.4, 53.7, T);
        float w1 = .050, x1 = (s - at1 - .03 * sin(st.y * 2. + 1.)) / w1, x2 = (s - at2 - .02 * sin(st.y * 2.)) / .045, ds = max(fwidth(s), 1e-5), fine5 = smoothstep(.5, .12, ds * 190.), thin5 = max(.012, 1.1 * ds), g1 = exp(-x1 * x1) * (.90 + .7 * (vn1(s * 160. + 3.) - .5) * fine5), g2 = exp(-x2 * x2) * (.80 + .9 * (vn1(s * 190. + 7.) - .5) * fine5) + .5 * .012 / thin5 * exp(-pow((s - at2 - .13) / thin5, 2.));
        g1 *= smoothstep(.06, -.14, spot.x) * smoothstep(51.4, 52.1, T); g2 *= smoothstep(.36, .05, spot.x) * (.35 + .65 * smoothstep(.10, -.10, spot.y));
        dn += in5 * (1.25 * g1 + .95 * g2); glow_ += in5 * (.50 * g1 + .38 * g2) * vec3(.62, .95, .90); } }
    // Before it goes in, on the far wall between the planet and the narrow part: a handful of bold pale rings that turn over close under the upper edge.
    { float thru = smoothstep(51.6, 53., T), bold = smoothstep(47.6, 49.6, T) * smoothstep(58.5, 53.6, T) * smoothstep(2.3 + 1.5 * thru, 3.3 + 1.7 * thru, own) * smoothstep(6.0 + 1.1 * thru, 5.0 + 1.1 * thru, own) * (1. - near) * (1. - .6 * sat(p)); if (bold > 0.) { // (and the very same rings stay, growing, while the camera passes the wall and for some seconds after: nothing is exchanged)
        float r1 = rings(q + .13, st.y + 1., fs, 4.6, T), r2 = rings(q + .47, st.y + 3., fs, 11., T), up6 = .45 + .75 * smoothstep(.06, -.16, spot.y);
        up6 = mix(up6, .75, thru); dn += bold * up6 * (1.9 * r1 + 1.1 * r2); glow_ += bold * up6 * mix(vec3(.34, .52, .50), vec3(.26, .50, .62), thru) * (r1 * r1 + .45 * r2 * r2); } }
    dn *= 1. - .42 * smoothstep(52.25, 52.9, T) * smoothstep(57.5, 55., T) * smoothstep(5.0, 2.8, s) * (1. - sat(1.6 * p)); // (once through the wall it is nearly black round the planet)
    // Below the narrow part the edge goes on as one unbroken soft line, weaker and weaker towards the planet: no row of ring ends.
    { float on5 = smoothstep(39.15, 39.5, T) * smoothstep(52.1, 50.9, T) * smoothstep(.8, 3.6, s) * (1. - smoothstep(waist() - 1.7, waist() - .5, s)); if (on5 > 0.) {
        float w5 = edge / max(fwidth(edge2.x), 1e-6) / u.view.x, d5 = max(edge2.z, .10) * (1. - sqrt(max(1. - edge * edge, 0.))), even = .75 + .5 * vn1(own * 2.3 + 4.), in5 = exp(-w5 / .0085);
        dn = mix(dn, min(dn, 1.5) * .55 + .35, .75 * on5 * in5 * (1. - sat(p))); dn += on5 * even * (1. + 1.1 * exp(-(s - waist() + 1.2) * (s - waist() + 1.2) / 1.2)) * (1.15 * exp(-w5 * w5 / 2.6e-5) * exp(-d5 / .004) + .75 * exp(-w5 / .0060) * exp(-d5 / .012)); } }
    // Between the planet and the narrow part, seen from beside: the lines lie softly in a full blue. Where the rings of the near wall crowd they do not add up to more than one of them.
    { float calm6 = smoothstep(44., 46.5, T) * smoothstep(52.4, 51.6, T) * smoothstep(1.6, 2.6, s) * (1. - .9 * sat(p)); dn = mix(dn, .17 + .84 * dn - .40 * max(dn - 1.5, 0.), .75 * calm6); }
    dn *= 1. - .70 * smoothstep(-.02, .08, edge2.x) * smoothstep(2.3, 1.5, ring) * smoothstep(1.0, 1.8, s) * smoothstep(45., 46.5, T) * smoothstep(52., 51., T) * (1. - sat(p)); // (close over the planet hardly anything of the near wall is seen)
    // On the near wall between the planet and the narrow part the same few broad soft arcs as further up: they leave the upper edge nearly level and bend down to the right.
    { float arcs6 = smoothstep(45., 47., T) * smoothstep(52.4, 51.6, T) * smoothstep(-.02, .08, edge2.x) * smoothstep(1.8, 2.4, ring) * smoothstep(waist() - .3, waist() - 1.1, s) * (1. - .8 * sat(p)) * smoothstep(.012, .034, .43 / (fr * u.view.x)); if (arcs6 > 0.) { // (where they crowd they are no single arcs any more)
        float x6 = q * 2.3 + .15, i6 = floor(x6), h6 = h11(i6 * 1.93 + 5.), g6 = h11(i6 * 3.31 + 2.), d6 = (fract(x6) - .5 - (h6 - .5) * .45) / 2.3, w6 = min(mix(.020, .045, g6), fr * u.view.x * mix(.0030, .0060, g6)), a6 = exp(-d6 * d6 / (w6 * w6)) * (.40 + .85 * h6) * (.55 + .75 * smoothstep(.15, .9, vn1(st.y * 1.3 + h6 * 30. - T * .3))) * (.8 + .4 * vn1(q * 60.));
        dn += arcs6 * 1.9 * a6; glow_ += arcs6 * a6 * a6 * vec3(.20, .44, .38); } }
    // Low on the left, where the tube goes down beside the planet: dark blue, and now and then a broad pale band that comes round its outline and lies down on the planet's edge.
    { float fo = max(fwidth(own), 1e-5), low6 = smoothstep(44., 45., T) * mix(1., .6, smoothstep(50., 50.8, T)) * smoothstep(51.9, 51., T) * smoothstep(3.4, 2.0, s) * smoothstep(.02, -.10, spot.x); if (low6 > 0.) {
        float w5 = edge / max(fwidth(edge2.x), 1e-6) / u.view.x, x6 = (own + T * .42) * .62, i6 = floor(x6), h6 = h11(i6 * 2.17 + 3.), d6 = fract(x6) - .5 - (h6 - .5) * .3, band6 = exp(-d6 * d6 / .0050) * mix(.14, 1., near) * (.75 + .5 * vn1(own * 31.)) , turn6 = exp(-edge / .22);
        dn *= 1. - .62 * low6 * (1. - sat(p)); dn += low6 * (1. - .7 * sat(p)) * (band6 * (.25 + 1.5 * turn6) + .30 * rings(own * .9 + T * .3, st.y, fo, 14., T) * (.3 + turn6)); glow_ += low6 * band6 * turn6 * vec3(.16, .34, .40); } }
    // The narrow part and the funnel beyond it, seen from beside the tube and through its opening: nothing but rings. Where the skin is seen along itself they crowd,
    // and that alone makes the bright edges, the rim of the opening and the two points where all of them meet.
    // Near the opening the rings vary more in intensity than in width.
    float narrow = smoothstep(waist() - 1.7, waist() - .5, s) * smoothstep(39.15, 39.5, T) * smoothstep(52.1, 50.9, T); if (narrow > 0.) {
        float crowd = min(1. / (edge + .05), mix(12., 5., smoothstep(50.2, 51.2, T))), k1 = vn1(q * 6.1 + 21.) - .5, k2 = vn1(q * 15.7 + 5.) - .5, k3 = (vn1(q * 43. + 9.) - .5) * smoothstep(.5, .1, fs * 43.), silk2 = sat(.5 + .8 * k1 + .8 * k2 * mix(1., .55, near) + .6 * k3 * (1. - near)), th_ = st.y, d3 = max(edge2.z, .10) * (1. - sqrt(max(1. - edge * edge, 0.)));
        float fine_ = 1.5 * rings(q, th_, fs, 5., T) + mix(1.2, .55, near) * rings(q + .31, th_ + 2., fs, 12., T) + .55 * (1. - near) * rings(q + .17, th_ + 4., fs, 27., T), way3 = edge / max(fwidth(edge2.x), 1e-6) / u.view.x, rim3 = exp(-d3 / .0024) * exp(-way3 * way3 / 3.2e-5) * mix(1., .35, smoothstep(50.2, 51.2, T)), far_ = smoothstep(waist() + .5, waist() + 1.6, s); float halo3 = exp(-way3 / .0060) * exp(-d3 / .010) * mix(1., .5, smoothstep(50.2, 51.2, T));
        float milk = smoothstep(44., 50.5, T) * smoothstep(52.6, 51.8, T), haze = milk * smoothstep(.06, -.06, edge2.x), light_ = mix(mix(.62, .85, milk * smoothstep(-.06, .06, edge2.x)), mix(.40, .78, milk), far_) * mix(.45 + .9 * silk2, 1.05 + .55 * silk2, haze) * (.66 + .075 * crowd) + fine_ * (1.10 + .06 * crowd) * mix(.9, .62, milk) + rim3 * (2.2 + 1.8 * silk2 + 1.2 * fine_) * mix(1., .55, far_) + halo3 * (.75 + .9 * silk2) + p * mix(1., 1.4, smoothstep(43., 44., T)) * mix(.9 + 2.6 * smoothstep(.25, .8, silk2), .35 + 1.3 * smoothstep(.45, .85, silk2) + 3.2 * fine_, smoothstep(waist() - .2, waist() + .5, s)) * (.75 + .10 * crowd);
        // The rim of the opening is only a thin line; the light is where the rings lie beside each other at the two sides: there it is one soft pale body, peach at its heart.
        float lip = smoothstep(.22, .70, away_.z), wx = s - waist(), kr = length(spot - u.knots.xy), kl = length(spot - u.knots.zw), knot = (.75 * exp(-kr * kr / .00022) + .45 * exp(-kr / .022) + .45 * exp(-kl * kl / .00016) + .25 * exp(-kl / .016)) * smoothstep(39.2, 39.6, T) * mix(.6, 1., smoothstep(43., 43.8, T)) * smoothstep(51.6, 50.6, T);
        light_ -= (rim3 * (2.2 + 1.8 * silk2 + 1.2 * fine_) * mix(1., .55, far_) * .62 + halo3 * (.75 + .9 * silk2) * .80) * lip; rim3 *= 1. - .75 * lip;
        light_ -= .65 * max(light_ - 2.0, 0.) * milk * (1. - sat(p)); // (no yellow arcs between the beats)
        light_ += knot * (1.5 + 1.0 * silk2 + .5 * fine_);
        float focus = exp(-wx * wx * 1.5);
        light_ += focus * (.24 + .65 * fine_) * (1. - sat(p)) * (1. - .65 * milk);
        // On the wall across from the viewer, round the narrow part, a few broad pale bands; they come down out of the funnel, run on through the rim's line and into the bright side.
        float wall = smoothstep(-.02, .06, edge2.x) * smoothstep(-1.7, -.9, wx) * smoothstep(2.6, 1.0, wx) * smoothstep(39.3, 40., T) * smoothstep(52., 51., T), wide6 = 0.; if (wall > 0.) {
            for (int k6 = 0; k6 < 2; k6++) { float many6 = k6 == 0 ? 3.4 : 7.6, x6 = q * many6 + .4 + float(k6) * 2.7, i6 = floor(x6), h6 = h11(i6 * 1.93 + 5. + float(k6) * 9.), g6 = h11(i6 * 3.31 + 2.), d6 = (fract(x6) - .5 - (h6 - .5) * .45) / many6;
                float w6 = min(mix(.021, .044, g6), fr * u.view.x * mix(.0025, .0057, g6 * g6)); wide6 += (k6 == 0 ? 1. : .6) * exp(-d6 * d6 / (w6 * w6)) * (.30 + 1.05 * h6 * h6); }
            wide6 *= wall * (.76 + .45 * silk2 + .49 * pow(.5 + .5 * cos(7. * th_ - 2. * T + q),3.)) * mix(1.35, .70, smoothstep(.1, .9, away_.z)) * (.75 + .6 * exp(-kr / .05)); }
        light_ += mix(2.2, 1.5, milk) * wide6; light_ += 1.25 * exp(-way3 / .0100) * exp(-d3 / .016) * (1. - lip) * smoothstep(.4, -.3, wx) * smoothstep(51.6, 50.4, T) * (.7 + .6 * silk2);
        light_ *= 1. - .62 * smoothstep(43.9, 43.1, T) * (1. - near) * smoothstep(waist() + .10, waist() + .5, s); rim3 *= 1. - .9 * smoothstep(43.9, 43.1, T) * (1. - near) * smoothstep(waist() + .10, waist() + .5, s); // (at first the funnel opens away from the viewer: only its outside is seen)
        dn = mix(dn, light_, narrow); glow_ = mix(glow_, vec3(.055, .125, .055) * haze * (.7 + .6 * silk2) * (1. - .4 * far_) + vec3(.16, .34, .30) * (.40 * fine_ * fine_ * (1. - .6 * milk) + rim3 * (.35 + .5 * silk2)) + wide6 * wide6 * vec3(.39, .43, .29) + wide6 * exp(-kr / .035) * vec3(.65, .50, .30) + knot * vec3(.37, .32, .20) * (.6 + .6 * silk2), narrow); pale *= 1. - narrow; }
    // Where it turns over to its other side it thins out to nothing within a few pixels: no hard edge anywhere.
    { float turn_ = abs(edge2.x) / max(fwidth(edge2.x), 1e-6), thin3 = smoothstep(0., mix(3., max(2.4, .0019 * u.view.x), narrow), turn_); dn *= thin3; glow_ *= thin3; pale *= thin3; }
    dn *= 1. + .18 * sat(p) * smoothstep(48.5, 50., T) * smoothstep(52., 51.5, T); // (the pulse is cream there, not cyan)
    // Whatever was added up above: at its outline the skin ends in nothing, never in a hard edge.
    { float rim_ = edge2.z * (1. - sqrt(max(1. - edge * edge, 0.))); float fade3 = mix(1., smoothstep(.0001, mix(.0030, .0058, smoothstep(waist() - .2, waist() + .5, s)) * (1. - .72 * exp(-(s - waist()) * (s - waist()) / .09)), rim_), (1. - in_) * (1. - narrow)); dn *= fade3; glow_ *= fade3; }
    if (u.g.x > 90.) { o = vec4(.8 * near, .8 * (1. - near), s / 8., 0.) * (.3 + .7 * step(.5, fract(s * 4.))); return; }
    // The planet hides only the far half of the tube. The near half passes in front of it, and a ring lit by the beat is the very same light on
    // the planet as beside it: it must run on across the planet's edge without a break. (Between the beats its faint skin is lost against the bright ground.)
    glow_ *= mix(ends * ends, 1., smoothstep(51.9, 52.6, T)) * (1. - .8 * smoothstep(49.5, 50.5, T) * smoothstep(52.6, 51.9, T) * smoothstep(waist() + .1, waist() + .6, s)); // (in the funnel no pale haze, only blue)
    float before = smoothstep(.0, .40, near), beat_ = sat(p * 1.15) * smoothstep(53.4, 52.6, T);
    o = vec4(vec3(.62, .82, 1.15) * pale + glow_, dn) * (u.g.x * ends * mix(1., before * mix(mix(.03, .40 * near, in_ * sat(p)), mix(1., .34, smoothstep(51.4, 51.9, T)), beat_), hid));
}
