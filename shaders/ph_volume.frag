#version 440
#extension GL_GOOGLE_include_directive : require
// The second easter egg: a nebula as a real cloud (tools/nebula/cloud). A ray walks through the block of cells that says how far the cloud's skin is and how much of either
// light gets there through it; its finest billows are worked out here and drift slowly.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
#include "ph_pose.glsl"
layout(std140, binding = 2) uniform C { vec4 at; vec4 how; vec4 lo; vec4 hi; vec4 much; vec4 cool; vec4 warm; vec4 from; vec4 map; vec4 all0; vec4 all1; vec4 part; } s;
// from: where the camera stood that measured it, how wide the picture is to its height | map: how high that is in its own points | all0, all1: the room it really fills | part: -, how fast we fly (its lengths a second), how much of the other time's light
// at: where (camera's axes), size | how: how much, how much larger than it was made, -, which | lo, hi: its corners; lo.w: a cell's size, hi.w: a pixel's size at a distance of 1 | much: how deep the fine billows cut, how soft its skin, how bright, how much it glows round about | cool, warm: towards the lamps
layout(binding = 3) uniform sampler3D block; // how far from the skin (.5: on it), cool light, warm light, how frayed
layout(binding = 5) uniform sampler2D scan;  // its measured front: how high, how much of the cool light, how much it covers, how much of the warm light (Phoenix::readScans)
layout(binding = 6) uniform sampler2D lamps; // where both lights come through it
layout(binding = 4) uniform sampler3D puffs; // Phoenix::pictures: billows of three sizes, and smooth noise
const float BAND = .10;
// One pair of lights for all six nebulas and from their first second to their last, after the camera whose colours are right (Nov1y-Ks0io, measured with tools/phoenixfit/fit113/neb.py: cool .06 .42 1, warm 1 .30 .36). Never after the phone's recording: its white balance wanders.
// Set again on 2026-12-31 after the same camera, now that the clouds let light through: what is bright there is a full blue (71 152 231) and a full orange (210 125 105), never chalk.
vec3 coolOf(float x) { float y = min(x, 1.), more = smoothstep(.85, 2.4, x); return mix(vec3(.016 * y * y + .040 * y * y * y, .385 * y * (.72 + .28 * y), .86 * y), vec3(.24, .61, 1.12), more); }
vec3 warmOf(float x) { float y = min(x, 1.), more = smoothstep(1.0, 2.5, x); return mix(vec3(.90 * y, .255 * y * (.86 + .14 * y), .062 * y * (.80 + .20 * y)), vec3(1.00, .46, .26), more); }
vec2 spot(vec3 p) { p = s.from.xyz + (p - s.from.xyz) * (s.from.z / max(s.from.z - p.z, .02)); return vec2(.5 + p.x / s.from.w, .5 - p.y); } // which point of the measured front lies on this way
layout(binding = 7) uniform sampler2D deep; // above: how far before the middle each place of the front really stands, how steep it is there, how much of it there is, how far to the side there is nothing
// The nebula stands in space as deep as it is (tools/nebula/cloud/deep.py): its parts are passed one after the other, and nothing else has to be done for that. The block of cells and the front know its form without
// that depth, so a place in space is first brought back to where it lies in them. large: how large it was made there (what stands farther back is larger than it was seen).
// run: how long in space a step of 1 in its form is on this way, at least | empty: how far we can go at once
vec3 own(vec3 p, vec3 rd, out float large, out float run, out float there, out float empty)
{
    float back = max(s.from.z - p.z, .02), k = s.from.z / back; vec2 X = s.from.xy + (p.xy - s.from.xy) * k, q = clamp(vec2(.5 + X.x / s.from.w, .5 - X.y), 0., 1.); vec4 d = textureLod(deep, q, 0.);
    large = max(1. - d.x / s.from.z, .1); there = d.z; float side = length(k * (rd.xy + (p.xy - s.from.xy) * rd.z / back)), in_ = abs(rd.z) / large + sqrt(max(1. / (d.y * d.y) - 1., 0.)) * side; run = 1. / sqrt(side * side + in_ * in_); empty = .7 * d.w / max(side, .02); float w = (p.z - d.x) / large;
    return vec3(s.from.xy + (X - s.from.xy) * (s.from.z - clamp(w, s.lo.z - .1, s.hi.z + .1)) / s.from.z, w);
}
vec4 cellAt(vec3 p) { return textureLod(block, (p - s.lo.xyz) / (s.hi.xyz - s.lo.xyz), 0.); }
layout(binding = 8) uniform sampler3D billows; // the heads of a cloud: how far out, which way they slope (Phoenix.cpp, billowed)
layout(binding = 9) uniform sampler2D plumes; // the strands of the fifth one, after the drawing of the same bird: how far out, which way they slope, how much of them
// How far the cloud bulges out here (about 0 .. 1), and its slope: two looks, large heads with small ones on them. They drift and roll slowly.
float heads(vec3 p, float pixel, float close, out vec3 slope)
{
    float T = u.a.w; vec3 b = p + (textureLod(puffs, p * 1.9 + T * .004, 0.).a - .5) * vec3(.034, .026, .030); float l = max(log2(max(pixel * 128., 1e-4)), -4.);
    vec4 a = textureLod(billows, b * 1.7 - vec3(.002, .006, .003) * T, max(l + .8, 0.)), c = textureLod(billows, b.zxy * 5.3 + .37 + vec3(.010, -.004, .008) * T, max(l + 2.4, 0.)); float m = mix(.28, .40, close);
    slope = (a.gba - .5) * 24. * 1.7 * (1. - m) + (c.bag - .5) * 24. * 5.3 * m * .55; return a.r * (1. - m) + c.r * m;
}
// Bright stars about the crown of the tree and the wings of the angel: they belong to the cloud and stand before and behind it.
vec3 stars(vec3 ro, vec3 rd, float z, vec4 where, float many, float size)
{
    float t = (z - ro.z) / rd.z; if (t < .05) return vec3(0); float k_ = s.from.z / max(s.from.z - z, .02); vec2 p = s.from.xy + (ro.xy + rd.xy * t - s.from.xy) * k_, far = (p - where.xy) / where.zw; if (dot(far, far) > 4.4) return vec3(0); /* most of the picture has none */ vec2 c = floor(p * many - .5); vec3 sum = vec3(0);
    for (int k = 0; k < 4; k++) { // the four cells it lies among: the light of one ends before the others
        vec2 n = c + vec2(k & 1, k >> 1); float h = h21(n + z * 31.); if (h < .45) continue; vec2 q = (n + .1 + .8 * vec2(h21(n + 3.7), h21(n + 9.1))) / many, e = (q - where.xy) / where.zw; float ring = dot(e, e); if (h < mix(.97, .45, exp(-3. * (ring - 1.) * (ring - 1.)))) continue;
        vec2 d = p - q; float a = h * 91. + .3 * sin(u.a.w * .4 + h * 40.); d = mat2(cos(a), sin(a), -sin(a), cos(a)) * d; float r = size * (.35 + 1.1 * fract(h * 57.)); d.y *= 1.7; float l = dot(d, d) / (r * r), ends = dot(p - q, p - q) * many * many * 2.6; if (ends >= 1.) continue; ends = 1. - ends * ends * ends;
        sum += ends * (.72 + .28 * sin(u.a.w * (1.1 + 2. * fract(h * 13.)) + h * 80.)) * (vec3(.62, 1.35, 1.62) * exp(-l * 1.6) * 1.5 + vec3(.03, .20, .52) * exp(-l * .16) * .55);
    }
    return sum;
}
// The angel's stars: they sit on the edges of her wings, small and bright. z: one of the planes they lie on; each star is on the one nearest to where the wing really is.
vec3 edges(vec3 ro, vec3 rd, float z, float apart, float many, float size)
{
    float t = (z - ro.z) / rd.z; if (t < .05) return vec3(0); vec2 p = s.from.xy + (ro.xy + rd.xy * t - s.from.xy) * (s.from.z / max(s.from.z - z, .02)), c = floor(p * many - .5); vec3 sum = vec3(0);
    for (int k = 0; k < 4; k++) {
        vec2 n = c + vec2(k & 1, k >> 1); float h = h21(n + z * 31.); if (h > .70) continue; vec2 q = (n + .1 + .8 * vec2(h21(n + 3.7), h21(n + 9.1))) / many; if (s.how.w > 4.5 && q.y < .305 - .27 * abs(q.x)) continue; /* along the upper edge of their wings */ vec2 d0 = p - q; if (dot(d0, d0) * many * many * 2.6 >= 1.) continue; vec2 at_ = vec2(.5 + q.x / s.from.w, .5 - q.y); if (abs(textureLod(deep, vec2(at_.x, at_.y), 0.).x + (h21(n + 5.1) - .5) * .14 - z) > apart * .5) continue; float wide = textureLod(scan, at_, 6.).z, edge = smoothstep(.02, .10, wide) * smoothstep(.62, .30, wide); if (h > (.018 + .66 * edge) * smoothstep(-.02, .10, q.y) + .06 * edge) continue;
        vec2 d = p - q; float own = fract(h * 57.), r = size * (.45 + 1.0 * own * own), l = dot(d, d) / (r * r), ends = dot(d, d) * many * many * 2.6; if (ends >= 1.) continue; ends = 1. - ends * ends * ends;
        sum += ends * (.70 + .30 * sin(u.a.w * (1.1 + 2. * fract(h * 13.)) + h * 80.)) * (vec3(.80, 1.40, 1.62) * exp(-l * 1.8) * 2.2 + vec3(.05, .26, .60) * exp(-l * .13) * .42);
    }
    return sum;
}
// The feathers of the two's wings: soft ridges that come down slantwise from the upper edge and lie flatter towards the tip (worked out, after how they lie in the recording at 225.6 s).
float feathers(vec2 X, float wave, out float there)
{
    float x = abs(X.x) - .20; there = smoothstep(.06, .24, x) * smoothstep(1.02, .80, x) * (X.x > 0. ? 1. : .62); if (there <= 0.) return 0.;
    float q = X.y + .82 * x - .27 * x * x + .050 * (wave - .6), sum = 0.;
    for (int k = 0; k < 2; k++) { // long ones, and shorter ones between them; no two alike
        float n = (q + .018 * sin(x * (9. + 5. * float(k)) + 2. * float(k))) * (k == 0 ? 15. : 27.) + .4 * float(k), i = floor(n), r = n - i, h = h21(vec2(i, 3.7 + 11. * float(k) + step(0., X.x))), from = .05 + .55 * h; r = clamp((r - .25 * h) / (1. - .25 * h), 0., 1.);
        sum += smoothstep(.0, .16, r) * smoothstep(.34 + .30 * h, .12, r) * (.35 + .65 * fract(h * 7.3)) * smoothstep(from - .12, from + .10, x) * (k == 0 ? .85 : .55);
    }
    return min(sum, 1.);
}
void main()
{
    o = vec4(0); vec2 px = (uv - .5) * u.a.xy * vec2(1, -1) / u.a.z + u.eye.zw, way = px / u.c.x;
    vec3 flip = vec3(1, 1, -1), ro = -s.at.xyz * flip / s.at.w, rd = normalize(vec3(way, 1.)) * flip;
    vec3 a = (s.all0.xyz - ro) / rd, b = (s.all1.xyz - ro) / rd, n0 = min(a, b), f0 = max(a, b); float t = max(max(n0.x, max(n0.y, n0.z)), .012), end = min(f0.x, min(f0.y, f0.z)); if (t >= end || s.how.x <= 0.) return;
    float cell = s.lo.w, SIG = 1.9 / s.much.y, T = 1., glow = 0., large, run, there, empty; vec3 sum = vec3(0); float grain = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(.06711056, .00583715)))); t += cell * grain;
    for (int i = 0; i < 190 && t < end && T > .07; i++) {
        vec3 p = own(ro + rd * t, rd, large, run, there, empty); if (empty > .05) { t += empty; continue; } vec3 off = max(max(s.lo.xyz - p, p - s.hi.xyz), 0.); float out_ = length(off);
        if (out_ > 0.) { t += max(out_ + .02, cell) * .9 * run; continue; }
        vec4 v = cellAt(p); float d = (.5 - v.r) * 2. * BAND + (1. - there) * .06, pixel = t * s.hi.w / large, close = smoothstep(1.1, .30, t / s.part.y), blur = smoothstep(.50, .08, t / s.part.y); // right before the lens it is out of focus
        vec3 rim_ = min(p - s.lo.xyz, s.hi.xyz - p); float inside = smoothstep(.004, .045, min(rim_.x, min(rim_.y, rim_.z))), fray = v.a * inside, amp = (s.much.x * .5 + .0042) * (3.4 + 3.2 * fray) * (1. + .5 * close); // how far the heads stand out
        vec2 q = spot(p); float lod = max(blur * 3.6, log2(max(pixel * s.map.x, 1.))); vec4 m = vec4(0); float under = 0.;
        if (d < BAND * .97 && (d < amp * .7 + .012 || fray > .15)) { m = textureLod(scan, q, lod); if (s.part.z > 0. || s.how.w > 4.5) { vec4 l = textureLod(lamps, q, max(lod - 1., 0.)); m.yw = mix(m.yw, l.gb * 2., max(s.part.z, 2. * l.a - 1.) * min(2. * l.a, 1.)); } /* the light on it wanders as we come: the same form, lit as it was the one and the other time */ vec2 e = min(q, 1. - q); m.z *= smoothstep(0., .006, min(e.x, e.y)) * there; under = m.x - p.z; }
        // Its form before us is the measured one; on it stand the heads of the cloud. Beyond its outline it swells by itself.
        float known = smoothstep(.45, .95, m.z), body = d; d = mix(d, max(d, -under), known);
        if (d > amp * .62) {
            float go = max((d - amp * .62) * (.80 + .14 * grain), cell * mix(1.3, .7, close)); glow += (exp(-max(d, 0.) / .013) + .16 * exp(-max(d, 0.) / .045)) * min(go, .03) * v.g * v.g * T * inside;
            if (fray > .15 && d < BAND * .80 && T > .05 && (1. - d / BAND) * (1. - d / BAND) * fray * smoothstep(.15, .42, fray) > .012) { // thin threads drift round it
                go = min(go, .0145); vec3 x = p; float T0 = u.a.w * .0016; x += (textureLod(puffs, x * 1.7 + T0, 0.).a - .5) * vec3(.05, .03, .04); float th = textureLod(puffs, x * vec3(1.1, 2.9, 1.9) + vec3(T0, 0., 0.), 0.).a * .62 + textureLod(puffs, x * vec3(2.7, 6.3, 4.3) - vec3(0., T0, 0.), 0.).a * .38, far = max(d, 0.) / BAND;
                float r = (smoothstep(.46 + .20 * far, .84, th) + .09 * (1. - far)) * (1. - far) * (1. - far) * fray * smoothstep(.15, .42, fray) * there; if (s.how.w > 1.5 && s.how.w < 2.5) r *= .22; /* her wings end sharply */ if (r > .002) { float k = 1. - exp(-r * 30. * go); sum += T * k * (coolOf(m.y * s.cool.w * 1.15) + warmOf(m.w * s.warm.w) + vec3(.008, .02, .06)); T *= 1. - k; }
            }
            t += go * run; continue;
        }
        vec4 wide_ = textureLod(scan, q, max(lod, log2(s.map.x * .013))); float form = known * clamp((abs(m.y - wide_.y) + abs(m.w - wide_.w)) * 3.2, 0., 1.) * (1. - .6 * close) * (s.how.w > 4.5 ? 1. - .8 * smoothstep(.62, .68, q.y) : 1.); /* a face, a feather, a fold: there the heads stand back */ amp *= (1. - .72 * form) * mix(.62, 1., smoothstep(.0028, .0010, pixel));
        vec3 slope; float h = heads(p, pixel, close, slope), plume = 0., ridge = 0.; if (s.how.w > 4.5) { ridge = feathers(vec2((q.x - .5) * s.from.w, .5 - q.y), h, plume) * plume; h = mix(h, .56 + .30 * ridge, .42 * plume); }
        vec4 curl_ = vec4(.5, 0., 0., 0.); if (s.how.w > 3.5 && s.how.w < 4.5) { curl_ = textureLod(plumes, q, max(blur * 3., log2(max(pixel * 1000., 1.)))); curl_.yz = (curl_.yz * 255. - 128.) * 1.26; curl_.a *= known * smoothstep(.06, .02, under); h = mix(h, .62, .45 * curl_.a); slope *= 1. - .55 * curl_.a; } float  soft = s.much.y * (1.5 + 1.2 * fray) * (1. + 1.6 * blur), go = max(cell * mix(1.45, .55, close), pixel * 1.5) * mix(1.0, 3.0, 1. - T) * (.72 + .56 * fract(grain + float(i) * .618034)), bulge = amp * (h - .64) * 2.6 + .016 * (curl_.r - .5) * curl_.a;
        d = mix(body - bulge * 1.15, max(body - bulge, -under - bulge), known);
        float wide = wide_.z * there, cover = smoothstep(.16, .74, mix(wide, m.z, .35) + (h - .64) * 1.5) * mix(1., smoothstep(.02, .45, curl_.r), curl_.a * smoothstep(.97, .70, wide)),  rho = clamp(-d / soft, 0., 1.) ; /* What we fly into is no wall: over the last third of a second it loosens, first in the folds, then the heads, and we are through (2026-12-31; as one piece it was there in one picture and gone in the next). */ { float in_time = t / s.part.y, loose = smoothstep(.0, .40, in_time - (h - .64) * .10); rho *= loose * exp(-6.5 * (1. - loose)); /* so thick that only this is seen to thin out evenly */ } rho *= max(cover, smoothstep(.62, .95, fray) * .92 * there);
        if (rho > 0.) {
            float k = 1. - exp(-rho * SIG * go), deep_ = smoothstep(.022, .075, under), own_ = 1. - known, vc = 2. * v.g * v.g, vw = 2. * v.b * v.b; // the light it was measured with goes on into what grew out of it, darker where that shades itself; seen from the side it has the light of its body
            float c = mix(m.y * mix(1., .45 + .75 * min(vc, 1.3), own_), vc, deep_), w = mix(m.w * mix(1., .45 + .75 * min(vw, 1.3), own_), vw, deep_), both = textureLod(lamps, q, max(lod - 1., 0.)).r * (1. - deep_) * smoothstep(.15, .36, m.z);
            // Each head has its lit side and its dark one, and it is dark in the folds between them; what is thin lets the light through and shines.
            if (s.how.w > .5 && s.how.w < 1.5) { float milk = smoothstep(.04, .16, both); w *= 1. - .82 * milk; both *= 1.75; } // the slabs are lit through, blue
            float sharp = known * (1. - deep_) * (1. - .7 * blur); c = max(c + .48 * (m.y - wide_.y) * sharp, .45 * c); w = max(w + .48 * (m.w - wide_.w) * sharp, .45 * w); /* what is fine is seen crisply */ c *= mix(.50, 1.12, smoothstep(.12, .85, c)); w *= mix(.58, 1.08, smoothstep(.10, .80, w));
            c = c * mix(1., .84 + .95 * ridge, plume) + .13 * ridge; // the light runs along them
            if (curl_.a > 0.) { // every strand round, with a furrow beside it, lit from where the lamps stand
                float deepen = mix(1., .34 + 1.30 * smoothstep(.05, .80, curl_.r), curl_.a); c *= deepen * clamp(1. - .0105 * curl_.a * dot(curl_.yz, s.cool.xy), .35, 2.1); w *= deepen * clamp(1. - .0105 * curl_.a * dot(curl_.yz, s.warm.xy), .35, 2.1);
            }
            float in_ = clamp(-d / (soft * 2.2), 0., 1.), fold = mix(mix(.34, 1.16, smoothstep(.40, .84, h)), 1., .55 * form) * mix(1.15, .80, in_), thin = (1. - rho) * (.35 + .65 * fray), kc = clamp(1. - 2.6 * amp * dot(slope, s.cool.xyz), .22, 2.2), kw = clamp(1. - 2.6 * amp * dot(slope, s.warm.xyz), .22, 2.2);
            float edge = smoothstep(.06, .55, 1. - wide) * known; /* at its outline the strands come apart */
            c *= kc * fold * (1. + .55 * thin + .55 * edge); w *= kw * fold * (1. + .45 * thin + .45 * edge);
            sum += T * k * (coolOf(c * s.cool.w) + warmOf(w * s.warm.w) + both * mix(.55, 1.30, smoothstep(.40, .86, h)) * mix(vec3(.34, .66, 1.42), s.how.w > .5 && s.how.w < 1.5 ? vec3(.30, .64, 1.34) : vec3(.95, .92, 1.06), known) + vec3(.0015, .007, .025) * (1. + 2. * thin) * fold * (.5 * kc + .5)); T *= 1. - k;
        }
        t += go * run;
    }
    if (T <= .07) { sum /= 1. - T; T = 0.; } // what little would still come through looks like what was seen
    int id = int(s.how.w + .5); vec3 lit = vec3(0);
    if (id == 0) { vec4 w = vec4(.02, .15, .40, .29); lit = stars(ro, rd, .42, w, 17., .0055) + stars(ro, rd, .10, w, 13., .0070) * T + stars(ro, rd, -.20, w, 15., .0060) * T; }
    else if (id == 2) for (int i = 0; i < 4; i++) { float z = -.05 - .16 * float(i); lit += edges(ro, rd, z, .16, i % 2 == 0 ? 34. : 27., i % 2 == 0 ? .0026 : .0031); }
    else if (id == 5) for (int i = 0; i < 3; i++) lit += edges(ro, rd, -.46 - .17 * float(i), .17, i == 1 ? 27. : 34., i == 1 ? .0032 : .0026);
    o = (vec4(sum * s.much.z + coolOf(1.) * glow * s.much.w * 1.35, 1. - T) + vec4(lit, 0.)) * s.how.x;
}
