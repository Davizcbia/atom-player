// The light on the cloth: a white lamp behind us on the left's far side, the warm glow of the sky behind the slab that one sees mirrored where one looks along it, and the fire.
vec3 lamps(vec3 p, vec3 n, vec3 v, float white, bool under)
{
    vec3 own = mix(vec3(.030, .021, .021), vec3(.60, .585, .61), white) * (1. - .45 * smoothstep(66., 70.5, u.clock.x)), c;
    /* once the hole is wide: the side towards us goes dark, and the light stands on the inner wall */
    float late = smoothstep(55., 63., u.clock.x); vec2 off = p.xz / max(length(p.xz), 1e-4); float inner = smoothstep(.02, .40, -dot(n.xz, off)), front = smoothstep(-.05, .45, dot(n.xz, off)) * smoothstep(-.45, .55, off.y);
    own = mix(own, own * .17 + vec3(.004), late * front * .9); own = mix(own, own * mix(.35, 1., white), late);
    vec3 f = vec3(0., u.Z.w + .06, 0.) - p; float d2 = dot(f, f), wrap = max(0., (dot(n, f) / sqrt(d2 + 1e-5) + .08) / 1.08);
    float lee = smoothstep(u.hole.y * 2.6, u.hole.y * 1.1, length(p.xz)); wrap *= mix(max(0., dot(n, normalize(vec3(-p.x, .15, -p.z)))) * .8, 1., lee); vec3 fire = mix(vec3(1., .82, .68), vec3(1., .88, .74), exp(-d2 * 2.5)) * mix(wrap, wrap * wrap * wrap * 2.2, smoothstep(58., 66., u.clock.x)) / (d2 + .035 + .10 * smoothstep(58., 66., u.clock.x)) * .16 * u.lamp.w; fire *= 1. - .78 * smoothstep(63., 66., u.clock.x) * smoothstep(-.25, .45, off.x + .35 * off.y);
    if (under) { // seen from below: only the fire behind it shines through
        float t = exp(-d2 * 3.2) * u.more.w; float side = 1. - abs(dot(n, v)); return own * .05 + vec3(.50, .19, .155) * t * (.16 + .84 * white) * (.25 + .75 * side) + own * fire * .25;
    }
    vec3 k = normalize(vec3(-.78, .30, -.55)); float a = max(0., dot(n, k)), nv = max(dot(n, v), 0.);
    c = own * (vec3(1.02, 1., .99) * u.lamp.x * a * a * 2.1 + vec3(.092, .090, .108) * u.lamp.y * (.55 + .45 * n.y) + fire);
    { float b = max(dot(n, normalize(vec3(.82, .52, .10))), 0.); c += vec3(1., .97, .95) * white * white * inner * late * b * b * b * 1.5 * smoothstep(72., 69.5, u.clock.x) * smoothstep(1.05, .35, length(p.xz)); }
    { // the arm on the right stands in the light, first all of it down to the hole, later only outside; the rolled edge on the left shows its warm outside
        float t = u.clock.x, d = length(p.xz), arm = smoothstep(.10, .65, off.x + .15 * off.y) * smoothstep(0., .25, d - mix(.18, .80, smoothstep(63., 66., t))) * smoothstep(56., 61.5, t) * smoothstep(70.6, 68.6, t);
        c += vec3(.98, .97, 1.) * arm * (white * white * .62 + .004) * (.55 + .45 * n.y);
        float a1 = max(dot(n, normalize(vec3(-.90, .12, .30))), 0.); c += vec3(1., .60, .55) * 1.5 * a1 * a1 * a1 * a1 * smoothstep(.2, .7, -off.x) * (1. - inner) * smoothstep(64., 66.5, t) * smoothstep(71.2, 70., t) * (.10 + .55 * white); }
    vec3 r = reflect(-v, n); float low = exp(-max(r.y - .02, 0.) * max(r.y - .02, 0.) / .055) * smoothstep(-.35, .75, -r.z) * smoothstep(-.35, .10, r.y), fr = .02 + 1.1 * pow(1. - nv, 3.2);
    c += vec3(1., .69, .60) * low * fr * u.lamp.z * (.42 + .58 * white);
    vec3 h = normalize(k + v); c += vec3(.95, .93, .95) * pow(max(dot(n, h), 0.), 26.) * .10 * u.lamp.x * (.25 + .75 * white);
    return c;
}
