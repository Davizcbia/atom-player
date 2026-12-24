#version 440
#extension GL_GOOGLE_include_directive : require
#include "film_noise.glsl"
// The easter egg's film part (Film.cpp): the corona, the planet, the moon.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
layout(binding = 1) uniform samplerCube cloud;
layout(binding = 2) uniform sampler2D ground;
layout(std140, binding = 0) uniform U {
    vec4 view;  // pixels per unit of the film (its width is 1), width, height, film time
    vec4 pl;    // planet: x, y, radius, on
    vec4 plE;   // its squash a, b; capH; contrast
    mat4 rot;   // how it has turned
    vec4 k0;    // terr, milky, dawn, day
    vec4 k1;    // haze, warm, sun's angle, cumul
    vec4 k2;    // night, rimW, rimIn, hot
    vec4 k3;    // haloB, haloW, wideG, dusk
    vec4 cor;   // corona: x, y, radius; -
    vec4 corP;  // corGain, corBlue, corLen, veil
    vec4 moon;  // x, y, rx, ry
    vec4 moonP; // turn, on, crescent brightness, moonB
    vec4 pat;   // the night cloud patch
    vec4 pat2;  // its turn, squash; patG; moonFill
    vec4 side[10];
    vec4 sideP[10]; // light x, y; gain; thicker by
    vec4 ball;  // the planet as a ball in space: its middle (its radius 1), the camera's length (the picture's width 1)
    vec4 sun;   // which way the sun is; the blue light far round the planet
    vec4 lit;   // how bright, how warm, how much air, how strongly the edge is lit from behind
} u;
#define N(n) int(u.rot[3][3] * float(n) + .5) // (1 times n: with a loop's length known beforehand the graphics driver writes every loop out, and then sits on this shader for half a minute)
#include "film_globe.glsl"
// What was measured from the recording, drawn as in the WebGL recreation (same numbers, same order).
float crater(vec2 p) { float s = 0., a = .6; for (int k = 0; k < N(4); k++) { vec2 i = floor(p), f = fract(p); float m = 9.; for (int x = -N(1); x <= N(1); x++) for (int y = -N(1); y <= N(1); y++) { vec2 g = vec2(x, y); vec2 r = g + h21(i + g + 3.) * vec2(.8, .3) + vec2(0, .6) * h21(i + g + 17.) - f; m = min(m, length(r) / (.35 + .5 * h21(i + g + 29.))); }
    s += a * (smoothstep(1., .8, m) * (m - .55) * 1.6); p = p * 2.1 + 5.; a *= .6; } return s; }
void main()
{
    float T = u.view.w;
    vec2 p = (uv * u.view.yz - 0.5 * u.view.yz) / u.view.x + vec2(0.5, 0.28125);
    vec3 c = vec3(0); float px = 1. / u.view.x;
    c += vec3(.0038 * smoothstep(.62, .30, p.x), .0072, .033) * smoothstep(52.3, 52.95, T) * smoothstep(83.4, 81.9, T); // inside the tube there is always a little light all round
    float corGain = u.corP.x, corBlue = u.corP.y, corLen = u.corP.z, veil = u.corP.w;
    float terr = u.k0.x, milky = u.k0.y, dawn = u.k0.z, day = u.k0.w, haze = u.k1.x, warm = u.k1.y, sunA = u.k1.z, cumul = u.k1.w;
    float night = u.k2.x, rimW = u.k2.y, rimIn = u.k2.z, hot = u.k2.w, haloB = u.k3.x, haloW = u.k3.y, wideG = u.k3.z, dusk = u.k3.w;
    float capH = u.plE.z, contrast = u.plE.w, plOn = u.pl.w; vec2 plE = u.plE.xy; vec4 pl = u.pl;
    vec2 pat2 = u.pat2.xy; float patG = u.pat2.z, moonFill = u.pat2.w; vec4 pat = u.pat; vec4 moon = u.moon; vec4 moonP = u.moonP; vec4 cor = u.cor;
    mat3 rot = mat3(u.rot);
    // the corona
    if (corGain > .001) { vec2 d = (p - cor.xy) * cor.z / max(moon.zw, vec2(1e-3)); float r = length(d), x = (r - cor.z) / cor.z; // (counted from the moon's own edge, which is not quite round)
        if (x > -.35) { vec2 cd = d / r; float tt = T * .22, len_ = corLen * mix(.70, .56, smoothstep(.55, .92, corLen)), xx = max(x, 0.), xs = min(xx, .30);
            // Soft uneven flames: fullest close to the edge, torn, leaning over a little to one side or the other, two or three of them longer.
            float lean = (vn3(vec3(cd * 1.7 + 11., tt)) - .5) * 1.1 * xs, cl_ = cos(lean), sl_ = sin(lean); vec2 c2 = vec2(cl_ * cd.x - sl_ * cd.y, sl_ * cd.x + cl_ * cd.y);
            float n1 = vn3(vec3(c2 * 1.9 + 2., tt)), n2 = vn3(vec3(c2 * 4.3 + 4., tt * 1.3 + xs * 1.1)), n3 = fbm3(vec3(c2 * 8.5 + 9., tt * 1.5 - xs * 1.6), N(4)), n4 = fbm3(vec3(c2 * 24. + 3., tt * 2. - xs * 2.4), N(3));
            float L = len_ * (.11 + .74 * pow(sat(n1 * .50 + n2 * .80 - .20), 2.) + .16 * n3), flame = exp(-pow(xx / L, 1.35)) * (.26 + 1.05 * smoothstep(.16, .74, n3 + .20 * (n4 - .47)));
            float base = exp(-xx / ((.022 + .060 * n2 * n2 + .030 * n3) * mix(.45, 1., smoothstep(.22, .50, corLen)))) * (.45 + 1.1 * n3 + .5 * n2), long_ = pow(vn3(vec3(c2 * 3.3 + 21., tt * .7)), 6.) * 4. * exp(-pow(xx / (.95 * len_), 1.6)) * smoothstep(.0, .10, xx);
            float rim_ = exp(-xx / .0085) * (.55 + 1.3 * vn3(vec3(cd * 30., tt))) * mix(1., .55, smoothstep(9.5, 11.5, T)), wide_ = exp(-xx / .42) * .030;
            float up = .74 - .40 * cd.y, eclipse = smoothstep(.0, 2., T) * smoothstep(10., 8., T) + .45 * smoothstep(-17.5, -16., T) * smoothstep(-12., -14., T), brown = eclipse * smoothstep(.34, .66, n2 + .3 * (n1 - .5)) * smoothstep(.40, .06, xx);
            vec3 near_ = mix(vec3(.88, .94, 1.08), vec3(.46, .68, 1.12), sat(corBlue * 1.1)), far_ = mix(vec3(.26, .42, .74), vec3(.09, .28, .82), sat(corBlue * 1.4)), tone = mix(near_, far_, smoothstep(.02, .30, xx + .10 * (n1 - .5))); tone = mix(tone, vec3(1.02, .62, .40), .75 * brown);
            c += corGain * (tone * (flame * .95 + long_ * .26) * up + near_ * (base * 1.05 * (.82 - .22 * cd.y) + rim_ * 1.7) + vec3(.10, .24, .62) * wide_);
        } }
    // the planet: a ball in space (film_globe.glsl)
    if (plOn > 0.) { vec3 ray = normalize(vec3(p - vec2(.5, .28125), u.ball.w)); vec4 g = globe(ray, u.ball.xyz, rot, u.sun.xyz, T, u.lit.x, u.lit.y, u.lit.z, night, u.lit.w, u.sun.w, u.plE.y, vec4(u.k2.yzw, u.k3.x), T < 0. ? 0. : u.k3.y, T < 0. ? 0. : u.k3.z, T < 0. ? 0. : u.k3.w);
        c = c * (1. - g.a * plOn) + g.rgb * plOn;
        // The halo crosses the limb from the upper left. Its depth
        // is the impact distance of the view ray on a unit sphere.
        float grazing = smoothstep(44.,46.,T)*smoothstep(51.,49.8,T);
        if (grazing > 0.) {
            float phase = mod(T+.12-39.555,.8955)-.12;
            float along = dot(ray,u.ball.xyz);
            float limb = sqrt(max(0.,dot(u.ball.xyz,u.ball.xyz)-along*along))-1.;
            vec3 side = normalize(ray*along-u.ball.xyz);
            float sweep = phase-.029*side.x;
            float width = .016+.08*smoothstep(-.04,.045,sweep);
            float x = (limb+.023+.37*sweep)/width;
            float w = smoothstep(-.056,-.019,sweep)*smoothstep(.103,.027,sweep)*smoothstep(.06,-.42,side.y);
            c += .5*vec3(.18,1.45,1.07)*exp(-x*x)*w*grazing*(.79+.21*cos(10.*x));
        }
        // inside the tube each beat first runs round the planet as one thin bright ring
        float in3 = smoothstep(57.5, 60., T) * (1. - smoothstep(80.5, 82., T)); if (in3 > 0.) { float t3 = mod(T + .06 - 39.555, .8955) - .06, k3 = in3 * smoothstep(-.050, -.020, t3) * (1. - smoothstep(.030, .085, t3)), b3 = dot(ray, u.ball.xyz);
            k3 *= smoothstep(.16, -.10, dot(normalize(ray * dot(u.ball.xyz, u.ball.xyz) / max(b3, .01) - u.ball.xyz), vec3(0., 1., 0.))); // (lower down the tube itself carries it on)
            if (k3 > 0. && b3 > 0.) { float x3 = sqrt(max(dot(u.ball.xyz, u.ball.xyz) - b3 * b3, 0.)) - 1. - .05 * smoothstep(-.03, .08, t3), w3 = x3 < .012 ? .010 : .018 + .02 * smoothstep(-.02, .06, t3); c += k3 * (vec3(.16, .95, 1.45) * exp(-pow((x3 - .012) / w3, 2.)) + vec3(.55, .65, .35) * exp(-pow((x3 - .012) / .006, 2.))); } } }
    // before the recording, -38 to -19 s (YouTube): small stars, and a few rocks drifting past
    if (T < -18. && T > -39.) { float on = smoothstep(-38., -35., T) * (1. - smoothstep(-23., -19., T)); vec2 sp = (p + vec2(.0022, -.0010) * T) * 30., id = floor(sp), f = fract(sp); float h = h21(id + 7.);
        if (h > .86) { vec2 at = vec2(h21(id + 21.), h21(id + 43.)) * .7 + .15; float w = mix(.018, .040, h21(id + 63.)), dd = length(f - at), ww = max(w, 30. * px * .7); c += on * (1. - (plOn > 0. ? smoothstep(1.02, .99, length((p - pl.xy) / pl.z)) : 0.)) * vec3(.45, .58, .85) * exp(-dd * dd / (ww * ww)) * w * w / (ww * ww) * (.12 + 3.2 * pow(h21(id + 87.), 5.)); }
        for (int i = 0; i < 6; i++) { float fi = float(i), a = h11(fi * 3.7 + 1.), b2 = h11(fi * 5.3 + 2.), z = mix(.0025, .0075, b2 * b2); vec2 at = vec2(.62 + .36 * a + (T + 30.) * .012 * (.5 + b2), .10 + .30 * h11(fi * 7.1 + 3.) + (T + 30.) * .004); vec2 v = p - at; if (dot(v, v) > z * z * 2.6) continue; float an = atan(v.y, v.x) + T * (.3 + a);
            vec2 rq = v / z; float bump = fbm2(rq * 1.7 + fi * 7. + T * .02, N(4)), rr = z * (.62 + .40 * vn1(an * 1.3 + fi * 9.) + .30 * bump); float on2 = smoothstep(-34.5, -32., T) * (1. - smoothstep(-27., -24., T)); float b2_ = fbm2(rq * 1.7 + fi * 7. + T * .02 + .16, N(4)), nz_ = sqrt(max(0., 1. - dot(rq, rq) * 1.1)); c = mix(c, mix(vec3(.004, .014, .042), vec3(.52, .60, .74), smoothstep(-.10, .85, dot(normalize(vec3(rq, nz_)), vec3(-.62, .55, .20)) + 2.6 * (bump - b2_))) * (.7 + .7 * bump), on2 * smoothstep(px, -px, length(v) - rr)); } }
    // the moon
    if (moonP.y > 0.) { vec2 d = p - moon.xy; float cs = cos(moonP.x), sn = sin(moonP.x); d = vec2(cs * d.x + sn * d.y, -sn * d.x + cs * d.y); vec2 q = d / moon.zw; float r = length(q), e = px / moon.z * 1.5;
        float m = smoothstep(e, -e, r - 1.) * moonP.y; // The foreground disk never receives the background's limb mask.
        // The haze that lies before the moon is the sky's own, so its dark side melts into the sky. It is counted from a rounded-off edge of
        // the planet: nothing of the edge itself may show on the moon. The blue air close to the planet is behind the moon.
        vec3 under = vec3(0.);
        if (T > 9.) { vec2 pc = u.ball.xy / u.ball.z * u.ball.w + vec2(.5, .28125); float pr = u.ball.w / sqrt(max(u.ball.z * u.ball.z - 1., 1e-3)), xw = length(p - pc) - pr; xw = .5 * (xw + sqrt(xw * xw + .0040)) / .55;
            float horns = smoothstep(.02, .42, q.x * q.x) * smoothstep(9.5, 12.5, T); // while it covers the middle, light from both horns spills over its flanks
            vec3 far_ = openingFar(xw, T), near_ = openingAir(xw, T) - far_; under = (far_ * .93 + near_ * mix(.16, .96, horns) * smoothstep(18.2, 14.6, T)) * u.sun.w * smoothstep(10.1, 12.8, T); }
        if (T < 0.) { float down = (p.y - moon.y) / moon.w; under = vec3(.0014, .0062, .0230) * smoothstep(-20., -17., T) * (.35 + .65 * smoothstep(-.7, 1., down)) * (.75 + .5 * vn2(q * 2.3 + T * .05)) * (1. - .55 * smoothstep(-5., 0., T));
            float dp = max(length(p - pl.xy) / pl.z - 1., 0.); under += plOn * u.k3.x * (vec3(.010, .080, .36) * exp(-dp / .55) * .75 + vec3(.004, .024, .085) * exp(-dp / 1.9) * 1.6) * step(T, -17.); } // a thin haze lies in front of it; the planet's own bright edge does not
        float nz = sqrt(max(0., 1. - r * r)); vec3 n = vec3(q, nz);
        float cr = 0.; if (moonP.z > 0. && T > 0.) cr = crater(vec2(atan(n.x, nz + .15) * 7., asin(clamp(n.y, -1., 1.)) * 9.) + 3.) + .5 * (fbm2(q * 26., N(5)) - .5);
        float lam = dot(n, vec3(.0, sqrt(1. - moonP.w * moonP.w), -moonP.w)) + cr * (T < 0. ? .012 : .05) * smoothstep(0., .5, r);
        float li = smoothstep(.0, .16, lam) * .8; li *= smoothstep(T < 0. ? u.pat.x : .74 + .15 * smoothstep(26., 37., T), .99, q.y) * (.30 + 1.3 * (fbm2(q * vec2(11., 16.) + 3., N(5))));
        if (T > 15.) { // a thin crescent, mottled: bright highlands, dark plains drawn out along its edge
            float an = atan(q.x, q.y), dep = 1. - r, tx = fbm2(vec2(an * 40. + 2. + 2. * vn1(dep * 70.), dep * 105. + 2.5 * vn1(an * 16.)), N(5)) - .47, bl = fbm2(vec2(an * 9. + 7., dep * 34.), N(4)) - .47;
            float mid_ = smoothstep(.70, .04, abs(an + .10)), reach2 = mix(.105, .050, smoothstep(20., 33., T)) * (.10 + .90 * mid_ * mid_) * (1. + 1.9 * bl) + .0015;
            float fade_ = exp(-pow(max(dep, 0.) / reach2, 1.15) * 2.1), torn = smoothstep(-.26 + .30 * (1. - fade_), .34 + .34 * (1. - fade_), .8 * tx + .45 * bl + .45 * (fbm2(vec2(an * 95., dep * 230.), N(4)) - .47)); // whole along the rim, torn into wisps further in
            li = fade_ * (.32 + 1.28 * torn) * smoothstep(.72, .22, abs(an + .06)) * 1.05; }
        if (T < 0. && moonP.z > 0.) { // a broad crescent, lit from behind: craters along the line where day ends, pale plains and grey seas on it
            vec3 g1 = vec3(n.x * cos(.5) + n.z * sin(.5), n.y, n.z * cos(.5) - n.x * sin(.5)), Lm = vec3(.0, .60, -.80); float foot = 2. * px / moon.z / max(sqrt(nz), .16);
            vec2 at0 = vec2(atan(g1.x, g1.z + .25) * 8., asin(clamp(g1.y, -1., 1.)) * 10.) + 3.; float h0 = crater(at0) + .9 * fbm3(g1 * 9., N(5)), h1 = crater(at0 + vec2(.0, .16)) + .9 * fbm3(g1 * 9. + vec3(0., .15, 0.), N(5));
            float seas = smoothstep(.36, .62, fbm3(g1 * 2.7 + 4., N(4))), sl = dot(n, Lm), face_ = sat(sl / .60), l_ = sat(sl * 1.9 + .42 * (h0 - h1) * (1. - .6 * face_) + .06 * (h0 - .6));
            li = pow(l_, .72) * (.62 + .42 * seas + .34 * (h0 - .55)) * smoothstep(-.06, .05, sl); }
        vec3 ms = vec3(.0014, .0030, .0056) * mix(.30, 1., smoothstep(8., 11., abs(T))) * smoothstep(14.5, 12., T) * mix(moonFill, 1., smoothstep(-5., 0., T) * step(T, 0.)) + under + moonP.z * li * (T < 0. ? vec3(.40, .52, .84) : mix(vec3(.12, .34, .86), vec3(.64, .66, .98), smoothstep(20., 28., T)));
        if (T > 17.) { float tb = fbm2(q * 7. + 2., N(5)), t2 = fbm2(q * vec2(24., 34.), N(4)); // its dim side shows a little ground in the recording
            ms += vec3(.007, .013, .021) * smoothstep(.60, .97, q.y) * smoothstep(.75, .30, abs(q.x)) * smoothstep(.36, .66, tb * .6 + t2 * .4) * smoothstep(17., 20., T) * (.34 - .26 * smoothstep(27., 37., T)); }
        if (T > 16. && T < 28.) {
            float bounce = smoothstep(16.,18.,T)*smoothstep(28.,21.,T);
            float limb = smoothstep(.73,.97,q.y)*exp(-12.*abs(1.-r));
            ms += bounce*limb*vec3(.13,.25,.54)*(.08+.74*li);
            float g3 = fbm2(q * vec2(9., 15.) + 5., N(5)), g4 = fbm2(q * vec2(34., 60.) + 9., N(4)), soft8 = smoothstep(.40, 1.02, q.y) * exp(-q.x * q.x * 2.2); ms += smoothstep(15.5, 17.2, T) * smoothstep(27., 19.5, T) * vec3(.075, .175, .40) * pow(soft8, 3.6) * 1.5 * (.70 + .75 * (g3 - .47) + .70 * (g4 - .47) + .5 * (fbm2(q * vec2(80., 150.) + 3., N(3)) - .47));
        }
        float rim = exp(-abs(r - 1.) * moon.z / .0014) * smoothstep(T < 0. ? u.pat.x + .02 : .76 + .15 * smoothstep(26., 37., T), .995, q.y); ms += moonP.z * rim * vec3(.7, .75, 1.) * (T > 15. ? .5 * li : .22 * li);
        // Earthshine scatters in front of the lower hemisphere. It must
        // not carry a projected image of Earth's limb onto the moon.
        float earthshine = smoothstep(14.5,17.8,T) * (1. - smoothstep(21.,25.,T));
        ms += earthshine * vec3(.044,.121,.31) * smoothstep(.66,1.,q.y) * (.54 + .46 * li);
        c = mix(c, ms, m); }
    // The copies of the moon on both sides, behind it: a thin bright line on the outer side, fine as a hair towards its ends, and blue light that lies along its inside.
    { float behind = smoothstep(.985, 1.01, length((p - moon.xy) / max(moon.zw, vec2(1e-3))));
      for (int i = 0; i < 10; i++) { float g = u.sideP[i].z * behind * smoothstep(.05, .34, (abs(u.side[i].x - moon.x) + u.side[i].z - moon.z) / max(moon.z, 1e-3)); if (g <= 0.) continue; vec2 q = (p - u.side[i].xy) / u.side[i].z; float r = length(q); if (r > 1.9) continue; float e = px / u.side[i].z;
        vec2 ld = normalize(u.sideP[i].xy); float a = dot(q / max(r, 1e-4), ld), ha = smoothstep(-4., 0., T), full_ = smoothstep(mix(.02, .30, ha), mix(.95, 1., ha), a), w = mix(.030, .024, ha) * pow(full_, 1.3) + 1.2 * e, in_ = max(1. - r, 0.);
        float line_ = smoothstep(1. + e, 1. - e, r) * exp(-in_ / w) * smoothstep(0., .22, full_), glow_ = (r < 1. ? exp(-in_ / .085) : exp(-(r - 1.) / .055)) * full_ * full_;
        c += g * (line_ * mix(vec3(.62, .84, 1.25), vec3(1.22, 1.24, 1.32), full_) * mix(1.9, 1.5, ha) + glow_ * mix(vec3(.035, .150, .50) * 1.15, vec3(.07, .11, .24) * .5, ha)); } }
    float mist = smoothstep(11.,14.2,T) * (1. - smoothstep(15.9,18.15,T));
    vec2 e = (p-vec2(.493,.382))/vec2(.254,.165);
    c += mist * vec3(.024,.066,.150) * exp(-1.25 * dot(e,e));
    o = vec4(c, 0); // (the fourth: how much of the tube's light, film_ramp.glsl)
}
