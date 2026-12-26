#version 440
#extension GL_GOOGLE_include_directive : require
// The wings of the one of light (dw_strand.vert).
layout(location = 0) in vec2 at;
layout(location = 1) flat in vec4 look;
layout(location = 2) in vec4 way;
layout(location = 0) out vec4 o;
#include "ph_pose.glsl"
#include "dw_now.glsl"
void main()
{
    float T = u.a.w, x = at.x, v = at.y, core = exp(-x * x * 3.4) - .033, kind = look.x, I = 0.; vec3 c = vec3(0.);
    if (kind < .5) { // a spark goes out along it and leaves a light behind; near her all is white
        float go = v * 1.25 + look.y * 13. - T * (.20 + .14 * look.w), k = fract(go), near = smoothstep(.36, .08, way.x), bead = smoothstep(.885, .925, k) * smoothstep(1., .985, k) * step(.42, h11(floor(go) * 1.7 + look.y * 91.)), tail = k * k * k * smoothstep(1., .98, k), px = fwidth(k); bead *= min(1., .08 / max(px, 1e-4));
        float gold = smoothstep(.25, .75, h11(floor(go) * 3.3 + look.w * 17.)); c = mix(vec3(1., .80, .56), vec3(1., .50, .11), gold); c = mix(c, vec3(.74, .70, .86), .8 * smoothstep(.5, .1, k)); c = mix(c, mix(vec3(1., .95, .88), vec3(1., .84, .46), gold), min(1., bead)); c = mix(c, vec3(.80, .90, 1.05), near); c = mix(c, vec3(1., .62, .46), smoothstep(.70, 1.05, way.x) * .5);
        float fresh = smoothstep(-35.7, -36.7, T); c = mix(c, vec3(.92, .95, 1.), fresh * .75);
        I = (1. + 1.3 * fresh) * (.045 + .20 * fresh + .34 * tail + 4.2 * bead + .42 * near * near * (.45 + .9 * vn1(v * 9. + look.y * 40. - T * .4))) * smoothstep(0., .03, v) * smoothstep(1., .90, v);
    } else if (kind < 1.5) { c = mix(vec3(.72, .78, .98), vec3(1., .84, .86), smoothstep(.55, 1.05, way.x)); I = (.20 + 1.3 * pow(vn1(v * 13. + look.y * 50. - T * .3), 2.)) * smoothstep(.40, .82, v) * smoothstep(1.02, .92, v); }
    else if (kind > 7.5) { c = vec3(.80, .90, 1.05); I = look.y > .5 ? .30 : .30; float n = v * 26. - T * .6; if (way.z > .5) I = .9 * smoothstep(.32, .12, abs(fract(n) - .5)); I *= smoothstep(0., .1, v) * smoothstep(1., .85, v);
    } else if (kind > 6.5) { vec2 q = vec2((v - .5) * 1.7, x * .62); float r2 = dot(q, q); c = vec3(.72, .86, 1.12); core = 1.; I = .13 * exp(-r2 / .007) + .005 * exp(-r2 / .05);
    } else if (kind > 5.5) { // a veil of dust
        float fine = vn2(vec2(x * 2.6 + look.y * 40., v * 2.)) * .6 + vn2(vec2(x * 7. + look.y * 90., v * 3.)) * .7; core = 1.; c = mix(vec3(1., .60, .56), vec3(1., .27, .20), smoothstep(.45, 1.0, way.x)); I = .12 * fine * fine * fine * (1. - x * x) * smoothstep(.25, .60, v) * smoothstep(1., .70, v) * (.7 + .6 * vn1(v * 5. + look.y * 30. - T * .5));
    } else { c = vec3(.80, .80, 1.); I = smoothstep(.30, .65, v) * smoothstep(1., .5, v); }
    o = vec4(c * core * I * way.z * 1.5, 0.);
}
