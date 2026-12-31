#version 440
#extension GL_GOOGLE_include_directive : require
// The second easter egg: a nebula as a real cloud (tools/nebula/cloud). A ray walks through the block of cells that says how far the cloud's skin is and how much of either
// light gets there through it; its finest billows are worked out here and drift slowly.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
#include "ph_pose.glsl"
layout(std140, binding = 2) uniform C { vec4 at; vec4 how; vec4 lo; vec4 hi; vec4 much; vec4 cool; vec4 warm; vec4 from; vec4 map; vec4 mark[28]; vec4 even[2]; vec4 room; } s;
// from: where the camera stood that measured it, how wide the picture is to its height | map: how high that is in its own points, whether it is bent, how many of its lengths one of the path's is | mark, even: how it is bent | room: outside of this there is nothing of it but its stars
// at: where (camera's axes), size | how: how much, how much larger than it was made, where the path's middle lies on it (x; y: map.w), which | lo, hi: its corners; lo.w: a cell's size, hi.w: a pixel's size at a distance of 1 | much: how deep the fine billows cut, how soft its skin, how bright, how much it glows round about | cool, warm: towards the lamps
layout(binding = 3) uniform sampler3D block; // how far from the skin (.5: on it), cool light, warm light, how frayed
layout(binding = 5) uniform sampler2D scan;  // its measured front: how high, how much of the cool light, how much it covers, how much of the warm light (Phoenix::readScans)
layout(binding = 6) uniform sampler2D lamps; // where both lights come through it
layout(binding = 4) uniform sampler3D puffs; // Phoenix::pictures: billows of three sizes, and smooth noise
const float BAND = .10;
// One pair of lights for all six nebulas and from their first second to their last, after the camera whose colours are right (Nov1y-Ks0io, measured with tools/phoenixfit/fit113/neb.py: cool .06 .42 1, warm 1 .30 .36). Never after the phone's recording: its white balance wanders.
vec3 coolOf(float x) { float y = min(x, 1.), more = smoothstep(.75, 2.2, x); return mix(vec3(.030 * y * y + .075 * y * y * y, .49 * pow(y, 1.20), .90 * pow(y, .95)), vec3(.34, .88, 1.22), more); }
vec3 warmOf(float x) { float y = min(x, 1.), more = smoothstep(.85, 2.2, x); return mix(vec3(1.00 * y, .275 * pow(y, 1.12), .105 * pow(y, 1.15)), vec3(1.18, .60, .42), more); }
vec2 spot(vec3 p) { p = s.from.xyz + (p - s.from.xyz) * (s.from.z / max(s.from.z - p.z, .02)); return vec2(.5 + p.x / s.from.w, .5 - p.y); } // which point of the measured front lies on this way
vec4 cellAt(vec3 p) { return textureLod(block, (p - s.lo.xyz) / (s.hi.xyz - s.lo.xyz), 0.); }
float fine(vec3 p, float near) { float T = u.a.w; p /= s.how.y; vec3 b = p + (textureLod(puffs, p * 2.3 + T * .003, 0.).a - .5) * vec3(.016, .013, .014); vec4 a = textureLod(puffs, b * 3.7 - vec3(.0, .0035, .002) * T, 0.), c = textureLod(puffs, b.zxy * 9.1 + .37 + vec3(.004, 0., .003) * T, 0.); return mix(a.r * .50 + a.g * .32 + a.b * .18, c.g * .55 + c.b * .45, .34 * near) - .47; }
// Bright stars about the crown of the tree and the wings of the angel: they belong to the cloud and stand before and behind it.
vec3 stars(vec3 ro, vec3 rd, float z, vec4 where, float many, float size)
{
    float t = (z - ro.z) / rd.z; if (t < .05) return vec3(0); vec2 p = ro.xy + rd.xy * t, far = (p - where.xy) / where.zw; if (dot(far, far) > 4.4) return vec3(0); /* most of the picture has none */ vec2 c = floor(p * many - .5); vec3 sum = vec3(0);
    for (int k = 0; k < 4; k++) { // the four cells it lies among: the light of one ends before the others
        vec2 n = c + vec2(k & 1, k >> 1); float h = h21(n + z * 31.); if (h < .45) continue; vec2 q = (n + .1 + .8 * vec2(h21(n + 3.7), h21(n + 9.1))) / many, e = (q - where.xy) / where.zw; float ring = dot(e, e); if (h < mix(.97, .45, exp(-3. * (ring - 1.) * (ring - 1.)))) continue;
        vec2 d = p - q; float a = h * 91. + .3 * sin(u.a.w * .4 + h * 40.); d = mat2(cos(a), sin(a), -sin(a), cos(a)) * d; float r = size * (.35 + 1.1 * fract(h * 57.)); d.y *= 1.7; float l = dot(d, d) / (r * r), ends = dot(p - q, p - q) * many * many * 2.6; if (ends >= 1.) continue; ends = 1. - ends * ends * ends;
        sum += ends * (.72 + .28 * sin(u.a.w * (1.1 + 2. * fract(h * 13.)) + h * 80.)) * (vec3(.62, 1.35, 1.62) * exp(-l * 1.6) * 1.5 + vec3(.03, .20, .52) * exp(-l * .16) * .55);
    }
    return sum;
}
void main()
{
    o = vec4(0); vec2 px = (uv - .5) * u.a.xy * vec2(1, -1) / u.a.z + u.eye.zw; vec3 flip = vec3(1, 1, -1), ro = -s.at.xyz * flip / s.at.w, rd = normalize(vec3(px / u.c.x, 1.)) * flip;
    vec3 there = vec3(ro.xy - vec2(s.how.z, s.map.w), ro.z) / s.map.z; // in the path's own lengths
    bool away = false;
    if (s.map.y > .5) { // each place of it is where it is seen from here (Phoenix.cpp, bend)
        vec2 p = ro.xy + rd.xy * (-ro.z / rd.z); away = any(lessThan(p, s.room.xy)) || any(greaterThan(p, s.room.zw)); if (!away) { vec2 off = vec2(dot(s.even[0].xyz, vec3(1., p)), dot(s.even[1].xyz, vec3(1., p))); for (int i = 0; i < 28; i++) { vec2 e = p - s.mark[i].xy; float r2 = dot(e, e); off += s.mark[i].zw * r2 * log(r2 + 1e-9); } ro.xy += off; }
    }
    vec3 a = (s.lo.xyz - ro) / rd, b = (s.hi.xyz - ro) / rd, n0 = min(a, b), f0 = max(a, b); float t = max(max(n0.x, max(n0.y, n0.z)), .02), end = min(f0.x, min(f0.y, f0.z)); if (t >= end || s.how.x <= 0.) return;
    float G = s.how.y, cell = s.lo.w, SIG = 1.9 / (s.much.y * G), T = 1., glow = 0.; vec3 sum = vec3(0); t += cell * fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(.06711056, .00583715))));
    float near = smoothstep(.0030, .0009, t * s.hi.w / s.how.y); // how large its smallest billows are seen
    for (int i = 0; i < 150 && t < end && T > .012 && !away; i++) {
        vec3 p = ro + rd * t; vec4 v = cellAt(p); float d = (.5 - v.r) * 2. * BAND * G, cut = s.much.x * v.a * G;
        vec2 q = spot(p); float lod = max(0., log2(t * s.hi.w * s.map.x)); vec4 m = vec4(0); float under = 0.;
        if (d < BAND * .97 * G && (d < .03 * G || v.a > .15)) { m = textureLod(scan, q, lod); if (s.even[0].w > 0.) { vec4 l = textureLod(lamps, q, max(lod - 1., 0.)); m.yw = mix(m.yw, l.gb * 2., s.even[0].w * l.a); } /* the light on it wanders as we come: the same form, lit as it was the one and the other time */ vec2 e = min(q, 1. - q); m.z *= smoothstep(0., .006, min(e.x, e.y)); under = m.x - p.z; }
        // Its skin before us is the measured one, to the finest relief, under a thin breath of mist; beyond its outline it swells by itself.
        float known = smoothstep(.45, .95, m.z), mist = .010 * G * v.a, body = d; d = mix(d, max(d, -under - mist), known);
        if (d > cut * .5) {
            float go = max((d - cut * .5) * .85, cell * .9); glow += exp(-max(d, 0.) / (.013 * G)) * min(go, .02 * G) / G * v.g * v.g * T;
            if (v.a > .15 && d < BAND * .80 * G && T > .05 && (1. - d / (BAND * G)) * (1. - d / (BAND * G)) * v.a * smoothstep(.15, .42, v.a) > .012) { // thin threads drift round it
                go = min(go, .0145 * G); vec3 x = p / G; float T0 = u.a.w * .0016; x += (textureLod(puffs, x * 1.7 + T0, 0.).a - .5) * vec3(.05, .03, .04); float th = textureLod(puffs, x * vec3(1.1, 2.9, 1.9) + vec3(T0, 0., 0.), 0.).a * .62 + textureLod(puffs, x * vec3(2.7, 6.3, 4.3) - vec3(0., T0, 0.), 0.).a * .38, far = max(d, 0.) / (BAND * G);
                float r = (smoothstep(.46 + .20 * far, .84, th) + .09 * (1. - far)) * (1. - far) * (1. - far) * v.a * smoothstep(.15, .42, v.a); if (r > .002) { float k = 1. - exp(-r * 30. * go / G); sum += T * k * (coolOf(m.y * s.cool.w * 1.15) + warmOf(m.w * s.warm.w) + vec3(.008, .02, .06)); T *= 1. - k; }
            }
            t += go; continue;
        }
        float n = fine(p, near), soft = s.much.y * G * (1. + 1.7 * v.a), go = max(cell, t * s.hi.w * 1.2) * mix(1.0, 2.6, 1. - T); d = mix(body + cut * 2.2 * (n + .04), max(body + cut * 3. * (n + .06), -under - mist * (.4 - 2.2 * n)), known);
        float rho = clamp(-d / soft, 0., 1.); rho *= max(mix(.05, 1., smoothstep(.25, .92, m.z)), smoothstep(.62, .95, v.a) * .92);
        if (rho > 0.) {
            float k = 1. - exp(-rho * SIG * go), deep = smoothstep(.022, .075, under), own = 1. - known, vc = 2. * v.g * v.g, vw = 2. * v.b * v.b; // the light it was measured with goes on into what grew out of it, darker where that shades itself; seen from the side it has the light of its body
            float c = mix(m.y * mix(1., .45 + .75 * min(vc, 1.3), own), vc, deep), w = mix(m.w * mix(1., .45 + .75 * min(vw, 1.3), own), vw, deep), both = textureLod(lamps, q, max(lod - 1., 0.)).r * (1. - deep) * smoothstep(.15, .36, m.z);
            if (T > .15 && v.a > .2) { float nc = fine(p + s.cool.xyz * .012 * G, near) - n, nw = fine(p + s.warm.xyz * .012 * G, near) - n; c *= clamp(1. + 3.2 * v.a * nc, .4, 1.8); w *= clamp(1. + 3.2 * v.a * nw, .4, 1.8); } // its fine billows are lit too
            float fold = clamp(1. - 1.2 * n * v.a, .55, 1.4), thin = (1. - rho) * v.a; // light goes through what is thin
            sum += T * k * (coolOf(c * s.cool.w * fold * (1. + .5 * thin)) + warmOf(w * s.warm.w * fold * (1. + .4 * thin)) + both * mix(vec3(.40, .70, 1.42), vec3(1.05, .98, 1.02), known) + vec3(.002, .006, .020) * (1. + 2. * thin)); T *= 1. - k;
        }
        t += go;
    }
    int id = int(s.how.w + .5); vec3 lit = vec3(0);
    if (id == 0) { vec4 w = vec4(.02, .15, .40, .29); lit = stars(ro, rd, .20, w, 17., .0055) + stars(ro, rd, -.02, w, 13., .0070) * T + stars(ro, rd, -.22, w, 15., .0060) * T; }
    else if (id == 2) lit = stars(there, rd, .10, vec4(-.22, .20, .25, .30), 26., .0030) * T + stars(there, rd, -.12, vec4(.0, .1, .45, .36), 24., .0030) * T;
    o = (vec4(sum * s.much.z + coolOf(1.) * glow * s.much.w, 1. - T) + vec4(lit, 0.)) * s.how.x;
}
