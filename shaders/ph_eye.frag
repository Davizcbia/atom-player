#version 440
#extension GL_GOOGLE_include_directive : require
// The second easter egg's beginning. Two hold each other in the dark (dw_*.*); light floods them until all is white; out of the white comes a ring of fire with somebody of
// light in it. It draws back and is the iris of the bird's eye. Here: the dark, the embers, the flood, the ring.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
#include "ph_pose.glsl"
#include "dw_flood.glsl"
layout(std140, binding = 2) uniform E { vec4 at; vec4 on; vec4 more; } e; // the ring's middle, corner to corner | dark all over, -, -, what is mirrored in the eye | the ring is there, the two's middle, how tall they are
float lines(float x, float f, float px, float k) { float keep = clamp(px / f * 1.2 - .30, 0., 1.); return mix(.5, vn1(x * f + k * 31.7), keep); }
float threads(float x, float f, float px, float k) { float keep = clamp(px / f * 1.2 - .30, 0., 1.); return mix(.27, smoothstep(.40, .92, vn1(x * f + k * 31.7)), keep); }
vec3 blaze(float I) { vec3 c = mix(vec3(.62, .035, .010), vec3(1., .068, .010), smoothstep(.0, .40, I)); c = mix(c, vec3(1., .24, .020), smoothstep(.40, 1.0, I)); c = mix(c, vec3(1., .62, .15), smoothstep(.9, 1.7, I)); return mix(c, vec3(1., .92, .62), smoothstep(1.7, 3.2, I)); }
void main()
{
    vec2 q = (uv * u.a.xy - u.a.xy * .5) / u.a.z + u.eye.xy, d = q - e.at.xy; float T = u.a.w, W = e.at.z * .5, A = e.on.x; vec3 light = vec3(0.);
    if (e.more.x > 0.) {
        vec2 p = vec2(d.x, -d.y) / W; float r = length(p), px = W * u.a.z * .22, th = atan(p.y, abs(p.x)), near = smoothstep(-1.2, -5., T), dl = th + .10 + .33 * near * log(clamp(r, .4, 1.6) / .80), away = abs(dl), side = step(p.x, 0.);
        // Its lines run round it and lean outwards to a point on either side, as light does that passes a black hole.
        float small = mix(.22, 1., smoothstep(.028, .080, W)), lean = exp(-pow(away / .135, .72)) * small, round1 = cos(th) * cos(th), a0 = mix(.525, .535 + .070 * round1 - .055 * smoothstep(.0, .35, -dl), near), a1 = mix(.745, .755 + .070 * round1 - .03 * smoothstep(.0, .35, -dl), near), in0 = a0 + mix(.055 * lean, .21 * exp(-pow(away / .0372, .6)), near), out0 = a1 + mix(.285 * lean, .26 * exp(-pow(away / .045, .6)), near), x = (r - in0) / (out0 - in0), x2 = x + .012 * sin(T * .31 + th * 2.) * (1. - lean);
        // Threads of fire laid close on one another; three ribbons among them are hot, and where all bend outwards they turn white, then blue.
        vec3 fire = vec3(0.);
        if (x > -.12 && x < 1.13) {
        float bodyR = smoothstep(-.015, .05, x) * smoothstep(1.05, .95, x), f1 = threads(x2, 150., px, 1.), f2 = threads(x2, 64., px, 2.), mid = lines(x2, 24., px, 3.), wide = lines(x2, 9., px, 4.), bend = exp(-away / .30);
        vec2 go = p / max(r, 1e-3); float cs = cos(T * .22), sn = sin(T * .22); go = mat2(cs, sn, -sn, cs) * go; float run = .78 + .34 * vn2(go * 2.6 + x2 * vec2(11., -8.) + 30.) + .20 * vn2(go * 7. + x2 * vec2(31., 27.) + 70.); // brightness goes round along the lines
        float wd = 1. + .8 * bend, hot = 1.15 * exp(-pow((x2 - .285) / (.046 * wd), 2.)) + .85 * exp(-pow((x2 - .44) / .012, 2.)) + 1.0 * exp(-pow((x2 - .775) / (.056 * wd), 2.)) + .35 * exp(-pow((x2 - .61) / .03, 2.)) * wide;
        float I = .66 * bodyR * ((.06 + .85 * f1 + .75 * f2 + .20 * mid) * (.35 + .85 * wide) + hot * (.40 + .55 * f1 + .45 * f2) * (1. + 3.4 * exp(-away / .42))) * run * (1. + .7 * bend) * mix(1., .22, clamp(smoothstep(.80, .97, x) + smoothstep(.20, .03, x), 0., 1.) * (1. - .8 * bend));
        fire = blaze(I) * I * 1.15; fire = mix(fire, vec3(.60, .84, 1.) * I * 1.05, clamp(smoothstep(1.3, 2.5, I) * (.12 + .88 * bend) * mix(.55, 1., side), 0., 1.) * .9);
        float lo1 = exp(-pow((x - 1.035) / .010, 2.)) + .6 * exp(-pow((x + .030) / .008, 2.)) + .45 * exp(-pow((x - 1.075) / .007, 2.)); fire += vec3(1., .13, .02) * lo1 * .35 * clamp(px * .02, 0., 1.);
        }
        float far1 = smoothstep(-24., -34., T), o1 = max(0., r - out0), i1 = max(0., in0 - r); fire += r > in0 ? vec3(1., .13, .035) * (.13 * exp(-o1 / .05) + .016 * exp(-o1 / .22) + .006) * mix(1., .10, smoothstep(.9, 1.8, T)) /* seen from outside its feathers stay dark */ : vec3(1., .085, .055) * mix(.075, .13, far1) * exp(-i1 / mix(.06, .085, far1)) + vec3(1., .16, .09) * .016 * exp(-i1 / .25) + vec3(.0165, .0125, .0140);
        light += fire * e.more.x;
        // Dust round it, golden smoke where it has just come out of the white.
        float smoke = smoothstep(-36.25, -36.85, T), sand = smoothstep(-36.0, -36.6, T), dusty = smoothstep(out0 + .03, out0 + .35, r) * smoothstep(-2., -9., T); vec4 gh = vec4(0.); vec2 ge = vec2(9.); float gw = max(.20, 620. / u.a.z * .6);
        if (dusty > 0. || sand > 0.) { vec2 gq = q * 620., gi = floor(gq); gh = h41(gi.x * 1.3 + gi.y * 173.1); ge = fract(gq) - .5 - (gh.xy - .5) * .6; }
        if (dusty > 0.) light += (mix(vec3(1., .34, .16), vec3(1., .62, .45), gh.w) * step(gh.z, .30) * exp(-dot(ge, ge) / (gw * gw)) * (.10 + .9 * gh.w * gh.w * gh.w) * .55 + vec3(1., .20, .08) * .020) * smoothstep(.42, .74, fbm(q * 5. + vec2(0., T * .012) + 3.)) * dusty;
        if (sand > 0.) { // brushed outwards from her, white where her wings are
            vec2 s = p - vec2(0., .36), dir = s / max(length(s), 1e-3); float rr = length(s), bent = vn2(s * 2.2 + 3.), st = vn2(dir * 6. + 3.2 * bent + vec2(0., rr * .7 - T * .5)) * .45 + vn2(dir * 30. + 11. * bent + vec2(rr * 1.6 - T * .8, 7.)) * .33 + vn2(dir * 70. + 24. * bent + vec2(rr * 2.4, 3.)) * .22, wide = exp(-(s.x * s.x * .9 + (s.y + .02) * (s.y + .02) * 5.));
            light += (mix(vec3(.80, .22, .035), vec3(1., .60, .28), st) * pow(st, 3.4) * .95 * smoothstep(.10, .75, rr) * (.45 + 1.1 * fbm(s * 2.4 + dir * 2. + 8.)) + vec3(.76, .88, 1.) * .42 * smoke * wide * (.35 + 1.1 * st * st)) * smoke;
            light += mix(vec3(1., .40, .10), vec3(1., .66, .32), gh.w) * step(gh.z, .55) * exp(-dot(ge, ge) / (gw * gw)) * (.15 + .9 * gh.w * gh.w) * 1.1 * smoothstep(.36, .78, fbm(p * 2.6 + vec2(T * .3, 4.))) * sand * smoothstep(.0, .5, rr);
        }
        // What is mirrored in the eye.
        float R = length(p - vec2(.27 - .3 * smoothstep(.12, .05, W), .15)); light = mix(light, vec3(.80, .83, 1.) * .9, e.on.w * smoothstep(.092, .084, R));
        vec2 g = p - vec2(-.02, .12); float cres = smoothstep(.98, .95, length(g)) * smoothstep(.80, .84, length(g)) * smoothstep(.30, .05, abs(atan(g.y, abs(g.x)) - .55)); light += vec3(.62, .66, 1.) * cres * e.on.w * (side > .5 ? .34 : 0.);
        A = max(A, smoothstep(.05, -.02, x) * e.on.w);
    }
    if (T < -36.) {
        vec2 c = vec2(d.x, -(q.y - e.more.z)) / max(e.more.w, 1e-4); c.x = (q.x - e.more.y) / max(e.more.w, 1e-4); float R = length(c * vec2(.85, 1.)), off1 = 1. - smoothstep(-37.3, -36.5, T);
        // Embers that draw away from them at the very beginning.
        float gone = .22 * smoothstep(-55.2, -58.6, T) * smoothstep(-58.3, -57.4, T); if (gone > 0.) { vec2 s = c * (1. + .10 * (T + 58.)); float f = vn2(s * 95.) * .6 + vn2(s * 190. + 5.) * .4; light += mix(vec3(1., .16, .02), vec3(1., .38, .08), vn2(s * 33.)) * smoothstep(.66, .90, f) * smoothstep(.75, 1.7, R + .35 * (fbm(s * 2.) - .5) - .5 * (1. - gone)) * gone * .20; }
        light += vec3(.32, .40, .50) * .009 * exp(-dot(c - vec2(-.45, .30), c - vec2(-.45, .30)) * 2.2) * smoothstep(-58., -56., T) * off1; // the white wing lights the air
        light += gather(c, T);
    }
    light = whiteOf(light, T) * (1. - smoothstep(2.75, 3.42, T)); A *= 1. - smoothstep(2.75, 3.42, T); // its last glow goes softly, not all at once
    o = vec4(light, A);
}
