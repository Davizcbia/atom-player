#version 440
#extension GL_GOOGLE_include_directive : require
// Skin, cloth, leather and hair of the two of the beginning; The light stands behind them, to the right and in the white wing; before them it is dim.
layout(location = 0) in vec3 pos;
layout(location = 1) in vec3 out1;
layout(location = 2) in vec3 rest;
layout(location = 3) in vec2 free;
layout(location = 4) flat in float stuff;
layout(location = 0) out vec4 o;
#include "ph_pose.glsl"
#include "dw_now.glsl"
float seam(float x, float wide) { float f = fwidth(x) + 1e-5; return smoothstep(1.4, .2, abs(x) / max(wide, f)) * min(1., 1.4 * wide / f); } // a line where x is nought
float vn3(vec3 p) { vec3 i = floor(p), f = fract(p); f = f * f * (3. - 2. * f); vec2 a = i.xy + i.z * vec2(37., 17.), b = a + vec2(37., 17.); return mix(mix(mix(h21(a), h21(a + vec2(1, 0)), f.x), mix(h21(a + vec2(0, 1)), h21(a + vec2(1, 1)), f.x), f.y), mix(mix(h21(b), h21(b + vec2(1, 0)), f.x), mix(h21(b + vec2(0, 1)), h21(b + vec2(1, 1)), f.x), f.y), f.z); }
void main()
{
    float T = u.a.w, F = flood(T), open = free.x, reach = free.y, H = 0., shine = 0., rough = .5, comb = 1.; int s = int(stuff + .5); vec3 r = rest, n = normalize(out1), base, eye = vec3(0, 0, 1);
    if (dot(n, eye) < 0.) n = -n;
    float around = atan(r.x, r.z - .1), dec = length(vec2(fwidth(r.y), fwidth(around) * .8)), fine = smoothstep(.30, .08, dec), cut = smoothstep(.022, .008, dec); // how much of a decimetre one point of the screen covers
    vec3 seamC = vec3(1.);
    if (s <= 1) { // skin
        base = s == 0 ? vec3(.58, .40, .31) : vec3(.24, .135, .092); shine = .16; rough = .42;
        if (r.y > 5.4) { // the face
            float side = abs(r.x), lid = length(vec2((side - .335) * 1.0, (r.y - 6.97) * 1.75)), lash = seam(r.y - 6.90 + .10 * (side - .34) * (side - .34) * 6., .018) * smoothstep(.19, .15, abs(side - .335)) * step(1., r.z), brow = smoothstep(.050, .020, abs(r.y - 7.17 + .5 * (side - .36) * (side - .36))) * smoothstep(.10, .20, side) * smoothstep(.62, .50, side) * step(1., r.z), lip = smoothstep(.085, .05, abs(r.y - 6.33)) * smoothstep(.26, .20, side) * step(1.25, r.z);
            base = mix(base, base * vec3(.80, .66, .62), .5 * smoothstep(.24, .12, lid) * step(1., r.z)); base = mix(base, vec3(.02, .014, .012), lash * .8); base = mix(base, s == 0 ? vec3(.30, .22, .15) : vec3(.02), brow * .40); base = mix(base, base * vec3(.80, .60, .58), lip);
            if (s == 0) { float in1 = r.y - 6.40 - .55 * smoothstep(.6, 1.45, r.z) - .10 * sin(r.z * 2.2), shaved = smoothstep(-.10, .25, in1) * smoothstep(1.36, 1.18, r.z); float grain = vn2(vec2(around * 60., r.y * 22.)); base = mix(base, vec3(.74, .68, .60) * (.78 + .40 * grain), shaved * .88); } // the sides are cut short
        }
    } else if (s == 2) { base = vec3(.05); shine = .8; rough = .1; }
    else if (s == 3 || s == 4) { // hair: r.x round, r.y along, r.z which one - or the cap over the skull
        float line = r.y > 6.5 && abs(r.x) < 1. && r.z < 1.6 ? vn2(vec2(atan(r.x, max(.05, r.y - 6.9)) * 24. + 2. * vn2(r.xz * 3.), r.z * 2.2)) * .7 + .3 * vn2(vec2(atan(r.x, max(.05, r.y - 6.9)) * 60., r.z * 3.)) : r.z > 190. ? .15 + .75 * vn2(vec2(r.x * 34. + r.z * 7., r.y * .5)) : .30 + .50 * h11(r.z * 7.3);
        comb = .78 + .40 * line; base = s == 3 ? vec3(.68, .63, .54) * comb : vec3(.020, .015, .013) * comb; shine = s == 3 ? .55 : r.z > 1.5 ? 2.6 : .5; rough = s == 4 && r.z > 1.5 ? .18 : .30; H = .0035 * line * fine;
    } else if (s == 5) { // the ribbed top
        base = vec3(.50, .49, .50); bool neck = r.y > 5.35, sleeve = abs(r.x) > 1.75; float down = (abs(r.x) - 1.55) * .67 + (4.56 - r.y) * .74;
        if (neck) base = mix(base * .72, vec3(.62), seam(fract(around * 2.6) - .5, .07) * .9);
        float yoke = r.y - 4.62 - .30 * abs(r.x), piping = max(seam(yoke, .055), max(sleeve ? seam(down - 1.30, .05) : 0., sleeve ? seam(r.z - .28, .022) : seam(r.y - 2.95 - .25 * abs(r.x), .022))); H += .02 * piping; base = mix(base, vec3(.80, .81, .84), piping * .75); base *= yoke > 0. && !neck ? 1.25 : 1.;
        if (!neck && !sleeve && r.y < 2.0) { base *= .80; H += .012 * seam(abs(around) - 1.1, .03); }
    } else if (s == 6) { // cargo trousers
        base = vec3(.44, .44, .47); float leg = atan(abs(r.x) - 1.2, r.z - .3), pocket = max(abs(leg - 1.2) / .62, abs(r.y + 2.35) / .85), flap = step(abs(leg - 1.2), .66) * smoothstep(.02, 0., abs(r.y + 1.62)); H = .022 * smoothstep(1.02, .97, pocket) + .018 * step(abs(leg - 1.2), .66) * step(-1.95, r.y) * step(r.y, -1.52);
        H += .010 * vn3(r * vec3(5., 9., 5.)) * fine; float line = max(seam(leg - 1.57, .03) * step(r.y, .3), max(seam(r.y + 5.35, .02), seam(leg + .1, .025) * step(r.y, -4.95))); H -= .012 * line * cut; base *= 1. - .35 * line; if (r.y < -4.55) base *= .86;
    } else if (s == 7) { // white leather
        base = vec3(.60, .61, .64); shine = .35; rough = .35; bool boot = r.y < -4.; float line = boot ? seam(r.y + 8.02, .035) : seam(r.y - .75, .02); H = -.016 * line * cut; base *= 1. - .45 * line; if (boot) { float lace = abs(fract(r.y * 2.6) - .5) * 2.; base *= 1. - .30 * smoothstep(.62, .80, lace) * smoothstep(.30, .55, r.z) * smoothstep(1.25, .95, r.z) * smoothstep(-7.75, -7.55, r.y) * fine; }
    } else if (s == 8 || s == 9) { // black leather: panels, straps, plates of metal
        base = vec3(.016, .0155, .0175); shine = s == 8 ? 1. : .25; rough = s == 8 ? .34 : .6; float side = r.x > 0. ? 1. : -1., leg = atan(abs(r.x) - 1.2, r.z - .3); H = .006 * vn3(r * 9.) * fine;
        if (s == 8) {
            float line = 0.; if (r.y > .95) line = max(max(seam(abs(r.x) - .42 - .10 * r.y * .2, .018), seam(abs(r.x) - .98, .018)), max(seam(r.x, .02), seam(r.y - 4.1 - .3 * abs(r.x), .018))); else if (r.y < .52 && r.y > -5.5) line = max(seam(leg - 1.5, .02), max(seam(r.x, .02) * step(-.9, r.y), seam(r.y + .55 + .3 * abs(r.x), .02) * step(r.z, .1)));
            H -= .014 * line * cut; base *= 1. - .5 * line; H += .010 * step(.95, r.y) * step(r.y, 4.) * smoothstep(.3, .5, abs(fract(r.y * 1.5) - .5)) * step(.5, abs(r.x));
            if (r.x > 0. && r.y < .5 && r.y > -3.3) { float strip = smoothstep(.19, .15, abs(leg - .10 - .05 * r.y)); base = mix(base, vec3(.25, .25, .26), strip * .9); H += .02 * strip; } // a pale strip down the front of the left leg
            bool belt = r.y < .95 && r.y > .52, strap = r.x > 0. ? (abs(r.y + 1.82) < .13 || abs(r.y + 3.45) < .10) : (abs(r.y + 2.8) < .10 || abs(r.y + 3.2) < .10), cuff = abs(r.y + 5.67) < .18 || abs(r.y + 6.52) < .13 || abs(r.y + 7.17) < .13;
            float a = r.y < 0. ? atan(r.x - side * 1.35, r.z - .3) : around, plate = belt ? step(.16, fract(a * 1.55 + .1)) * smoothstep(.17, .14, abs(r.y - .735)) * step(.1, r.z) : strap || cuff ? smoothstep(.15, .11, abs(a - .10 * side)) * .9 : 0.;
            float trim = strap || cuff ? max(seam(r.y + (cuff ? (r.y > -6. ? 5.50 : r.y > -6.8 ? 6.40 : 7.05) : r.x > 0. ? (r.y > -2.5 ? 1.70 : 3.36) : (r.y > -3. ? 2.71 : 3.11)), .035), 0.) * smoothstep(.45, .75, vn2(vec2(a * 3., r.y * .3 + side))) : 0.; shine += 3. * trim; base += .30 * trim;
            if (belt || strap || cuff) { base *= mix(.7, 1., trim); rough = .28; H += .01 * plate; } base = mix(base, vec3(.24, .245, .26), plate); shine += plate * .8;
            if (r.y < -8.04) { base *= .6; shine = .15; }
        }
    } else { base = vec3(.62, .63, .66); shine = .9; rough = .25; }
    { // the fine relief, from how high the surface stands (decimetres)
        const float DM = .0585; vec3 px = dFdx(pos), py = dFdy(pos); float hx = dFdx(H) * DM, hy = dFdy(H) * DM; vec3 a = cross(py, n), b = cross(n, px); float d = dot(px, a); vec3 g = sign(d) * (hx * a + hy * b); n = normalize(abs(d) * n - clamp(g, -1.2 * abs(d), 1.2 * abs(d)));
    }
    float face = max(0., dot(n, eye)), graze = 1. - face; const vec3 RIGHT = normalize(vec3(.80, .34, -.30)), LEFT = normalize(vec3(-.80, .26, -.42)), FRONT = normalize(vec3(-.30, .62, .72));
    float right = max(0., dot(n, RIGHT) * .92 + .08) * mix(.12, 1., reach), left = max(0., dot(n, LEFT)) * open, front = max(0., dot(n, FRONT) * .75 + .25) * open * mix(.22, 1.10, smoothstep(-.14, .36, pos.y)), back = pow(graze, 3.) * open;
    vec3 white = vec3(.93, .97, 1.08), light = base * (white * (1.9 * right + .85 * left) + vec3(1., .90, .84) * front * front * .135 + vec3(.022, .018, .019) * open);
    vec3 h1 = normalize(RIGHT + eye), h2 = normalize(LEFT + eye), h3 = normalize(vec3(-.10, .85, .40) + eye); float pw = mix(90., 7., rough);
    light += shine * white * (pow(max(0., dot(n, h1)), pw) * 1.1 * mix(.15, 1., reach) + pow(max(0., dot(n, h2)), pw) * .45 * open + pow(max(0., dot(n, h3)), pw) * .20 * open) * (s == 8 || s == 9 ? .30 : .35) + white * back * (s == 8 || s == 9 || s == 4 ? .10 : .42) * (.35 + .65 * max(reach, .4 * smoothstep(.2, -.6, n.x)));
    // The ribbons shine on them.
    vec2 q = pos.xy - vec2(.03, -.05); float by = exp(-dot(q * vec2(1.6, .8), q * vec2(1.6, .8)) / .12); light += (base + .02) * vec3(1., .33, .22) * F * by * (.55 + 1.3 * graze) * (.4 + .6 * open) * 1.5 + vec3(1., .42, .30) * F * F * by * .10;
    light += gather(pos.xy, T) * mix(.42, 1.1, smoothstep(-45.5, -41.5, T)); // it stands before them too
    o = vec4(whiteOf(light * w.couple.w, T), 1.);
}
