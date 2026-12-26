#version 440
#extension GL_GOOGLE_include_directive : require
// The second easter egg: horn, hide, scales, and the eye. Lit by the sky and by a pale light from above and behind.
layout(location = 0) in vec3 pos;
layout(location = 1) in vec3 nor;
layout(location = 2) in vec2 vu;
layout(location = 3) in vec3 own;
layout(location = 4) flat in float kind;
layout(location = 0) out vec4 o;
#include "ph_pose.glsl"
float hill(vec2 p) { return fbm(p) + .45 * fbm(p * 3.7 + 9.) + .20 * fbm(p * 11. + 3.); }
void main()
{
    vec3 n = normalize(nor), eye = normalize(-pos); if (dot(n, eye) < 0.) n = -n; vec3 c; Pose P = poseAt(u.a.w);
    vec3 L = normalize(vec3(-.42, .78, .30)); // from above, the left, a little behind
    if (kind < .5) { // the beak: grey horn, worn and cracked, the softer cere at its root, the nostril in it
        float under = step(5., vu.x), side = own.x < 0. ? 1. : -1.; vec2 vu = vec2(vu.x - 10. * under, vu.y), p = vu * 9.;
        float line = .389 + .115 * smoothstep(.11, -.03, vu.y) + .08 * smoothstep(-.01, -.06, vu.y) + .006 * sin(vu.y * 63.), cere = smoothstep(line - .004, line + .006, vu.x) * step(-.075, vu.y), rough = hill(p + side * 7.);
        // Bumps, from how the height changes over the picture.
        vec3 dx = dFdx(pos), dy = dFdy(pos); float h = rough * (.00055 + .00045 * cere); vec2 g = clamp(vec2(dFdx(h), dFdy(h)), -.0007, .0007); vec3 a = cross(dy, n), b = cross(n, dx); float det = dot(dx, a); n = normalize(n - (a * g.x + b * g.y) * sign(det) / max(abs(det), 1e-9));
        float seam = exp(-pow((vu.x - line) / .0060, 2.)) * step(-.07, vu.y), nostril = length((vu - vec2(.468, .098)) * mat2(.80, .60, -.60, .80) / vec2(.017, .029)), hole = smoothstep(1.25, .75, nostril), crack = smoothstep(.70, .86, fbm(p * vec2(.6, 2.2) + 31.)) * (1. - cere);
        vec3 horn = mix(vec3(.170, .185, .225), vec3(.300, .315, .360), smoothstep(.45, 1.1, rough)); horn = mix(horn, vec3(.150, .152, .178) * (.7 + .5 * rough), cere * .75); horn *= 1. - .55 * crack - .45 * seam; horn *= 1. - .93 * hole;
        horn *= mix(.42, 1., smoothstep(-.20, .02, vu.y)) * mix(1., .75, smoothstep(.12, .0, vu.x));
        float d = max(0., dot(n, L)), wrap = max(0., dot(n, L) * .5 + .5), f = pow(1. - max(0., dot(n, eye)), 3.5), above = smoothstep(-.1, .9, n.y);
        c = horn * (vec3(.10, .125, .22) * (.25 + .75 * above) + vec3(.80, .86, 1.) * (1.35 * d * d + .16 * wrap * wrap)) + vec3(.62, .74, 1.) * f * smoothstep(.0, .7, dot(n, L) + .35) * 1.9;
        vec3 H = normalize(L + eye); c += vec3(.6, .7, 1.) * pow(max(0., dot(n, H)), 40.) * .22 * (.5 + rough) * (1. - hole);
        c *= mix(.70, 1., smoothstep(2.3, 3., u.a.w)); c += vec3(.42, .60, 1.) * pow(1. - max(0., dot(n, eye)), 2.2) * smoothstep(-.1, .75, dot(n, normalize(vec3(-.55, .80, .10)))) * 1.5 * (1. - smoothstep(2.6, 3.6, u.a.w)) * (1. - under); /* the bright edge along its ridge */
        c *= 1. + 1.1 * smoothstep(2.4, 3.4, u.a.w) * (1. - smoothstep(8., 9., u.a.w)); c *= 1. + .7 * P.w.w; c *= mix(1., .16, under) * (1. - .55 * seam);
    } else if (kind < 2.5) { // the eye: a black mirror with a ring of fire in it
        float r = length(vu), a = atan(vu.y, vu.x), ring = exp(-pow((r - .60) / .10, 2.)) + .8 * exp(-pow((r - .80) / .06, 2.)); ring *= .55 + .7 * vn1(r * 60. + 3.) + .2 * sin(a * 2. + u.a.w);
        float far = smoothstep(2.9, 3.3, u.a.w); c = vec3(.004, .004, .006) + mix(vec3(1., .42, .13) * 1.6, vec3(.80, .20, .085) * mix(.75, .22, smoothstep(3.4, 4.3, u.a.w)), far) * ring * u.near.z + vec3(.5, .6, .9) * pow(max(0., dot(reflect(-L, n), eye)), 60.) * .8;
    } else if (kind < 3.5) { // hide: what is seen between the feathers
        c = mix(vec3(.0009, .0012, .0026), vec3(.0045, .0036, .0044), smoothstep(2.8, 4., u.a.w)) * (.6 + .8 * vn2(own.xz * 300.));
    } else if (kind < 4.5) { // scales on the shank and the toes
        float ringed = .5 + .5 * sin(vu.y * 24.), plate = mix(1., mix(.72, .35, smoothstep(8.2, 9.2, u.a.w)), smoothstep(.75, 1., ringed)), d = max(0., dot(n, L)), f = pow(1. - max(0., dot(n, eye)), 3.);
        c = mix(vec3(.018, .0082, .0070), vec3(.085, .058, .046), smoothstep(8.2, 9.2, u.a.w)) * plate * (.5 + .7 * vn2(vec2(vu.x * 14., vu.y * 9.))) * (vec3(.30, .36, .66) + vec3(.9, .85, .8) * d) + vec3(.10, .12, .20) * f * mix(.35, 1., smoothstep(8.2, 9.2, u.a.w));
        c += vec3(.55, .18, .05) * mix(.10 * pow(1. - plate, 2.) + .035 * smoothstep(.62, .9, vn2(vec2(vu.x * 9., vu.y * 7.))), .05, smoothstep(8.2, 9.2, u.a.w)) * u.c.y;
    } else { float d = max(0., dot(n, normalize(L + eye))); c = vec3(.010, .010, .013) + vec3(.35, .40, .55) * pow(d, 30.) * .5; }
    o = vec4(c * u.near.y, 1);
}
