#version 440
#extension GL_GOOGLE_include_directive : require
// What flies round the two of the beginning: ribbons, rings of sparks, dust (dw_strand.vert). dw_strand.frag draws the wings of light.
layout(location = 0) in vec2 at;
layout(location = 1) flat in vec4 look;
layout(location = 2) in vec4 way;
layout(location = 0) out vec4 o;
#include "ph_pose.glsl"
#include "dw_now.glsl"
void main()
{
    float T = u.a.w, x = at.x, v = at.y, core = 1., kind = look.x, I = 0.; vec3 c = vec3(0.);
    if (kind < 2.5) { // a ribbon: a few hair-thin lines that wind about one another, and dust that they lose
        float head = min(way.y, 1.), here = smoothstep(head, head - .012, v), tip = exp(-max(0., head - v) * 14.) * step(way.y, 1.25), run = v * look.z, near = smoothstep(1.15, .10, way.x), px = fwidth(x), line = 0.;
        for (int k = 0; k < 5; k++) { float fk = float(k), y = (.74 - .13 * fk) * sin(run * (.020 + .011 * fk) + look.y * 40. + fk * 2.4) * sin(run * .013 + look.w * 30. + fk * 1.7), wd = max(.045, px * .8), e = (x - y) / wd; line += exp(-e * e) * min(1., .055 / wd + .08) * (.15 + 1.1 * vn1(run * (.35 + .2 * fk) + look.w * 90. + fk * 17. - T * 1.5)) * (k == 0 ? 1.3 : .75); }
        vec2 cell = vec2(run * 3.4, (x + 1.) * 6.8), id = floor(cell); vec4 k4 = h41(id.x * 3.1 + id.y * 217. + look.y * 911.); vec2 e2 = (fract(cell) - .5 - (k4.xy - .5) * .6) * vec2(1., 1.) / max(.20, px * 1.6); float dust = step(k4.z, .46) * exp(-dot(e2, e2)) * (.15 + 2.2 * k4.w * k4.w * k4.w) * exp(-x * x * 2.4) * (.4 + 1.2 * vn1(run * .11 + look.w * 40.));
        c = look.w < .30 ? vec3(1., .30, .085) : look.w < .62 ? vec3(1., .27, .17) : vec3(1., .46, .40); c = mix(c, vec3(1., .70, .62), .25 * dust); c = mix(c, vec3(1., .84, .80), clamp(near * near * .75 + tip * .6, 0., 1.));
        I = here * ((.46 * line + 1.05 * dust + .10 * exp(-x * x * 3.)) * mix(.50, 2.2, near * near) * mix(1., .58, smoothstep(2.0, 6., way.y)) * mix(1., .62, smoothstep(.7, 1.3, way.x) * smoothstep(-48., -45., T)) + .55 * tip * exp(-x * x * 9.)) * smoothstep(0., .05, v); core = 1.;
    } else if (kind < 3.5) { // a ring: hot at its head
        float tail = exp(-v * 1.6) * smoothstep(1., .85, v), head = exp(-v * 26.), hot = exp(-x * x * 26.), soft = exp(-x * x * 4.) - .018; float glint = smoothstep(.62, .95, vn1(v * look.z * .10 + look.y * 50.)); c = mix(vec3(1., .165, .085), vec3(1., .80, .74), clamp(hot * (.10 + .45 * tail * smoothstep(-46.5, -43., T) + head + glint) + .45 * smoothstep(-42.5, -39., T), 0., 1.));
        I = (hot * 2.6 + soft * .55) * tail * (.7 + .5 * vn1(v * look.z * .4 + look.y * 50.) + 1.6 * glint) + (hot * 5. + soft * 1.6) * head; core = smoothstep(0., .4, way.y) * mix(1., .72, smoothstep(-43., -40., T));
    } else { c = mix(vec3(1., .62, .40), vec3(1., .93, .86), look.w); I = 1.6 * exp(-(x * x + (v * 2. - 1.) * (v * 2. - 1.)) * 3.); core = 1.; }
    o = vec4(c * core * I * way.z * 1.5, 0.);
}
