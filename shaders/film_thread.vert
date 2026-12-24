#version 440
#extension GL_GOOGLE_include_directive : require
// One thread of light on the tube: a ribbon of a few pixels, always turned to the viewer. Where the tube is seen edge-on they crowd:
// that is all the outline it has.
#include "film_hoop.glsl"
layout(location = 0) out vec2 across; // -1 .. 1 over its width; 0 .. 1 along it
layout(location = 1) out vec4 light;  // its light; w: how sharp
layout(location = 2) out vec2 spot;  // on the film, about its middle
layout(location = 3) out float front; // 1 on the viewer's side of the tube
const int N = 96; // steps along a thread
void main()
{
    float id = float(gl_InstanceIndex), set = floor(id / 5.), one = id - set * 5. - 2.; // five hairs keep together as one stroke
    float h0 = h11(set + .5), h1 = h11(set * 1.7 + 3.1), h2 = h11(set * 2.3 + 7.7), h3 = h11(id * 3.1 + 1.9), h4 = h11(id * 4.7 + 5.3), h5 = h11(set * 5.9 + 9.1), h6 = h11(set * 6.7 + 2.3), h7 = h11(id * 7.3 + 4.1);
    if (h0 < .20) { h1 = h11(id * 1.7 + 3.1); h2 = h11(id * 2.3 + 7.7); h5 = h11(id * 5.9 + 9.1); one = 0.; } // (the wide soft bands go alone)
    float T = u.view.w, in_ = u.beat.w;
    // three kinds: wide soft bands, long thin threads, short bright dashes
    float kind = h0 < .20 ? 0. : h0 < .62 ? 1. : 2.;
    float life = h1 * 9. + T * mix(.10, .34, h5) * (1. + 1.2 * in_), s0 = unskin(fract(life / 9.) * 9. - .5 + one * mix(.012, .040, h6)); // they creep outwards; faded in and out at the ends
    float seed = floor(life / 9.) * 13. + (kind == 0. ? id : set); float turn = h11(seed * 1.3) * TAU + T * mix(-.10, -.34, kind == 0. ? h3 : h6) * (kind == 2. ? 1.8 : 1.);
    float len = kind == 0. ? mix(3., 6.28, h2) : kind == 1. ? mix(1.2, 4.6, h2 * h2) : mix(.16, .80, h2 * h2); turn += (h7 - .5) * len * (kind == 0. ? 0. : .45); len *= kind == 0. ? 1. : mix(.55, 1., h4);
    // Inside the tunnel the camera sees short flashes sliding past.
    float passing = smoothstep(51.7,53.7,T)*smoothstep(62.,58.,T);
    len *= 1.-passing*(kind==0. ? .44 : kind == 1. ? .30 : .60);
    int k = gl_VertexIndex / 2; float sd = (gl_VertexIndex & 1) == 0 ? -1. : 1.; float f = float(k) / float(N);
    float th = turn + (f - .5) * len, tilt = (h4 - .5) * .10, s = s0 + tilt * sin(th + h2 * 6.) + .03 * sin(th * 2. + h3 * 9.);
    float e = len / float(N) * .5;
    vec3 P = onTube(laid(s, th), th), A = onTube(laid(s0 + tilt * sin(th - e + h2 * 6.) + .03 * sin((th - e) * 2. + h3 * 9.), th - e), th - e), B = onTube(laid(s0 + tilt * sin(th + e + h2 * 6.) + .03 * sin((th + e) * 2. + h3 * 9.), th + e), th + e); float L0 = heightAt(s), squeeze = clamp(1. + 10. * (raise(L0 + .05) - raise(L0 - .05)) * bow(faces(s, th).x), .12, 1.); s = laid(s, th); // (squeeze: how close together the rings lie here)
    float out_ = 1. - in_; vec3 Q = onTube(s < 7.9 ? s + .06 : min(s, 8.) - .06, th), nn = cross(B - A, Q - P); float facing = -dot(nn, P) / max(length(nn) * length(P), 1e-9), edge = abs(facing), tp = mix(tip(s, P) * mix(kind == 0. ? .8 : .38, 1., smoothstep(.04, .45, openness(s, P))), 1., in_);
    vec4 c = toClip(P), ca = toClip(A), cb = toClip(B);
    vec2 dir = (cb.xy * ca.w - ca.xy * cb.w) * u.view.yz; dir = length(dir) > 1e-9 ? normalize(dir) : vec2(1, 0); if (ca.w * cb.w < 0.) dir = -dir;
    // width in parts of the picture's width: nearer is wider, never thinner than a pixel (then dimmer instead)
    float w = kind == 0. ? mix(.0035, .013, h4 * h4) : kind == 1. ? mix(.0006, .0034, pow(h4, 5.)) : mix(.0005, .0016, h4 * h4); vec3 m0, a0, b0; float r0; hoop(s, m0, a0, b0, r0); w *= clamp(max(m0.z, .3) / max(P.z, .05), .55, 2.6) * mix(1., 1.5, in_); float calm = smoothstep(64., 71., T); w *= 1. + calm * (kind == 2. ? 1.5 : kind == 1. ? .4 : 0.); // (later on few and far between, with soft gleams)
    // near the outline they too thin out, the wide ones earlier, so that none of their width stands out over it
    float hw = kind == 0. ? w * 1.7 : .002, soft = smoothstep(.75 * hw, 2.2 * hw + .005 * mix(1., .4, exp(-pow((s - waist()) / .75, 2.))), inside(edge, r0, P.z));
    // where the circle turns away sharply the ribbon may not be wider than the bend
    vec2 pa = ca.xy / ca.w * u.view.yz * .5, pb = cb.xy / cb.w * u.view.yz * .5, pc = c.xy / c.w * u.view.yz * .5; float l0 = length(pc - pa), l1 = length(pb - pc), turn2 = acos(clamp(dot(pc - pa, pb - pc) / max(l0 * l1, 1e-6), -1., 1.)), bend = (l0 + l1) * .5 / max(turn2, 1e-3);
    if (kind == 0.) w = mix(w, min(w * (.05 + .95 * smoothstep(.02, .45, edge)), .45 * inside(edge, r0, P.z) + .0006), out_);
    else w = mix(w, min(w, .30 * inside(edge, r0, P.z) + .0004), out_);
    float px = w * u.view.x; px = min(px, max(bend * mix(.30, .10, out_), .5)); float wide = max(px, max(.75, u.view.x * .0008 * (1. - in_))); float keep = (kind == 1. ? 1. / (1. + 1.5 * h4 * h4 * h4 * h4 * h4) : 1.) * px / wide * smoothstep(.0, 1.5, length(pb - pa) * float(N) / wide * .25);
    vec2 off = vec2(-dir.y, dir.x) * sd * (kind == 0. ? 1.7 : 2.6) * wide * 2. / u.view.yz;
    gl_Position = c + vec4(off * c.w, 0., 0.);
    float grown = 1. - smoothstep(u.g.z - .25, u.g.z, s), ends = smoothstep(-.45, .25, s0) * (1. - smoothstep(u.beat.y, u.beat.y + 1.4, s)) * (1. - smoothstep(7.45, 7.95, s)); // (past the last circle they would all lie on top of each other)
    float on = clamp((u.g.w * mix(.62, .34, out_) * 3000. - id) / 40., 0., 1.) * mix(1., 1.9, out_) * grown * ends * keep * tp * mix(max(low(s), mix(.62, 1.0 * smoothstep(.4, 1.6, s), out_)), 1., sat(pulseAt(s))) * mix(1., (kind == 0. ? 1.7 * smoothstep(2.6, 5., s) : 1.25) * soft, out_);
    // they come in bunches along the tube
    float bunch = h11(floor(s0 * 5. + h1 * .8) + 31.) * .6 + h11(floor(s0 * 17. + 3.) + 7.) * .6; bunch = .35 + 1.3 * bunch * bunch;
    float bright = kind == 0. ? (mix(.015, .0, out_) + .30 * pow(h3, 3.5)) * mix(1., .35, smoothstep(57., 63., T)) * (1. - .85 * smoothstep(43.2, 44.6, T) * smoothstep(52., 50.5, T)) : kind == 1. ? mix(.02, .0, out_) + mix(1.05, 1.7, smoothstep(57., 63., T)) * pow(h3, 7.) : .05 + mix(1.0, 1.7, max(out_, smoothstep(57., 63., T))) * pow(h3, 4.);
    float neck = 1. + mix(1.1 * exp(-pow((s - 4.6) / 1.1, 2.)), mix(1.7, .5, smoothstep(43., 44.4, T)) * exp(-pow((s - waist() + .06) / .9, 2.)), out_) * (1. - in_); // it gathers light at the waist
    // now and then a whole bundle lights up, seen from inside
    float n_ = (T - 39.555) / .44775, age = fract(n_) * .44775, sp = mix(4.6, 7.2, h11(floor(n_) * 1.7 + .3)); bright += in_ * smoothstep(58., 62., T) * .85 * step(.45, h11(floor(n_) * 2.9 + 1.)) * smoothstep(0., .04, age) * exp(-age * 6.) * exp(-pow((s - sp) / .16, 2.)) * (kind == 0. ? .5 : .3 + h3);
    // how much light (film_ramp.glsl gives it its colour), and a little of their own: single ones are pale
    float p = pulseAt(s), lit = (mix(1.25, 1.9, in_) * bright * neck * bunch + mix(1.6, 2.4, in_) * p * mix(1., mix(.08, .75, smoothstep(3.6, 4.8, s)), out_) * (kind == 0. ? .22 : .55) * (.15 + 1. * h3 * h3)) * u.g.x * on;
    lit *= mix(1.,kind==0. ? .37 : 1.8 + 2.2 * smoothstep(4.7, 5.8, s),passing);
    lit *= 1. - .93 * smoothstep(50.4, 53., T); // (then the skin carries the lines itself)
    lit *= 1. - .75 * smoothstep(waist() - 1.7, waist() - .5, s) * smoothstep(39.15, 39.5, T) * smoothstep(52.1, 50.9, T); // (there the skin carries the rings itself)
    lit *= mix(1., smoothstep(3.7, 4.9, skin(s)), nearSide(facing) * smoothstep(43.6, 45.4, T)); // (nothing of the near wall is seen by the planet)
    lit *= 1. - .75 * smoothstep(3.4, 2.0, s) * smoothstep(44., 45., T) * smoothstep(51.9, 51., T); // (few by the planet, seen from beside it)
    lit *= 1. + calm * (kind == 2. ? .8 - 1.45 * sat(p) : kind == 1. ? .15 - .5 * sat(p) : -.5);
    { float dash = kind == 2. ? smoothstep(44., 47., T) * smoothstep(53., 52., T) * smoothstep(1.8, 2.6, s) * smoothstep(waist() - 1.2, waist() - 2.4, s) : 0.; lit *= 1. + 1.3 * dash; lit *= mix(1., squeeze, smoothstep(43., 44.5, T)); } // (many short pale strokes on the blue there)
    light = vec4(lit, kind == 0. ? 0. : .42 * smoothstep(.5, 2.2, lit) * in_, sat(p * 1.15) * (1. - in_), kind == 0. ? 0. : 1.); // (z: lit by the beat)
    across = vec2(sd, f); spot = P.xy / max(P.z, .02) * u.ball.w; front = nearSide(facing);
}
