#version 440
#extension GL_GOOGLE_include_directive : require
// The second easter egg: one feather of the bird (Bird.h says what the numbers are), bent along its length. Long ones in 24 pieces, small ones in 9.
layout(location = 0) in vec4 iA;
layout(location = 1) in vec4 iB;
layout(location = 2) in vec4 iC;
layout(location = 3) in vec4 iD; // seed, shade, heat, how pointed
layout(location = 0) out vec2 vu;           // across (the leading vane above 0), along
layout(location = 1) out vec4 look;         // shade, heat, seed, where on the wing (long feathers), below -1 the small ones: -1 less where they are on it; -1 elsewhere
layout(location = 2) out vec3 nor;
layout(location = 3) out vec3 pos;
layout(location = 5) flat out vec3 now;     // of the bird at this moment: Pose.w.z, .w.w, .warm
layout(location = 4) flat out vec4 kind;    // what it is, how many times longer than half its width, half its width, on which face
#include "ph_pose.glsl"
void main()
{
    float what = iA.w, len = iB.w, wid = iC.w; bool wingy = what < 3.5, isLong = what < .5 || (what > 2.5 && wingy) || (what > .5 && what < 1.5 && len > .11); float N = isLong ? 24. : 9.;
    int c = gl_VertexIndex % 6, k = gl_VertexIndex / 6; float v = float(k + ((c == 1 || c == 2 || c == 4) ? 1 : 0)) / N, x = (c == 0 || c == 1 || c == 3) ? -1. : 1.;
    v = 1. - pow(1. - min(v, 1.), 1.7); // finer towards the tip
    Pose P = poseAt(u.a.w); now = vec3(P.w.zw, P.warm); vec3 root, dir, up, in1 = vec3(0); float curl = 0., flex = 0., seed = iD.x, beat = P.w.x * 6.2831853, hand = 0., lead = 1.;
    if (what < .5) {
        hand=smoothstep(.24,.46,iA.y);
        primaryPose(P,iA,iB,iC,seed,u.a.w,v,root,dir,up,in1,curl,flex);
    } else if (wingy) {
        vec3 al, n, back; wing(P, iA.x, iA.y, root, al, n, back); hand = smoothstep(.24, .46, iA.y);
        float f = iB.x; f = mix(f, f * .88 + .06, P.g.y); f *= 1. - .40 * clamp(P.w.y, 0., 1.) * hand; // it closes like a fan when the wing is drawn in
        float C = cos(f), S = sin(f); dir = back * C + al * S; in1 = back * S - al * C; up = n;
        root += back * iA.z + n * iB.y + (what > .5 && what < 1.5 ? dir * iC.z : vec3(0));
        dir = normalize(dir - n * clamp(iB.y * .22 / max(len, .03), -.30, .30) + n * .030 * sin(beat + iC.y * 6. + seed * 6.) * P.amp * step(-.5, iC.y));
        curl = iB.z + (what < .5 ? .05 * (seed - .5) + .040 * sin(beat + iC.y * 5.) * hand : 0.); flex = P.b.w * (.12 + .55 * smoothstep(.30, .50, iA.y)) * (.82 + .36 * seed) * (what < .5 ? 1. : .55 * smoothstep(.03, .14, len));
        if (what < 1.5) flex += (.020 + .035 * hand) * sin(u.a.w * (6. + 5. * seed) + seed * 50. + iC.y * 9.) * smoothstep(.05, .20, len) * P.g.z; // the air makes them tremble, each in its own time
        if (what > 1.5 && what < 2.5) { float face = iC.x, turnIn = .02 + .06 * iC.z; up = normalize(n * face - back * (.35 + .5 * iC.z)); dir = normalize(back * C + al * S + n * face * turnIn); in1 = -n * face; curl = turnIn * .8; }
    } else {
        root = iA.xyz; dir = iB.xyz; up = iC.xyz; if (abs(iD.w - .333) < .002) { float is = smoothstep(2.5, 3.1, u.a.w) * (1. - smoothstep(8.5, 10., u.a.w)); len *= is; wid *= is; } if (abs(iD.w - .507) < .002) len *= .45 * smoothstep(1.6, 2.1, u.a.w) * mix(1., 1.6, smoothstep(2.4, 3.2, u.a.w)) * (1. - smoothstep(8., 9., u.a.w));
        if (what > 15.5 && what < 16.5) { float s = sign(root.x); root.x -= s; legPose(P, s, root, dir, up); }
        else {
            if (what > 10.5 && what < 11.5) { dir.z -= (.06 + .14 * seed) * P.g.z; float k = opening(u.a.w), z2 = closeBy(u.a.w); if (iA.y > .001) { len *= 1. - .62 * z2; wid *= 1. - .35 * z2; z2 = 0.; } /* over the thin stalk of its tail hardly any lie */ len *= 1. + .10 * z2; wid *= 1. + .45 * z2; dir = normalize(dir + vec3(sign(iA.x) * .34 * z2 * (1. - .6 * seed), .12 * z2, 0.)); len *= 1. - .20 * k; wid *= 1. + .80 * k; dir = normalize(dir - vec3(0, .10 * k, .40 * k * (seed + .2))); } // the quills lie back in flight
            if (what < 10.5 || (what > 11.5 && what < 12.5)) { float z3 = closeBy(u.a.w); len *= 1. + (.10 + .55 * seed * seed) * z3; wid *= 1. - .18 * z3; dir = normalize(dir + z3 * (vec3(fract(seed * 17.3) - .5, 0., 0.) * .45 + up * (.02 + .14 * fract(seed * 5.7)))); } // seen close by they lie loosely, no two the same way
            if (what > 12.5 && what < 13.5) { dir = xz(dir, atan(dir.x, -dir.z) * (.10 * P.g.z + u.fire.y - .12 * (1. - smoothstep(8.6, 10., u.a.w)))); { float shut = 1. - .75 * smoothstep(7.9, 8.4, u.a.w) - .25 * smoothstep(9., 10., u.a.w); len *= 1. - .66 * shut; wid *= 1. - .40 * shut; } /* before it flies the fan is a small shut one */ float a0 = atan(iB.x, -iB.z), big = smoothstep(.09, .22, len), few = smoothstep(52.9, 54.0, u.a.w) * smoothstep(55.6, 55.2, u.a.w); { float small = smoothstep(229., 230.5, u.a.w) * smoothstep(236., 234., u.a.w) * .36 + smoothstep(39.5, 40.5, u.a.w) * smoothstep(43., 42., u.a.w) * .20; len *= 1. - small; wid *= 1. - small; } bool first = abs(iA.y) < 1e-5; len *= 1. + u.fire.x * mix(.20, .75, big); wid *= 1. + u.fire.x * mix(.20, .55, big); 
                if (few > 0.) { // two broad ones stand apart, beside them shorter and shorter ones, a tuft at the foot
                    const vec3 kFew[8] = vec3[8](vec3(-1.08, .40, .085), vec3(-.74, .62, .100), vec3(-.40, 1.00, .118), vec3(-.17, .34, .10), vec3(.09, 1.14, .108), vec3(.36, .82, .092), vec3(.62, .60, .085), vec3(.90, .46, .085)); // how far aside, how long, how wide for that
                    if (first) { vec3 k = kFew[clamp(int((a0 / .56 + 1.) * 4.), 0, 7)]; float a = atan(dir.x, -dir.z), l = .355 * k.y; dir = xz(dir, few * (k.x - a)); len = mix(len, l, few); wid = mix(wid, l * k.z, few); curl = .22 * few * sign(k.x) * step(.2, abs(k.x)); in1 = vec3(1); }
                    else len *= mix(1., mix(.62, .40, big), few);
                } } // over the hall a few large leaves are left of it // the fan opens in flight, widest where it passes close over us
            if (what < 10.5 || (what > 14.5 && what < 15.5)) dir = normalize(dir + up * .75 * mix(1., .10, smoothstep(2.7, 3.3, u.a.w)) * u.c.z * max(0., -up.y) * smoothstep(.02, .06, root.z) * smoothstep(.110, .090, root.z)); // at the throat of a bent neck they stand off
            if (what > 13.5 && what < 14.5 && iD.w > .8) dir = normalize(dir - up * dot(dir, up) * .90 * (1. - smoothstep(2.6, 4.6, u.a.w))); // the crest rises
            if (what < 10.5 || (what > 14.5 && what < 15.5)) { root = breast(P, root); float on = hangs(P) * (what > 14. ? mix(-.10, 1., smoothstep(.30, -.30, iC.y)) : smoothstep(-.02, .05, root.z)); len *= 1. + (what > 14. ? .55 : .25) * on; wid *= max(.62, 1. + (what > 14. ? 2.6 : 1.0) * on); root += up * (what > 14. ? .007 : .003) * on; dir = normalize(dir + up * (what > 14. ? .16 : .06) * on); }
            if (what > 13.5 && what < 14.5) { float more = P.h.x * (iD.w > .9 ? mix(1.55, 1., smoothstep(3.6, 5., u.a.w)) + .16 * smoothstep(4.5, 5.6, u.a.w) * (1. - smoothstep(7.6, 8.2, u.a.w)) : 1.); len *= more; wid *= P.h.x * mix(1., more / P.h.x, .5); } if (what > 13.5 && what < 14.5) { float low = smoothstep(-.004, -.034, iA.y) * hangs(P); len *= 1. + 1.3 * low; wid *= 1. + 1.5 * low; } // below the chin it is as feathered as the breast
            if (what < 10.5 && iC.y > .2) { float flat1 = opening(u.a.w) * smoothstep(.2, .7, iC.y); len *= 1. - .50 * flat1; wid *= 1. - .10 * flat1; root.y -= .010 * flat1; } // its back lies smooth behind the head
            if (what > 13.5 && what < 14.5 && iD.w > .9) dir = normalize(dir + up * 1.5 * smoothstep(4.7, 6.1, u.a.w) * hangs(P)); // it stands all round its head when it is about to go
            tailPose(P, root, dir, up); neckPose(P, root, dir, up); if (what > 12.5 && what < 13.5) in1 = in1.x > .5 ? normalize(cross(dir, up)) * -1. : vec3(0);
            if (what > 14.5 && what < 15.5 && u.c.w > 0.) { vec3 down = turn(vec4(-P.q.xyz, P.q.w), vec3(0, -1, 0)); down -= up * dot(down, up) * .75; dir = normalize(mix(dir, normalize(down), .72 * min(u.c.w, .8) * mix(1., smoothstep(.35, -.15, iC.y), smoothstep(1.2, 1.9, u.a.w)))); } // while it stands they hang over its breast
        }
    }
    if (isLong && wingy) wid *= 1. + .42 * opening(u.a.w); // broad vanes that overlap
    if (what > 2.5 && wingy) len *= 1. - .62 * opening(u.a.w); // the thumb's feathers lie close to the wing
    if (wingy) { float in2 = closeBy(u.a.w) * (1. - smoothstep(.05, .22, iA.y)); len *= 1. - .30 * in2 * smoothstep(.06, .14, len); len *= 1. - .10 * closeBy(u.a.w) * smoothstep(.20, .42, iA.y) * smoothstep(.06, .14, len); }
    if (wingy) { float near = opening(u.a.w) * (1. - smoothstep(.06, .27, iA.y)); len *= 1. - .42 * near * smoothstep(.06, .14, len); } // next to the body the wing is narrow, the sky shows between them
    // A wave travels down the tail after each stroke. The longest
    // central streamers lag and the outer vanes fan out to steer.
    float passing=followThrough(u.a.w);
    if (what > 12.5 && what < 13.5) {
        float trail=passing*smoothstep(.10,.37,len);
        float lag=beat-1.3-3.5*len-1.5*v;
        dir=yz(dir,trail*(.13*sin(lag)*P.amp+.17*P.r.y));
        dir=xz(dir,trail*(.075*sin(lag-.9)+.31*P.r.x));
    }
    dir = normalize(dir); vec3 side = normalize(cross(up, dir)); up = normalize(cross(dir, side));
    float over = closeBy(u.a.w); if (isLong && wingy) wid *= mix(1. - .24 * over, 1. + 1.05 * over, smoothstep(.08, .26, iA.y)); // the innermost ones are slender and pointed
    float sharp = isLong && wingy ? mix(mix(iD.w, .58, .75 * opening(u.a.w)), .34, over * mix(1., .72, smoothstep(.30, .50, iA.y))) : iD.w, from = mix(.88, .42, sharp), e = max(0., v - from) / (1. - from), w = mix(.10, 1., smoothstep(-.04, .40, v)) * mix(sqrt(max(0., 1. - e * e)), pow(max(0., 1. - pow(e, 1.7)), .9), smoothstep(.15, .85, sharp));
    if (what < .5 || (what > 2.5 && wingy)) { // a narrow vane in front, a broad one behind; the outer ones step in halfway
        lead = sign(dot(side, -in1)); float front = step(0., x * lead); w *= mix(mix(1.10, .74, hand * smoothstep(.40, .58, v)), mix(.66, .50, hand * smoothstep(.36, .50, v)), front);
    }
    if (what > 16.5) w = 1. - v; // a bristle
    vec3 p = onFeather(root, dir, up, in1, len, v, curl, flex) + side * x * wid * w;
    p += up * (wid * (wingy ? .12 : .26) * (1. - x * x * w * w) - (wingy ? .03 : .10) * len * v * v + (wingy ? wid * .16 * x * w * sign(dot(side, -in1)) * smoothstep(0., .2, v) : 0.)); // each lies with one edge under its neighbour
    nor = normalize(up + side * x * .50 - dir * .22 * v); vu = vec2(x * lead, v);
    if (!wingy) p = slight(p, u.a.w, what > 15.5 && what < 16.5); vec3 q = turn(P.q, p) + P.p; look = vec4(iD.y, iD.z, seed, what < .5 ? iC.y : wingy ? -1. - 2. * iA.y : -1.); nor = turn(P.q, nor); pos = q; kind = vec4(what, len / max(wid, 1e-4), wid, wingy ? iC.x : what > 13.5 && what < 14.5 ? smoothstep(-.004, -.034, iA.y) * hangs(P) : 0.);
    gl_Position = q.z < u.near.x || (what > 15.5 && what < 16.5 && P.g.z > .97) ? vec4(0, 0, -1, 1) : onto(q);
    // The feathers of a wing lie on one another like tiles. Each bends and trembles in its own way, so by their true places they cut through one another all the time: what hides what
    // is told by an even wing instead (no two bend differently), with a step between the rows and a small one from each feather to the next.
    if (what < 2.5 && gl_Position.z > 0.) {
        vec3 b0, al0, n0, bk0; wing(P, iA.x, iA.y, b0, al0, n0, bk0); float far = 0.;
        if (what < 1.5) {
            float f0 = mix(iB.x, iB.x * .88 + .06, P.g.y) * (1. - .40 * clamp(P.w.y, 0., 1.) * hand), on = len * v + (what > .5 ? iC.z : 0.), d0 = on + iA.z; vec3 dir0 = bk0 * cos(f0) + al0 * sin(f0), side0 = normalize(cross(n0, dir0)); side0 *= sign(dot(side0, side) + 1e-6);
            vec3 even = b0 + bk0 * iA.z + dir0 * on + side0 * x * wid * w + n0 * (P.b.w * (.12 + .55 * smoothstep(.30, .50, iA.y)) * 3.3 * d0 * d0); far = (turn(P.q, even) + P.p).z;
        } else far = q.z;
        float seen = clamp(dot(turn(P.q, n0), normalize(-q)) * 16., -1., 1.), row = what > 1.5 ? .056 * sign(seen + 1e-6) : what < .5 ? (iB.y > .003 ? -.006 : 0.) : iB.y * 4.6 + .004 * iC.x;
        far -= seen * (row + .060 * iA.y) * smoothstep(.015, .09, iA.y); gl_Position.z = gl_Position.w * (1. - u.near.x / max(far, u.near.x * 1.01));
    }
}
