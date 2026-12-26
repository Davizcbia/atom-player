#version 440
layout(location = 0) in vec2 way;
layout(location = 1) in vec4 look;
layout(location = 2) in vec4 grain; // where in the noise; how much of it shows
layout(location = 3) in vec4 sun;   // which way the light stands in the noise, how strongly its folds are lit; 1: not a thread but a round head of cloud; 2: a spark; 3: a head of cumulus made of fleece; 4 and more: a band of it, the more the brighter
layout(location = 4) in vec3 night; // its colour where the light does not come
layout(location = 0) out vec4 o;
layout(binding = 5) uniform sampler3D noise;
vec4 at(vec3 q) { vec3 p = q * 64. - .5, i = floor(p), f = p - i; return textureLod(noise, (i + f * f * (3. - 2. * f) + .5) / 64., 0.); }
float hills(vec4 a, vec4 b, vec4 c) { return a.a * .36 + b.a * .22 + (1. - abs(2. * b.a - 1.)) * .12 + c.a * .12 + (1. - abs(2. * c.a - 1.)) * .08; }
vec2 fine(vec3 q, vec3 r) // the folds at q, as folds() in ph_cloud.frag; how much higher they are there than at r, but for the smallest. Both are looked up side by side: here waiting costs more than looking.
{
    vec4 a = at(q), a2 = at(r); q += (a.xyz - .5) * .034; r += (a2.xyz - .5) * .034;
    vec4 b = at(q * 2.03 + .37), b2 = at(r * 2.03 + .37); q += (b.xyz - .5) * .015; r += (b2.xyz - .5) * .015;
    vec4 c = at(q * 4.1 + .71), c2 = at(r * 4.1 + .71); float d = textureLod(noise, (q + (c.xyz - .5) * .0065) * 8.3 + .13, 0.).a, n = hills(a, b, c); return vec2(n + d * .10, n - hills(a2, b2, c2));
}
void main()
{
    float x = way.x, k = exp(-x * x * 3.6) - .0273, m = k; vec3 c = look.rgb;
    if (sun.w > 2.5) { // fleece: a soft shape torn by the wind at every scale. All patches of it are cut from the same cloud, so its billows run on from one into the next
        bool band = sun.w > 3.5; float value = band ? (sun.w - 4.) / .49 : 1.;
        vec3 q = grain.xyz, s1 = vec3(sun.xy, 0.); vec4 a = at(q), b = at((q += (a.xyz - .5) * .055) * 2.03 + .37), e = at((q += (b.xyz - .5) * .026) * 4.1 + .71), g = at((q += (e.xyz - .5) * .011) * 8.3 + .13), l = textureLod(noise, (q + (g.xyz - .5) * .005) * 16.9 + .53, 0.);
        vec2 d = vec2(band ? 0. : way.y * 2. - 1., x) * 1.75 + ((a.xy - .5) * 1.5 + (b.xy - .5) * .85 + (e.xy - .5) * .46 + ((g.xy - .5) * .26 + (l.xy - .5) * .12) * (band ? 1. : .35)) * grain.w * vec2(band ? 0. : 1., 1.); // the shape itself is carried off
        float r2 = dot(d, d), rim = smoothstep(1., .86, abs(x)) * (band ? 1. : smoothstep(0., .07, min(way.y, 1. - way.y))); k = exp(-r2 * 1.5) * rim;
        float up = (b.a - at(q * 2.03 + .37 + s1 * .016).a) * .50 + (e.a - at(q * 4.1 + .71 + s1 * .018).a) * .35, h = smoothstep(.25, .75, a.a * .34 + b.a * .30 + e.a * .20 + g.a * .10 + l.a * .06);
        vec3 r = (vec3(b.a, e.a, g.a) - .5) / vec3(.060, .080, .12); r = exp(-r * r); float ridge = r.x * .50 + r.y * .34 + r.z * .16; // thin bright shreds along its folds
        float clear = smoothstep(.45, 1.1, value), v = clamp(value * k * (mix(.50, .03, clear) + mix(.34, .86, clear) * h * mix(h, 1., .35) + up * sun.z * mix(.10, .24, clear) + ridge * .42 * h * smoothstep(.55, 1.05, value)), 0., 1.); m = smoothstep(.05, .60, k * (.50 + .75 * h));
        if (!band) { // a head of cumulus: a dome in the light of one side, its lumps carried off with it
            vec3 N = normalize(vec3(d, sqrt(max(.05, 1.5 - r2)))), L = normalize(vec3(sun.xy, .42)); float s = clamp(dot(N, L) * .74 + .20, 0., 1.);
            v = clamp(s * (.58 + .42 * h) + up * sun.z * .07 + smoothstep(.55, 1.15, r2) * smoothstep(.1, .8, dot(N, L)) * .28, 0., 1.); m = smoothstep(.10, .42, k * (.75 + .45 * h));
        }
        vec3 c1 = c * (c.r > c.b ? vec3(.36, .24, .22) : vec3(.05, .33, .72)), c2 = c * (c.r > c.b ? vec3(.82, .68, .58) : vec3(.45, .78, .92)); // in half light it is deeper in colour
        c = v < .30 ? mix(night, c1, smoothstep(0., .30, v)) : v < .62 ? mix(c1, c2, smoothstep(.30, .62, v)) : mix(c2, c * 1.25, smoothstep(.62, 1., v));
    } else if (sun.w > 1.5) { float y = way.y * 2. - 1.; m = exp(-(x * x + y * y) * 4.) - .0183; m = max(0., m); } // a spark: a spot, or a short stroke
    else if (grain.w > .01) { // cloud drawn out along the sheet it belongs to: its edges are eaten away by the noise, its folds lit from one side
        vec2 n = fine(grain.xyz, grain.xyz + vec3(sun.xy * .0085, 0.)); float h = clamp((n.x - .5) * 2.6 + .5, 0., 1.), lit = .46 + n.y * 1.12 * sun.z;
        if (sun.w > .5) {
            vec2 d = vec2(way.y * 2. - 1., x) * 1.02; float r = dot(d, d), z = sqrt(max(0., 1. - r)); k = max(0., 1. - r);
            lit += .62 * dot(vec3(d, z), normalize(vec3(sun.xy, .12))) - .20; m = smoothstep(0., .95, k * 1.45 - (1. - h) * mix(.3, .95, grain.w)) * smoothstep(0., .45, k);
        } else m = mix(k, smoothstep(0., .55, k * 1.35 - (1. - h) * .95) * (.35 + .85 * h), grain.w);
        lit = clamp(lit, 0., 1.); c = mix(c, mix(night, c, lit * lit * (3. - 2. * lit)) * (.86 + .22 * h), min(1., grain.w * 1.1));
    }
    o = vec4(c * m, min(1., look.a * m));
}
