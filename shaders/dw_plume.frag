#version 440
#extension GL_GOOGLE_include_directive : require
// The two wings of the beginning. White: soft and grey where feathers lie on one another, light where they are long and alone, shining along its edge and where
// the light behind comes through their ends. Dark: hardly more than a broken line of light along its front edge is seen.
layout(location = 0) in vec2 vu;
layout(location = 1) flat in vec4 own;
layout(location = 2) in vec3 pos;
layout(location = 3) flat in float ratio;
layout(location = 4) in vec2 run;
layout(location = 0) out vec4 o;
#include "ph_pose.glsl"
#include "dw_now.glsl"
void main()
{
    float T = u.a.w, x = vu.x, v = vu.y, ax = abs(x), F = flood(T), row = own.w, t = own.y, k = row > 6.5 ? 2. : row > .5 ? 1. : 0.;
    float fw = fwidth(x) * 5., streak = mix(.5, vn2(vec2(x * 4.5 + own.x * 60., run.x * 26. + own.x * 9.)), smoothstep(1.2, .4, fw)), q = v * ratio - ax * 1.3, barb = mix(.5, vn1(q * 6. + own.x * 90. + sign(x) * 3.), smoothstep(1., .3, fwidth(q) * 6.));
    vec3 c; float inner = smoothstep(.55, .10, t);
    if (own.z < .5) {
        float down = run.y, much = k < 1.5 ? mix(mix(.125, .180, inner), .43, smoothstep(.34, .80, down + .10 * smoothstep(.5, .9, t) - .10 * inner)) + inner * .30 * smoothstep(.72, .95, down) + .06 * smoothstep(.6, 1., v) * (row > .5 ? 1. : 0.) : .190 + .07 * v + .05 * inner; // one light over all of it: where a feather ends the next goes on
        much *= (.84 + .32 * streak) * (.93 + .14 * barb) * (k > .5 && k < 1.5 ? .95 + .10 * own.x : .90 + .20 * own.x) * (1. - .10 * smoothstep(.75, 1., ax) * (k > .5 ? 1. : .4)); if (row > 8.5) much += .55 * smoothstep(.50, .05, v) * (.7 + .5 * own.x);
        much += (k < .5 ? .35 : 0.) * smoothstep(.93, 1., v); much *= 1.45 + .9 * smoothstep(.30, .75, much); c = much * mix(vec3(1.06, .985, .95), vec3(.985, 1., 1.035), smoothstep(.16, .50, much));
        c = mix(c, c * vec3(1.12, .84, .80), F * .8) * (1. + .5 * F);
    } else {
        float dash = row > 8.5 ? smoothstep(.46, .62, vn1(t * 150.)) * smoothstep(.55, .25, t) * smoothstep(.34, .05, v) * smoothstep(.9, .3, ax) * step(.35, own.x) : 0.;
        c = vec3(.0022, .0020, .0022) * (.4 + .8 * streak + .5 * barb) + vec3(.0045, .0042, .0044) * smoothstep(.70, 1., ax) * (k < 1.5 ? 1. : .4) + vec3(.62, .66, .70) * dash;
        c += vec3(.26, .10, .088) * F * (.08 + .22 * streak + .20 * smoothstep(.6, 1., ax) * smoothstep(.4, 1., v)) * exp(-dot(pos.xy - vec2(.1, .1), pos.xy - vec2(.1, .1)) * 1.2);
    }
    c += gather(pos.xy, T) * mix(own.z < .5 ? mix(.45, .80, smoothstep(-45.5, -41.5, T)) : mix(.62, .96, smoothstep(-47., -42., T)), 1., bigOf(T));
    o = vec4(whiteOf(max(c, 0.) * w.couple.w, T), 1.);
}
