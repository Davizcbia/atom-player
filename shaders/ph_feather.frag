#version 440
#extension GL_GOOGLE_include_directive : require
// The second easter egg: a feather. Nearly black at the root, brown farther out, its end burning gold; a thin bright line round the edge, the barbs seen
// running slantwise from the shaft. Where the sky falls on it, it is pale.
layout(location = 0) in vec2 vu;
layout(location = 1) in vec4 look;
layout(location = 2) in vec3 nor;
layout(location = 3) in vec3 pos;
layout(location = 4) flat in vec4 kind;
layout(location = 5) flat in vec3 now;
layout(location = 0) out vec4 o;
#include "ph_pose.glsl"
vec3 fire(float h) { return mix(mix(vec3(.60, .082, .022), vec3(1., .205, .045), smoothstep(.0, .70, h)), vec3(1., .42, .16), smoothstep(.75, 2.6, h)) * h; }
void main()
{
    float x = vu.x, v = vu.y, ax = abs(x), seed = look.z, what = kind.x, s = look.w; bool wingy = what < 3.5, quill = what < .5 || (what > 2.5 && wingy);
    vec3 n = normalize(nor), eye = normalize(-pos); if (dot(n, eye) < 0.) n = -n;
    float r1 = fract(seed * 7.31), r2 = fract(seed * 13.7), r3 = fract(seed * 5.13), side = sign(x) * 3.;
    // The barbs: lines that leave the shaft slantwise. As fine as the picture can show, no finer.
    float q = v * kind.y - ax * 1.35, w = fwidth(q), see = smoothstep(1.1, .3, w * 9.), see2 = smoothstep(1.1, .3, w * 2.6);
    float st = mix(.5, vn1(q * 9. + seed * 91. + side), see), st2 = mix(.5, vn1(q * 2.6 + seed * 53. + side + ax * .6), see2), see3 = smoothstep(1.1, .3, w * 24.), st3 = mix(.5, vn1(q * 24. + seed * 17. + side), see3), fine = .5 + (st - .5) * .24 + (st3 - .5) * .80;
    float shaft = exp(-pow(x * (quill ? 13. : 9.), 2.)) * smoothstep(1.02, .55, v);
    float line = clamp(.075 / max(ax > .0 ? 1. : 1., 1.) , .02, .2), edge = smoothstep(1. - max(line, 2.2 * fwidth(ax)), 1. - .3 * line, ax) * smoothstep(.10, .55, v), tipEdge = smoothstep(.955, .995, v), rim = max(edge, tipEdge);
    // Dark where the others lie over it, warm towards its end and its edges, frayed along the barbs; every feather has its own share.
    float own = look.y, tip = smoothstep(mix(.36, .68, r1), 1.03, v + .04 * (st2 - .5) + .10 * (st - .5) + .06 * (st3 - .5) - .08 * shaft), side2 = smoothstep(.35, 1., ax) * smoothstep(.18, .75, v), k = clamp(tip + .30 * side2 * tip, 0., 1.2), root = smoothstep(.08, .60, v);
    float part = wingy ? mix(.5, 1., smoothstep(2.6, 4.2, u.a.w)) : what > 14.5 && what < 15.5 ? .60 * smoothstep(2.4, 4.4, u.a.w) : (what > 13.5 && what < 14.5) || what > 16.5 ? mix(.05, .16, kind.w) * smoothstep(3., 5., u.a.w) : what > 15.5 ? mix(1.15, .45, smoothstep(8., 9., u.a.w)) : mix(1.15, .70, smoothstep(8., 9., u.a.w)), glow = u.c.y * own * part * mix(.10, 1.35, r2 * r2);
    vec3 dark = mix(vec3(.0022, .0011, .0015), vec3(.0058, .0020, .0020), look.x), brown = mix(vec3(.022, .0042, .0052), vec3(.058, .0100, .0098), look.x) * mix(1., .62, smoothstep(.2, 1., now.x) * (wingy ? 1. : .4));
    vec3 body = mix(dark, brown, k * (.30 + .70 * r3)) * mix(.14, 1., root) * (quill ? mix(.25, 1., smoothstep(.35, .95, v)) : 1.) * (.45 + 1.10 * fine);
    if (what > 13.5 && (what < 14.5 || what > 16.5) && kind.w < .5) body = mix(vec3(.0006, .0007, .0013), vec3(.0034, .0038, .0072), k * fine) * (.4 + 1.1 * fine) + body * .10 * smoothstep(3.5, 5., u.a.w); else if (what > 14.5 && what < 15.5) body = mix(vec3(.0018, .0018, .0030) * (.4 + 1.6 * k * fine), body, smoothstep(2.2, 4., u.a.w)); // the head is black, with a breath of blue
    // Light: the blue sky all round, a paler one from above.
    float up = n.y * .5 + .5, top = smoothstep(.30, .95, dot(n, normalize(vec3(.12, .86, -.50)))), graze = pow(1. - max(0., dot(n, eye)), 3.);
    vec3 sky = vec3(.30, .40, .95) * (.30 + .70 * up);
    float black = what > 13.5 && (what < 14.5 || what > 16.5) ? .13 : what > 14.5 && what < 15.5 ? mix(.35, 1., smoothstep(2.4, 4., u.a.w)) : 1.;
    vec3 c = body * (vec3(.80, .72, .80) + sky * .9) + vec3(.020, .023, .042) * graze * (.4 + fine) * root * black;
    c += vec3(.46, .45, .60) * top * (quill ? .040 : .018) * mix(1., .55, smoothstep(.2, 1., now.x)) * (1. + 4. * now.y) * (.4 + 1.1 * fine) * root * (1. - .55 * shaft) * black;
    if (what > 13.5 && what < 14.5 && kind.z < .0024) c += vec3(.55, .66, .95) * smoothstep(.90, .99, vn1(seed * 911.)) * smoothstep(.55, .95, st) * smoothstep(.3, .9, v) * .22; // here and there a barb catches the light
    // The fire in it.
    // As the 4K recording shows them: the feather itself stays dark, only a thin seam round its end burns; the long ones burn from the middle on.
    float seam = max(smoothstep(.66, .97, ax) * smoothstep(.36, .82, v), smoothstep(.86, .985, v)), burns = quill || (what < 1.5 && kind.y > 9.) ? 1. : what < 1.5 ? .34 : .16;
    float heat = burns * k * k * (.25 + .95 * r2) * (.35 + 1.25 * fine) * (1. - .45 * shaft) + seam * seam * (.10 + 1.9 * pow(r3, 6.) + .35 * r3 * r3) * (.40 + .9 * st) * mix(1.0, .75, burns) * (what > 9.5 ? .40 : 1.) + rim * smoothstep(.45, 1., v) * (.02 + .22 * k) * (.4 + st);
    if (what > .5 && what < 1.5) heat *= (.55 + 2.4 * pow(r1, 9.)) * mix(1., .50, smoothstep(.2, 1., now.x) * smoothstep(12., 20., u.a.w)); // now and then the end of one is white hot
    // No two alike: most are nearly black, a few burn, and those mostly along one side; some are paler and violet, some red.
    float e1 = fract(seed * 917.31 + look.x * 13.7), e2 = fract(seed * 401.77 + .31), e3 = fract(seed * 1733.1 + look.x * 5.1), apart = mix(1., .55, smoothstep(9., 13., u.a.w)), oneSide = smoothstep(-.45, .55, x * (e2 > .5 ? 1. : -1.));
    float burnsSo = what > 9.5 || (what > .5 && what < 2.5 && kind.y < 9.) ? .06 + .75 * smoothstep(.35, .70, e1) + 3.4 * smoothstep(.72, .95, e1) : .22 + .95 * e1 + 1.3 * smoothstep(.72, .95, e1);
    float early = smoothstep(3.2, 4.6, u.a.w) * (1. - smoothstep(8.6, 9.6, u.a.w));
    heat *= mix(1., burnsSo * mix(.35, 1.25, oneSide), apart) * mix(1., what > 15.5 ? .60 : what > 9.5 ? 2.3 : what > .5 ? mix(1.9, 3.4, smoothstep(4.8, 7.2, u.a.w)) : mix(.9, 2.6, smoothstep(4.6, 7.2, u.a.w)), early);
    c *= mix(vec3(1.), mix(.32, 1.75, e3 * e3) * mix(vec3(1.12, .92, .86), vec3(.86, .92, 1.30), smoothstep(.55, .85, e2)), apart);
    if (what > 13.5 && what < 14.5 && kind.y > 4.2 && kind.z > .0036 && kind.w < .02) { float edge2 = max(smoothstep(.72, .97, ax) * smoothstep(.35, .8, v), smoothstep(.86, 1., v)); c += mix(vec3(.17, .22, .42), vec3(.60, .27, .20), smoothstep(4., 6., u.a.w)) * edge2 * edge2 * (.10 + 1.1 * e3 * e3) * mix(.3, 1.2, oneSide) * smoothstep(2.4, 3.2, u.a.w) * (1. - smoothstep(8., 9., u.a.w)) * mix(.62, 1.5, smoothstep(4.6, 5.8, u.a.w)) + vec3(.052, .026, .026) * smoothstep(4.6, 5.8, u.a.w) * (1. - smoothstep(8., 9., u.a.w)) * smoothstep(.1, .8, v) * (.3 + e3); } // the light behind it catches the edges of its crest
    if (!quill) { // the thin salmon line round the end of about every second small feather, as the blue light and its own fire draw it
        float line2 = max(smoothstep(.62, .93, ax) * smoothstep(.30, .70, v), smoothstep(.82, .97, v)), much = smoothstep(.30, .95, fract(e1 * 7.13 + e3)) * mix(.25, 1.25, oneSide);
        c += mix(vec3(.50, .150, .070), vec3(.56, .27, .20), e2) * line2 * line2 * much * early * (what > 15.5 ? .16 : what > 13.5 && what < 14.5 ? .09 : .42) * (.5 + .9 * fine);
    }
    c += fire(glow * heat * (quill ? 1.0 : 1.15) * mix(1., wingy ? 1.45 : 1.1, smoothstep(7.6, 8.2, u.a.w)));
    float place = s < 0. ? clamp(-.5 - .5 * s, 0., .5) * 1.9 : s, lit = max(smoothstep(.0, .8, now.x), .95 * smoothstep(3.8, 6.6, u.a.w) * (1. - smoothstep(7.9, 8.6, u.a.w))) /* it kindles beat by beat */, outer = smoothstep(.22, .80, place);
    if (quill || (what < 1.5 && kind.y > 7.)) { // As the 4K recording shows them close by (44 .. 50 s): dark ones, pale ones one looks through, and through many of them runs fire, in streaks along one vane
        float early2 = smoothstep(3., 4., u.a.w) * (1. - smoothstep(7.9, 8.6, u.a.w)); float pale = mix(smoothstep(.46, .56, r3), smoothstep(.66, .80, r3) * .85, early2) * smoothstep(.30, .62, v + .10 * (r1 - .5)) * max(smoothstep(.3, 1.6, now.x), early2) * (quill ? 1. : .55) * mix(.45, 1., u.wake.y);
        vec3 thin = mix(vec3(.080, .026, .036), vec3(.265, .092, .088), smoothstep(.35, 1., v + .25 * (ax - .5))) * (.20 + 1.35 * fine) * (1. - .70 * shaft) * mix(1., .65, r2);
        c = mix(c, thin + fire((max(rim, .75 * smoothstep(.62, 1., ax) * smoothstep(.4, .9, v))) * (.35 + .8 * st)) * .42, pale * .86);
        // where the fire is: patches that wander outwards over the wing, each feather on or off, one vane more than the other
        float patch_ = vn2(vec2(place * 9. + seed * 1.7, v * 1.5 - u.a.w * .55)), away = smoothstep(7.4, 8., u.a.w) * (1. - smoothstep(10., 12., u.a.w)), on = smoothstep(.38, .80, patch_ + .36 * (max(outer, .8 * away) - .45) + .34 * (r2 - .5)) * smoothstep(mix(.12, .34, early2), mix(.62, .92, early2), v) * lit;
        float vane = mix(smoothstep(.02, .55, x * (r1 > .5 ? 1. : -1.) + .25), 1., .35), run = smoothstep(.25, .85, vn2(vec2(ax * 3. + seed * 41., v * 5. - u.a.w * 1.8)));
        float h = on * vane * (.10 + 1.25 * run * run) * (.15 + 1.6 * fine) * (1. - .75 * shaft) * u.c.y * mix(.40, 1.45, outer) * (quill ? 1. : .90);
        c += mix(vec3(1., .190, .034), vec3(1., .40, .145), smoothstep(.55, 1.8, h)) * h * mix(.90, 1.6, smoothstep(.9, 2.2, h)); // orange, only its hottest places white
    }
    float launch = smoothstep(6.9, 7.8, u.a.w) * (1. - smoothstep(8.7, 9.3, u.a.w)) + u.wake.z * .8 + .8 * u.wake.w * smoothstep(232., 232.6, u.a.w);
    c += fire(launch * glow * (k * k * 1.1 + rim * .5) * (.4 + 1.1 * fine));
    if (wingy) { float leap = smoothstep(7.7, 8.1, u.a.w) * (1. - smoothstep(9.6, 10.6, u.a.w)), lick = vn2(vec2(place * 11. + seed * 2., v * 1.8 - u.a.w * 2.4)); c += mix(vec3(1., .17, .022), vec3(1., .36, .085), smoothstep(.5, 1., lick)) * leap * smoothstep(.12, .70, v) * pow(lick, 2.) * (.4 + 1.1 * fine) * (1. - .5 * shaft) * (quill ? 2.2 : 1.0); } // flames run through the whole wing
    float inFlight = smoothstep(.2, 1., now.x) * smoothstep(12., 14., u.a.w); if (wingy) c *= mix(1., mix(.30, .96, outer * outer), inFlight * max(u.wake.y, .7 * clamp(u.fire.x * 1.6, 0., 1.))); // close by most of the wing is dark, and what burns in it stands out
    if (what > 9.5 && what < 12.5) c += fire(.62 * pow(smoothstep(.30, 1., v), 1.6) * (.25 + 1.1 * fine) * (.35 + .9 * r2) * (1. - .5 * shaft) + .55 * rim * smoothstep(.4, .9, v) * (.3 + r3)) * inFlight * .40;
    // A hot edge at the same terminal vanes that shed the long trails.
    if (what < .5) c+=fire(lit*smoothstep(.72,.99,v)*(.08+.23*outer)*(.5+.72*st));
    if (wingy) { float near = closeBy(u.a.w); vec3 dim = vec3(dot(c, vec3(.33))) * vec3(1.70, .36, .18); c = mix(c, dim * mix(.30, .52, smoothstep(.5, 1., v)), .86 * near); } // seen against the light the feathers are dark brown, never grey
    // Close by, the ends of the long ones glow through: gold, always the same, and in the second pass the whole hand of the wing stands in fire.
    if (wingy) { float last = smoothstep(230.8, 231.2, u.a.w) * (1. - smoothstep(233., 234.5, u.a.w)), near = max(closeBy(u.a.w), .9 * last), late = smoothstep(113., 114., u.a.w), a1 = smoothstep(.18, .62, place), t1 = smoothstep(mix(.60, .22, a1), 1.02, v + .10 * (r1 - .5)), run2 = .35 + 1.3 * vn2(vec2(place * 13. + seed * 2.3, v * 2.2 - u.a.w * .5));
        vec3 gold = mix(mix(vec3(1.05, .100, .006), vec3(1.12, .22, .028), smoothstep(.45, .97, v)), vec3(1.05, .36, .11), .45 * smoothstep(.60, .97, v));
        // Not evenly: dark ones between the burning ones, each lit in streaks along one vane, its very end brightest.
        float own2 = mix(.16, 1.4, smoothstep(.20, .80, e1)), streak = pow(clamp(run2 * (.35 + .95 * fine), 0., 1.8), 3.0), vane2 = mix(.25, 1.2, smoothstep(-.3, .7, x * (r1 > .5 ? 1. : -1.))), endOf = smoothstep(.80, 1., v);
        c += near * (quill ? 1. : .35) * mix(.10, 1., a1) * (gold * t1 * own2 * streak * vane2 * (1. - .5 * shaft) * mix(1.55, 2.0, late) + mix(gold, vec3(1., .33, .11), .5) * (endOf * endOf * .62 * own2 + rim * .55 * smoothstep(.35, .9, v)) * (.35 + .9 * st)); }
    if (!wingy && (what < 12.5)) { float near = closeBy(u.a.w); c *= mix(1., mix(.16, .62, r2 * r2) * mix(.55, 1.3, smoothstep(.55, 1., v)), near); c += fire(.30) * near * rim * smoothstep(.55, 1., v) * r3 * r3; } // its body is dark against the light, only seams are seen
    // In a hall of white light.
    float along = s < 0. ? -1. - s : s, strand = vn1(along * 46. + (st - .5) * .5) * .6 + .4 * vn1(q * .35 + seed * 31.); // threads of fire run back over the wing, dark between them
    float low = smoothstep(.05, .80, v), lies = smoothstep(.0, .30, 1. - ax); // pale and faintly violet, darker where the next one lies over it, the shaft and the barbs seen; warm light still runs through
    float glide = vn2(vec2(along * 26. + ax * 1.3 + seed * .8, v * 1.3 - u.a.w * .32)), golden = smoothstep(127.6, 129., u.a.w) * smoothstep(135., 134., u.a.w), warm = smoothstep(mix(.54, .30, golden), mix(.82, .62, golden), glide), cool = smoothstep(.46, .20, glide) * (1. - .85 * golden), far = mix(.35, 1., smoothstep(.10, .55, place)); // as the close-ups show it (56 .. 61 s): lilac, with rose fire and pale blue light running out along the long ones
    vec3 white = mix(vec3(.040, .024, .058), vec3(.46, .262, .350), low * (.45 + .55 * smoothstep(-.2, .9, n.y))) * (.26 + 1.18 * fine) * (1. - .38 * shaft) * mix(.55, 1., lies) * mix(.72, 1.18, r3) + vec3(.70, .36, .40) * rim * .45 * low
        + (vec3(1.05, .345, .150) * warm * mix(.55, 1.9, strand) + vec3(.30, .20, .42) * cool * .75 + vec3(1.0, .52, .36) * smoothstep(.60, .92, strand)) * far * smoothstep(.12, .6, v) * (.45 + .80 * fine) * (quill ? 1.15 : .50);
    { // Over the hall, as the fixed camera shows it (55 .. 64 s, 128 .. 135 s): the small feathers in front a dusky mauve, and through the long ones the same orange fire as everywhere runs up from their ends, dark between its streaks. Nothing in it is white.
        float hall = max(smoothstep(52., 54., u.a.w) * (1. - smoothstep(66., 68., u.a.w)), golden), lum = dot(white, vec3(.4, .4, .2)), run3 = vn2(vec2(along * 23. + seed * 1.3, v * 1.7 - u.a.w * .7)), run4 = vn2(vec2(along * 150. + ax * 2.1 + seed * 5., v * 2.3 - u.a.w * 1.1));
        vec3 dusk = mix(vec3(.070, .036, .056), vec3(.190, .098, .128), smoothstep(-.2, .9, n.y)) * (.30 + 1.05 * fine) * mix(.30, 1., low) * mix(.62, 1.15, r3) * (1. - .35 * shaft) + vec3(.50, .20, .13) * rim * .45 * low;
        if (wingy) { float up2 = smoothstep(.16, .86, v + .22 * (run3 - .5)), burn = up2 * (.03 + 1.25 * pow(run3, 2.6) + 2.3 * pow(run4, 3.6)) * (.30 + 1.05 * fine) * mix(.60, 1.35, far) * (quill ? 1. : .42) * mix(1., 1.35, golden);
            dusk = dusk * (1. - .45 * up2) + burn * mix(vec3(1., .20, .070), vec3(1.08, .47, .27), smoothstep(.30, 1.15, burn)); }
        white = mix(white, dusk, hall); }
    if (!wingy) white = vec3(.150, .058, .066) * (.35 + 1.05 * fine) * mix(.35, 1., low) + vec3(.45, .14, .07) * rim * .30 * low; // its body the same dusk, seams of fire in it
    c = mix(c, white * (quill ? 1. : .92), now.y * smoothstep(48., 50.5, u.a.w) * (what > 12.5 && what < 13.5 && u.a.w < 56. ? .10 : what > 9.5 ? mix(.12, .92, smoothstep(53.5, 56., u.a.w)) : .97));
    if (what > 12.5 && what < 13.5) c = mix(c, (vec3(.024, .015, .024) + vec3(.21, .125, .135) * pow(smoothstep(.1, 1., v), 1.6) * smoothstep(-.2, .9, n.y * .5 + .4)) * (.30 + 1.35 * fine) * (1. - .65 * shaft) + fire(.55) * rim * (.3 + .7 * st), smoothstep(52.6, 54., u.a.w) * smoothstep(55.8, 55.4, u.a.w)); // over the hall: brown, the light behind it, barbs and shaft seen, the edges burning
    // Slits where barbs have parted, and notches in the small ones.
    c = mix(c * vec3(.42, .62, 1.25) * .75, c, smoothstep(2.6, 4.2, u.a.w)); // by the head only the blue sky lights it
    float gap = kind.y > 5. ? .50 * smoothstep(.86, .95, vn1(q * .9 + seed * 57. + side)) * smoothstep(.22, .5, v) * smoothstep(1., .9, v) : 0., cut = clamp((1. - gap - ax) / max(fwidth(ax), 1e-4) + .5, 0., 1.);
    if (gap > .02 && cut < .5) discard;
    o = vec4(c * u.near.y, 1);
}
