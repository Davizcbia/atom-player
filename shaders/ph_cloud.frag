#version 440
#extension GL_GOOGLE_include_directive : require
// The second easter egg: a sculpture of cloud (Sculpt.h). A ray walks through its block: quickly where nothing is near, in small steps where it is
// inside the cloud, gathering light there. A cool light on one side, a warm one on the other, nearly black where neither comes, the rims shining.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
#include "ph_pose.glsl"
layout(std140, binding = 2) uniform C { vec4 at; vec4 how; vec4 lo; vec4 hi; vec4 look; vec4 cool; vec4 warm; vec4 rim; vec4 warm2; } s; // where (camera's axes), size | how much, turned, tipped, specks | block | soft, frays, how fine, denser | towards the lights, how strong | the rims, how light the shadows, how green | how much of the sky a dark place covers, how much of a fire the warm light is, whether what shines does so in the light of a fire beneath it
layout(binding = 3) uniform sampler3D far;
layout(binding = 4) uniform sampler3D lit;
layout(binding = 5) uniform sampler3D noise;
// How the two lights look on cloud, by how much of them there is: measured in the recording. The later sculptures stand in a greener light (rim.w), and what
// passes close by burns deeper (how near it is: `close`).
vec3 ramp(float x, vec3 a, vec3 b, vec3 c, vec3 d) { return x < .5 ? mix(a, b, smoothstep(0., .5, x)) : x < 1. ? mix(b, c, smoothstep(.5, 1., x)) : mix(c, d, smoothstep(1., 1.6, x)); }

vec3 coolOf(float x) { return mix(ramp(x, vec3(0.), vec3(.012, .165, .39), vec3(.095, .62, .96), vec3(.42, 1.12, 1.36)), ramp(x, vec3(0.), vec3(.030, .200, .330), vec3(.150, .66, .74), vec3(.46, 1.10, 1.14)), s.rim.w); }
vec3 warmOf(float x, float close) { return mix(mix(ramp(x, vec3(0.), vec3(.120, .040, .032), vec3(.40, .125, .070), vec3(1.02, .52, .36)), ramp(x, vec3(0.), vec3(.185, .066, .034), vec3(.74, .33, .205), vec3(1.22, .86, .72)), s.warm2.z), ramp(x, vec3(0.), vec3(.30, .075, .012), vec3(.78, .26, .035), vec3(1., .53, .15)), close); }
vec3 toOwn(vec3 v) { float c = cos(s.how.y), n = sin(s.how.y), c2 = cos(s.how.z), n2 = sin(s.how.z); v.z = -v.z; v = vec3(v.x * c - v.z * n, v.y, v.z * c + v.x * n); return vec3(v.x, v.y * c2 + v.z * n2, v.z * c2 - v.y * n2); }
// Billows: round heads packed close with creases between them, smaller ones on the larger, all of it carried off by the largest.
const mat3 T1 = mat3(.36, .80, -.48, -.48, .60, .64, .80, 0., .60), T2 = mat3(.60, 0., .80, -.64, .60, .48, -.48, -.80, .36); // every size of them turned its own way: no net is seen
float billows(vec3 p)
{
    float t = u.a.w * .0005; vec3 q = p * s.look.z / 64.; vec4 a = textureLod(noise, q * .72 + vec3(t, -t * .6, 0.), 0.); q += (a.xyz - .5) * .042;
    vec4 b = textureLod(noise, T1 * q * 1.83 + .37, 0.); q += (b.xyz - .5) * .016; vec4 c = textureLod(noise, T2 * q * 3.9 + .71 + vec3(0., -t * 2., t), 0.);
    return a.a * .56 + abs(2. * b.a - 1.) * .32 + abs(2. * c.a - 1.) * .09 + .05;
}
float finer(vec3 p) { vec3 q = p * s.look.z / 64.; vec4 a = textureLod(noise, T1 * (T2 * q) * 7.7 + .13, 0.); return textureLod(noise, T2 * q * 16.7 + (a.xyz - .5) * .09, 0.).a * .45 + a.a * .55; }
float solid(vec3 p, vec3 size, float fray) { return textureLod(far, (p - s.lo.xyz) / size, 0.).r + (.44 - billows(p)) * s.look.y * (.06 + fray); }
void main()
{
    vec2 px = (uv - .5) * u.a.xy * vec2(1, -1) / u.a.z + u.eye.zw; vec3 dir = normalize(vec3(px / u.c.x, 1.)), ro = toOwn(-s.at.xyz) / s.at.w, rd = toOwn(dir); // in the block's lengths
    vec3 a = (s.lo.xyz - ro) / rd, b = (s.hi.xyz - ro) / rd, mn = min(a, b), mx = max(a, b); float t0 = max(max(mn.x, max(mn.y, mn.z)), .03 / s.at.w), t1 = min(mx.x, min(mx.y, mx.z));
    o = vec4(0); if (t1 <= t0) return;
    float jit = h21(gl_FragCoord.xy + 17. * fract(u.a.w * 7.31)), soft = s.look.x, t = t0 + jit * soft * .30, A = 0., near = 9., when = t0, wait = 0., got = 0.; vec4 V = vec4(0); vec2 M = vec2(0); vec3 W = vec3(0), C = vec3(0), size = s.hi.xyz - s.lo.xyz;
    float close = max(s.warm2.y, smoothstep(.36, .62, .8 / max(s.at.z, 1e-3)) * (1. - .88 * s.warm2.z)); vec3 La = normalize(s.cool.xyz), Lb = normalize(s.warm.xyz); if (s.warm2.z > 0.) La = toOwn(vec3(La.xy, -La.z)), Lb = toOwn(vec3(Lb.xy, -Lb.z)); // these lamps do not tip over with it
    float sharp = 1. / max(soft, .003);
    for (int i = 0; i < 150; i++) {
        vec3 p = ro + rd * t; if (t > t1 || A > .985) break;
        vec3 q = (p - s.lo.xyz) / size; float d = textureLod(far, q, 0.).r; vec4 l = textureLod(lit, q, 0.); float fray = l.a * 1.2, edge = soft * (.30 + 2.2 * fray), free = d - edge - .46 * s.look.y * (.06 + fray);
        if (free > .002) { if (d < near) near = d, when = t; t += d > .10 ? min(free * .75, d - .07) : max(free * .50, min(soft * .45, .0035)); continue; }
        float k = billows(p), e = d + (.44 - k) * s.look.y * (.06 + fray) + (.5 - finer(p)) * s.look.y * .09 * fray; if (e < near) near = e, when = t;
        if (e > edge) { t += max((e - edge) * .6, min(soft * .35, .0032)); continue; }
        float ds = edge * .42 + max(0., -e) * .5, rho = smoothstep(edge, -edge * .5, e), milk = (1. - s.warm2.z) * smoothstep(.12, .22, l.b) * (1. - smoothstep(.36, .46, l.b)), x = (1. - exp(-rho * s.look.w * mix(1., .10, milk) * ds * sharp * mix(3.6, .75, min(1., fray * 1.4)))) * (1. - A);
        if (x < .003) { t += ds; continue; } A += x; wait += x; if (got > 0. && wait < .09 && A < .985) { t += ds; continue; }
        float wide = mix(.011, .030, clamp(fray, 0., 1.)); vec2 h = vec2(wide, 0.);
        vec3 n = vec3(solid(p + h.xyy, size, fray) - solid(p - h.xyy, size, fray), solid(p + h.yxy, size, fray) - solid(p - h.yxy, size, fray), solid(p + h.yyx, size, fray) - solid(p - h.yyx, size, fray)); n = normalize(n + 1e-5);
        // How much cloud lies towards either lamp: near by it is looked for, farther off the block knows (lit).
        float sa = 0., sb = 0.; for (int m = 0; m < 3; m++) { float r = .010 + .016 * float(m) + .006 * float(m * m); sa += clamp((edge - solid(p + La * r, size, fray)) / (.012 + edge), 0., 1.6); sb += clamp((edge - solid(p + Lb * r, size, fray)) / (.012 + edge), 0., 1.6); }
        float ta = exp(-sa * .95), tb = exp(-sb * .95), rough = clamp(fray * 2.2, 0., 1.), na = dot(n, La), nb = dot(n, Lb), graze = max(0., 1. - abs(dot(n, rd))), open1 = clamp(.35 + k, 0., 1.);
        float wa = mix(pow(clamp(na * .82 + .18, 0., 1.), 1.4), .30 + .70 * clamp(na * .6 + .4, 0., 1.), rough), wb = mix(pow(clamp(nb * .84 + .16, 0., 1.), 1.5), .30 + .70 * clamp(nb * .6 + .4, 0., 1.), rough);
        float a0 = l.r * wa * mix(.35 + .65 * ta, ta, rough) * s.cool.w * mix(1.05, 1.75, rough), b0 = l.g * wb * mix(.35 + .65 * tb, tb, rough) * s.warm.w * mix(1.05, 1.6, rough);
        // The edges are lit through: there the cloud is thin and shines brightest.
        float through = pow(graze, mix(3.0, 1.6, rough)) * (1. - A * .4), rimA = l.r * through * s.rim.x * smoothstep(-.55, .45, na) * (.4 + .6 * ta), rimB = l.g * through * s.rim.y * smoothstep(-.55, .45, nb) * (.4 + .6 * tb);
        float x1 = wait; wait = 0.; got += x1;
        V += vec4(a0, b0, rimA, rimB) * x1; W += vec3(open1 * (.62 + .38 * n.y) * (.5 + .5 * smoothstep(-.02, .03, e)), mix(smoothstep(.45, .85, l.b), l.b * (.10 + .90 * pow(clamp(dot(n, vec3(-.12, -.68, .72)), 0., 1.), 1.7)), s.warm2.z), min(1., fray * 1.6)) * x1; C += mix(vec3(.13, .36, .74), vec3(.52, .76, 1.0), pow(graze, 1.5)) * (.70 + .7 * k) * milk * x1 * 2.0; M += vec2(t, milk) * x1; t += ds;
    }
    if (got > 0.) { C *= A / got; V /= got; W /= got; float milk = M.y / got;
        V.xy = mix(pow(max(V.xy, 0.), vec2(1.18)) * .86, pow(max(V.xy, 0.), vec2(1.55)) * .88, W.z); // what the light does not reach is nearly black, what it reaches shines
        vec3 c = coolOf(V.x) + warmOf(V.y, close) + mix(vec3(.060, .50, .95), vec3(.22, .78, .90), s.rim.w) * V.z * 2.1 + mix(vec3(.90, .42, .28), vec3(1., .46, .13), close) * V.w * 1.4 + mix(vec3(.0035, .014, .055), vec3(.010, .022, .050), s.rim.w) * W.x * s.rim.z;
        c = mix(mix(c, vec3(.17, .66, .86) * 1.15, W.y), c * (1. - .75 * W.y) + ramp(W.y * 1.6, vec3(0.), vec3(.16, .032, .006), vec3(.48, .120, .008), vec3(.92, .30, .020)), s.warm2.z); // what shines by itself
        C = c * (1. - milk) * A + C;
    }
    // The haze it stands in glows a little where the light is, and bright specks drift there.
    if (near < mix(.16, .42, s.how.w) && A < .98) {
        vec3 p = ro + rd * when; vec4 l = textureLod(lit, clamp((p - s.lo.xyz) / size, 0., 1.), 0.); float inside = smoothstep(.0, .13, min(min(min(p.x - s.lo.x, s.hi.x - p.x), min(p.y - s.lo.y, s.hi.y - p.y)), .2));
        float haze = (exp(-max(near, 0.) / .016) * .75 + .16 * exp(-max(near, 0.) / .045) * smoothstep(.14, .02, near)) * inside; C += (mix(vec3(.10, .42, .95), vec3(.14, .56, .80), s.rim.w) * (.08 + .85 * l.r * s.rim.x) + vec3(.95, .36, .16) * .22 * l.g * s.rim.y) * haze * (1. - A);
        vec2 w = (ro - rd * ro.z / rd.z).xy; for (int i = 0; i < 1; i++) {
            // Leaves of light: two or three short strokes side by side, each its own way, in a glow.
            float g = 15.; vec2 v = w * g + vec2(.3 * sin(u.a.w * .5 + p.y * 7.), u.a.w * .06), id = floor(v), r = vec2(h21(id + 3.7), h21(id * 1.9 + 17.)), z = fract(v) - .25 - .5 * r; float m = h21(id + 53.), side = 6.283 * h21(id * 3.1 + 5.) + .25 * u.a.w * (r.x - .5), wide = mix(.17, .42, s.how.w), px2 = s.at.w / (s.at.z + 1e-3) * u.c.x * u.a.z / g;
            z = vec2(z.x * cos(side) + z.y * sin(side), z.y * cos(side) - z.x * sin(side)); float R = max(.018, 1.1 / px2), big = .6 + .8 * h21(id + 71.), stroke = 0.; for (int n = -1; n <= 1; n++) { vec2 e = vec2(max(0., abs(z.x) - .10 * big), z.y - float(n) * .055 * big); stroke += exp(-dot(e, e) / (R * R)) * (n == 0 ? .6 : 1.); }
            float on = step(1. - .30 * s.how.w, m) * min(1., s.how.w * 3.) * smoothstep(wide, wide * .35, near) * (.55 + .45 * sin(u.a.w * (1. + 2. * r.x) + m * 40.)); vec2 cell = fract(v); on *= smoothstep(0., .16, min(min(cell.x, cell.y), min(1. - cell.x, 1. - cell.y)));
            C += on * (vec3(.55, 1., .95) * 1.6 * stroke + vec3(.10, .62, .80) * .55 * exp(-dot(z, z) / .012)) * (1. - A);
        }
    }
    o = vec4(C, A * mix(s.warm2.x * .82, .93, smoothstep(.04, .60, max(C.r, max(C.g, C.b))))) * s.how.x; // the sky shows through where no light falls
}
