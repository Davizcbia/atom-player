#version 440
// What must be sharp in two of the places, drawn as large as the window: balls and pipes of glass (ILLENIUM, 38:59), and
// lines from pole to pole with light running over them (55:11). Behind the subject, under the particles; see Stage::frame.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
layout(std140, binding = 0) uniform U {
    vec4 from;   // where everything runs to, on the screen; width / height; half the height of the view at distance 1
    vec4 what;   // shape, how much of it is there, how bright, time
    vec4 beat;   // the beat clock, bass, broad ribbons, how long since the last beat
    vec4 core;   // the ball of light: where, how strong, how large
    vec4 pal0;   // w: how far the music has carried us
    vec4 pal1;   // w: strength of the last beat
    vec4 pal2;   // w: how open the galaxies are
    vec4 eye, right, up, ahead; // w of eye: another number with every beat; of right: how much of the galaxies is lit; of up: how white; of ahead: the set of colours
    vec4 at0, at1;     // the galaxies: where, how large
    vec4 flat0, flat1; // the way their planes look; w: how high the floor is; which beat the last one was
    vec4 more;         // the beat before the last: how long ago, how strong; how long the place has been there; how far it is melted
    vec4 node[40], lamp[40]; // balls of light joined by rods: where, how large; their light
} u;

const float TAU = 6.28318;
float hash(float n) { return fract(sin(n * 91.3458) * 47453.5453); }
// The chances sim.comp and paint.comp take, where both must agree.
float hash_(float n) { return fract(sin(n * 127.1) * 43758.5453); }
vec3 hash3(float n) { return vec3(hash_(n), hash_(n + 17.3), hash_(n + 59.1)); }
float noise(float x) { float i = floor(x), f = fract(x); f = f * f * (3.0 - 2.0 * f); return mix(hash(i), hash(i + 1.0), f); }
float noise2(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float n = i.x + i.y * 57.0;
    return mix(mix(hash(n), hash(n + 1.0), f.x), mix(hash(n + 57.0), hash(n + 58.0), f.x), f.y);
}
vec3 full(vec3 c) { c /= max(max(c.r, max(c.g, c.b)), 0.15); return max(mix(vec3(dot(c, vec3(0.33))), c, 1.2), 0.0); } // a little fuller: much light washes it out

layout(std140, binding = 1) uniform S { vec4 share; } s_; // x: how much of the light belongs to this frame; y: the height in pixels

vec3 tinted(float n) // a grey one would only be a white flash: its place is taken by a neighbour of the first (also in paint.comp)
{
    vec3 near = full(u.pal0.rgb), c = full(n < 0.5 ? u.pal0.rgb : n < 1.5 ? u.pal1.rgb : u.pal2.rgb);
    if (n < 0.5) return near;
    float rich = max(c.r, max(c.g, c.b)) - min(c.r, min(c.g, c.b));
    return mix(near * 0.75 + (n < 1.5 ? near.gbr : near.brg) * 0.38, c, smoothstep(0.25, 0.55, rich));
}

const vec2 POLES = vec2(1.42, -0.92); // as in sim.comp and light.frag
// How much of one wave's light is at a place. x of it: how far it has come (gone at 1.3), y how strong, w from which side (twice as large: the strong
// kind). From pole to pole (net 0) it is a disc that grows out of one pole, floods the middle and shrinks into the other; as a flood (1)
// it comes from the side with a torn edge; in the tunnel (2) it starts as a spot in the middle and runs outwards. line: which line this is.
float washAt(vec4 one, float net, vec2 m, float line, float own)
{
    float p = one.x, side = sign(one.w), front, tail;
    if (p > 1.3) return 0.0;
    if (net > 1.5) {
        front = 1.0 - smoothstep(-0.15, 0.25, line - (-2.1 + 3.6 * p));
        tail = smoothstep(-0.40, 0.45, line - (-4.9 + 7.2 * max(p - 0.2, 0.0)));
    } else {
        float x = net < 0.5 ? line * side : 1.5 * (m.x * side * 1.05 - 0.30 * m.y + 1.1 * (noise2(m * 1.4 + own * 2.3 + 20.0) - 0.5) + 0.25 * (noise2(m * 4.3 + own * 1.7 + 50.0) - 0.5));
        front = smoothstep(-0.12, 0.28, x - (2.4 - 6.0 * p));
        tail = 1.0 - smoothstep(-1.1, 0.5, x - (net < 0.5 ? 3.6 - 6.0 * max(p - 0.1, 0.0) : 5.2 - 6.6 * max(p - 0.1, 0.0)));
    }
    return one.y * front * tail * (1.0 - smoothstep(0.95, 1.3, p));
}
// The tunnel: how far out a place is, in rings that get petals when the light runs through them.
const vec2 HUB = vec2(0.0, -0.22);
float petals(float a, float l, float much, float own)
{
    float set_ = floor(own / 8.0), n = 3.0 + floor(5.99 * hash(set_ * 0.71 + 0.3)), swirl = hash(set_ * 1.9 + 0.1) < 0.5 ? 0.0 : 2.4;
    return 0.05 * sin(a * 2.0 + set_) + much * (0.17 * sin(a * n + swirl * l + own) + 0.040 * sin(a * n * 3.0 - swirl * 2.0 * l + own * 2.0) + 0.50 * (noise2(vec2(sin(a), cos(a)) * 1.9 + own * 1.7 + 30.0) - 0.5) + 0.22 * (noise2(vec2(sin(a), cos(a)) * 5.5 + l * 0.8 + own + 60.0) - 0.5));
}

// A line as wide as w (its middle at d = 0), never thinner than a pixel: then it gets fainter.
float thread(float d, float w, float pixel) { float all = sqrt(w * w + pixel * pixel); return exp(-d * d / (all * all)) * w / all; }

vec3 glass(vec3 way)
{
    vec3 eye = u.eye.xyz, c = vec3(0.0);
    int many = int(u.at1.x);
    float air = u.at1.y, pixel = 1.3 * u.from.w / s_.share.y;
    for (int k = 0; k < many; ++k) {
        vec4 b = u.node[k];
        // Most of them are nowhere near this pixel: find out with as little work as can be.
        vec3 to = b.xyz - eye;
        float along = dot(to, way);
        bool ball = along > 0.3 && dot(to, to) - along * along < 1.5625 * b.w * b.w, pipe = u.lamp[k].w > -0.5;
        if (pipe) {
            vec4 f = u.node[int(u.lamp[k].w)];
            vec3 d = b.xyz - f.xyz, n = cross(way, d);
            float nn = dot(n, n), h = dot(f.xyz - eye, n), reach = 0.9 * min(f.w, b.w) + 0.04 * length(d) + 3.0 * pixel * max(along, 1.0);
            pipe = h * h < reach * reach * nn;
        }
        if (!ball && !pipe) continue;
        vec3 mine = u.lamp[k].rgb;
        float lit = max(mine.r, max(mine.g, mine.b)), seed = float(k) * 7.31 + floor(u.at1.w) * (u.at1.z > 0.5 ? 0.0 : 3.7);
        vec3 hue = full(mine + 1e-4);
        // the ball: a thick shell that catches light near its edge, and the lamp in it
        float px = along * pixel / b.w, far = exp(-0.10 * max(along - 4.6, 0.0));
        vec3 off3 = (way * along - to) / b.w;
        vec2 q = vec2(dot(off3, u.right.xyz), dot(off3, u.up.xyz));
        float off = length(q);
        if (ball) {
            float a = atan(q.y, q.x), lump = 1.0 + 0.020 * sin(a * 2.0 + seed) + 0.012 * sin(a * 5.0 + seed * 2.0), r = off / lump;
            float arc = noise(a * 1.9 + seed + 20.0), arc2 = noise(a * 3.1 + seed * 1.7 + 60.0);
            float shell = thread(r - 0.975, 0.012, px) * (0.25 + 1.5 * arc * arc) + thread(r - 0.885, 0.020, px) * 1.2 * smoothstep(0.35, 0.85, arc2) + thread(r - 0.80, 0.010, px) * smoothstep(0.6, 0.9, arc);
            float run = smoothstep(0.64, 0.90, noise2(vec2(a * 3.0 + seed + 30.0, r * 11.0 + seed))) * smoothstep(0.62, 0.88, r) * smoothstep(1.0, 0.95, r); // light that runs in the thick glass
            float inside = smoothstep(1.0 + px, 1.0 - px, r);
            vec3 white = mix(hue, vec3(0.92, 0.97, 1.0), 0.62);
            float power = 0.10 + 0.14 * air + 1.0 * lit;
            float a0 = seed * 2.4, glance = thread(r - 0.87, 0.055, px) * pow(max(cos(a - a0), 0.0), 5.0) + 0.5 * thread(r - 0.80, 0.030, px) * pow(max(cos(a - a0 - 2.6), 0.0), 9.0); // what it mirrors of the lamps around it
            c += white * glance * (0.16 + 0.75 * air + 0.5 * lit) * far;
            c += white * (shell * 0.95 + run * 0.55 + inside * 0.10 * pow(r, 6.0)) * power * far;
            // the lamp: a cloud of light, white-hot when it has just been struck
            vec2 st = q * 2.3 + seed;
            float cloud = 0.62 + 0.75 * (0.65 * noise2(st + 11.0) + 0.35 * noise2(st * 2.7 + 5.0));
            float core = exp(-r * r * mix(5.5, 2.2, clamp(lit, 0.0, 1.0))) * cloud;
            c += inside * far * lit * (hue * hue * 0.9 * core + mix(hue, vec3(1.0), 0.80) * 1.5 * lit * pow(core, 2.2));
        }
        // the pipe to another one
        if (!pipe) continue;
        int j = int(u.lamp[k].w);
        vec4 f = u.node[j];
        vec3 d = b.xyz - f.xyz, theirs = u.lamp[j].rgb;
        float l = length(d);
        d /= max(l, 1e-3);
        vec3 n = cross(way, d), w0 = f.xyz - eye;
        float nn = dot(n, n);
        if (nn < 1e-4) continue;
        float t = dot(cross(w0, d), n) / nn, s = dot(cross(w0, way), n) / nn, h = dot(w0, n) / sqrt(nn);
        float from = f.w * 0.90, till = l - b.w * 0.90, part = (s - from) / max(till - from, 1e-3);
        if (t < 0.3 || part < -0.05 || part > 1.05) continue;
        h += sin(clamp(part, 0.0, 1.0) * 3.14159) * 0.035 * l * (k == 0 || k == 2 ? 1.0 : -0.6);
        float gap = min(f.w, b.w) * 0.27, rad = gap * (1.0 + 0.75 * exp(-(s - from) / (0.30 * f.w)) + 0.75 * exp(-(till - s) / (0.30 * b.w)));
        float x = h / rad, ax = abs(x), px2 = t * pixel / rad;
        if (ax > 1.2 + 2.0 * px2) continue;
        float ends = smoothstep(-0.02, 0.01, part) * smoothstep(1.02, 0.99, part), lit2 = max(theirs.r, max(theirs.g, theirs.b)), reach = 0.35 + 0.35 * l;
        float one = lit * exp(-max(till - s, 0.0) / reach), two = lit2 * exp(-max(s - from, 0.0) / reach), power = 0.06 + 0.12 * air + 0.95 * (one + two);
        vec3 paint = mix((hue * one + full(theirs + 1e-4) * two) / max(one + two, 1e-3), vec3(0.92, 0.97, 1.0), 0.60);
        float side = x > 0.0 ? 3.0 : 11.0;
        float edge = thread(ax - 0.92, 0.055, px2) * (0.18 + 1.35 * smoothstep(0.25, 0.80, noise(s * 5.0 + side + seed))) + thread(ax - 0.70, 0.030, px2) * 1.1 * smoothstep(0.50, 0.85, noise(s * 4.0 + side * 2.0 + seed));
        float streak = pow(noise2(vec2(x * 4.5 + seed + 40.0, s * 2.2 + 7.0)), 4.0) * smoothstep(0.35, 0.75, noise2(vec2(x * 13.0 + 90.0, s * 9.0 + seed))) * smoothstep(1.0, 0.85, ax); // brushed along it
        float round_ = sqrt(max(1.0 - x * x, 0.0)) * rad * 0.40; // the thick rings where it leaves a ball
        float collar = (thread(s - from - 0.16 * f.w - round_, 0.012 * f.w + 0.002, t * pixel) * (0.3 + two) + thread(till - 0.16 * b.w - s - round_, 0.012 * b.w + 0.002, t * pixel) * (0.3 + one)) * smoothstep(1.05, 0.95, ax);
        c += paint * ends * exp(-0.10 * max(t - 4.6, 0.0)) * power * (edge + 1.6 * streak + 0.8 * collar + 0.025);
    }
    return c;
}

// All of the lines go their own way between two beats: sharp bends along a few folds that run across the picture.
vec2 kink(vec2 p, float much, float own, out float fold)
{
    fold = 0.0;
    float time = u.what.w * 0.35;
    vec2 bent = vec2(0.0);
    for (int j = 0; j < 3; ++j) {
        vec3 h = hash3(own * 0.131 + float(j) * 5.7 + 1.0);
        float a = (h.x - 0.5) * 2.2;
        vec2 n = vec2(sin(a), cos(a)), l = vec2(n.y, -n.x);
        float s = dot(p, n) - (h.y * 1.9 - 0.85) + 0.24 * sin(dot(p, l) * 1.9 + h.z * 6.0 + time), f = exp(-s * s * 2.6);
        bent += l * (h.z > 0.5 ? 1.0 : -1.0) * (0.50 - 1.1 * sqrt(s * s + 0.0006)) * f;
        fold += exp(-s * s * 300.0);
    }
    p += bent * 0.55 * much;
    p += much * vec2(0.16 * sin(p.y * 2.3 + own) + 0.055 * sin(p.y * 6.1 - own * 2.0 + time + 1.5 * sin(p.x * 1.7)) + 0.020 * sin(p.y * 15.0 + 2.0 * sin(p.x * 4.0 + own)), 0.10 * sin(p.x * 2.1 + own * 1.7));
    return p;
}

// Lines side by side, no two alike: broad soft ones, and bundles of finer and finer ones between them. x: all, y: only the few that stay in the dark.
vec2 strands(float line, float pixel, float own)
{
    const float N[4] = float[4](7.0, 19.0, 47.0, 118.0), A[4] = float[4](0.55, 0.80, 0.85, 0.75);
    vec2 all = vec2(0.0);
    for (int j = 0; j < 4; ++j) {
        float x = line * N[j] + 0.8 * sin(line * N[j] * 0.21 + float(j) * 2.0) + 300.0, id = floor(x) + float(j) * 977.0, h = hash(id * 0.713 + 0.3), g = hash(id * 1.31 + 0.7 + floor(own) * 0.377);
        float w = mix(0.05, 0.26, h * h), d = fract(x) - 0.5 - 0.35 * (hash(id * 2.1) - 0.5), b = thread(d, w, pixel * N[j] * 0.7);
        all.x += A[j] * b * (0.15 + 1.9 * g * g * g);
        if (j > 0) all.y += A[j] * b * step(0.80, h) * (0.3 + g);
    }
    return all;
}

vec3 lines(vec3 way)
{
    vec3 eye = u.eye.xyz, c = vec3(0.0), pale = vec3(0.90, 0.95, 1.0);
    vec2 m0 = (eye + way * ((-1.2 - eye.z) / way.z)).xy * 4.6 / 5.8 + vec2(0.0, 0.22);
    float much = u.at1.x, own = u.at1.y, net = u.at1.w, time = u.what.w, fold;
    bool hub = net > 1.5, flood = net > 0.5 && !hub;
    float ground = hub ? 1.0 : flood ? smoothstep(-1.15, -0.75, m0.y) : smoothstep(-0.97, -0.86, m0.y);
    vec2 m = kink(m0, much * (hub ? 0.22 : flood ? 0.25 : 1.0), own, fold), q = vec2(m.x, m.y - POLES.y);
    float line = hub ? log(max(length(m - HUB), 0.01)) : flood ? 1.25 * length(m - vec2(0.12, -2.10)) + 0.010 * sin(m.x * 17.0 + m.y * 5.0 + own) * much : atanh(clamp(2.0 * POLES.x * q.x / (POLES.x * POLES.x + dot(q, q)), -0.9999, 0.9999));
    if (hub) line += petals(atan(m.x - HUB.x, m.y - HUB.y), line, much, own);
    float pixel = length(vec2(dFdx(line), dFdy(line)));
    pixel = min(pixel, 0.2);
    vec2 some = strands(hub ? line * 1.2 - time * 0.22 + 60.0 : line, pixel, own); // the rings of the tunnel come towards us
    float early = 0.0;
    for (int k = 0; k < 2; ++k) {
        float lit = washAt(u.node[k], net, m0, line + (hub || flood ? 0.0 : 0.16 * (noise(line * 5.0 + 50.0) - 0.5)), own - float(k));
        if (lit < 0.002) continue;
        early += lit;
        bool strong = abs(u.node[k].w) > 1.5;
        vec3 a = tinted(u.node[k].z), b = tinted(mod(u.node[k].z + 1.0, 3.0));
        if (!strong) { // only the colour, deep
            a = pow(a, vec3(1.7));
            c += a * lit * (0.13 + 1.15 * some.x);
            continue;
        }
        // the strong one: at its edges the one colour runs over into the next, and where it is brightest even the gaps are full
        vec3 hue = pow(mix(a, b, smoothstep(-1.2, 1.6, m0.x * sign(u.node[k].w) + 0.5 * sin(m0.y * 1.3 + own)) * 0.8), vec3(1.5));
        float hot = smoothstep(0.50, 1.0, lit), much_ = min(some.x, 1.0);
        if (flood) { // hardly any lines: light like milk, with a rim of colour
            c += hue * (smoothstep(0.02, 0.35, lit) * 0.55 + 0.35 * lit * some.x) + mix(hue, vec3(1.0), 0.55) * 0.54 * smoothstep(0.35, 0.85, lit) * (0.82 + 0.18 * much_);
            continue;
        }
        c += hue * lit * (0.16 + 0.28 * hot);
        c += mix(hue, pale, 0.04 + 0.66 * hot * hot * much_) * some.x * lit * (0.55 + 1.15 * hot);
        c += mix(hue, vec3(1.0), 0.55) * 0.42 * hot * hot * lit * (0.5 + 0.5 * much_);
    }
    early = min(early, 1.0);
    vec3 near = tinted(0.0), other = tinted(1.0);
    // between two waves it is dark: a few lines only, bright where they bend
    c += mix(near, other, 0.5 + 0.5 * sin(line * 2.3 + own)) * some.y * ((flood ? 0.05 : hub ? 0.16 : 0.16) + 0.5 * u.at1.z) * (1.0 + 2.5 * fold * much) * (1.0 - 0.7 * early);
    float often = exp2(floor(log2(0.16 * 1080.0 / s_.share.y / max(pixel, 1e-5)))), hatch = 0.5 + 0.5 * sin(line * often * TAU); // strokes as far apart everywhere, whatever the lines do
    hatch = hatch * hatch * hatch * (0.4 + 1.2 * hash(floor(line * often + 0.25) * 0.37));
    if (hub) { // two or three rings that are thin and pale, on their way out
        float p2 = max(pixel, 1e-5), size = s_.share.y / 1080.0;
        for (int j = 0; j < 4; ++j) {
            float go = fract(time * 0.16 + float(j) * 0.25), d = abs(line - mix(-2.2, 0.9, go)) / p2 / size;
            if (d > 60.0) continue;
            c += mix(j % 2 == 0 ? near : other, vec3(1.0), 0.45) * smoothstep(0.0, 0.25, go) * smoothstep(1.0, 0.75, go) * (0.60 * exp(-d * d / (1.2 + 3.0 * go)) + 0.05 * exp(-d * 0.16)) * (j == 1 ? 1.5 : 0.8);
        }
    } else if (!flood) {
        float none;
        vec2 m2 = kink(m0, much * 1.5, own, none), q2 = vec2(m2.x, m2.y - POLES.y);
        float l2 = atanh(clamp(2.0 * POLES.x * q2.x / (POLES.x * POLES.x + dot(q2, q2)), -0.9999, 0.9999)), p2 = max(length(vec2(dFdx(l2), dFdy(l2))), 1e-5), size = s_.share.y / 1080.0;
        for (int j = 0; j < 3; ++j) { // three that always glow
            float at = (float(j) - 1.0) * 0.62 + 0.45 * (hash(float(j) * 3.3 + floor(own / 4.0) * 0.37) - 0.5), d = abs(l2 - at) / p2 / size;
            if (d > 60.0) continue;
            c += mix(j == 1 ? near : other, vec3(1.0), 0.72) * (1.05 * exp(-d * d / (j == 1 ? 3.2 : 1.6)) + 0.07 * exp(-d * 0.22)) * (0.55 + 0.45 * noise(m0.y * 2.0 + float(j) * 9.0 + time * 0.5));
        }
        // where several of them bend at one height they flash: rows of short strokes, across all the lines
        float set_ = floor(own / 3.0);
        for (int j = 0; j < 7; ++j) {
            vec3 h = hash3(set_ * 0.717 + float(j) * 3.19 + 2.0);
            float y = -0.75 + 1.75 * (float(j) + h.x) / 7.0 + (h.y - 0.5) * 0.5 * m0.x + 0.16 * sin(m0.x * 1.4 + h.z * 6.0 + time * 0.25), wide = 0.026 + 0.030 * h.z, d = (m0.y - y) / wide;
            if (abs(d) > 3.0) continue;
            float x = m0.x + h.x * 31.0 + time * 0.05, patch_ = pow(noise(x * 4.7 + 200.0), 5.0) * 2.6 * (0.25 + 1.5 * pow(noise(x * 1.3 + 90.0), 2.0)), reach = 0.45 + 0.9 * hash(floor(line * often + 0.25) * 0.91 + float(j));
            patch_ *= exp(-d * d / (reach * reach)); // no two strokes as long as each other
            vec3 paint = mix(j % 3 == 0 ? other : j % 3 == 1 ? tinted(2.0) : near, vec3(1.0), 0.50);
            c += paint * patch_ * (0.07 + 1.35 * hatch) * (0.60 + 0.9 * early);
        }
    } else {
        // the same there: some of the bows are white for a part of their way, a few side by side, pointed at both ends
        float a = atan(m.x - 0.12, m.y + 2.10), few = floor(line * 8.0), side = fract(line * 8.0);
        float h = hash(few * 1.7 + floor(own * 0.5) * 0.37), on = step(0.60, h), x = (a - (hash(few * 2.9 + floor(own * 0.5) * 0.11) - 0.5) * 1.3 - 0.16 * sign(u.node[0].w) * (min(u.node[0].x, 2.5) - 1.0)) / (0.16 + 0.30 * hash(few * 4.3));
        float taper = max(1.0 - x * x, 0.0), d = abs(fract(side * 4.0) - 0.5) , lane = hash(few * 3.0 + floor(side * 4.0));
        c += mix(near, vec3(1.0), 0.78) * on * step(0.35, lane) * taper * thread(d, 0.05 + 0.13 * taper * lane, pixel * 32.0) * (0.75 + 0.6 * early);
    }
    return c * ground;
}


// ---- The easter egg: I'll Come Running, as in ILLENIUM's Sphere show (10:10.8 to 14:12 of the recording) ----
// Watched without sound, frame by frame; the times here are the recording's (seconds). Conductor::running keeps the clock
// (u.at1.x), puts it where the song is, and says where the earth and the moon are (u.node, u.lamp, see there):
// node 0 the earth (x, y, radius, how bright), lamp 0 its light and how washed out it is, node 1 how it is turned, w: night;
// node 2, lamp 2, node 3 the same for the moon (lamp w: 0 once it is gone); node 4 the ring of the eclipse (how strong, how long
// its flames); node 6 the glow in the air (x, y, how wide, how strong); node 7 the rays of the second drop (how strong, where
// they run out from, thin ones); node 8: the dust of the start, black, all of it turned down, the great shooting star's age;
// node 9: which burst of the second build (node 8 w: its age), the comet's age, the white light at the earth's edge at the end. Beats: u.at1.y since the last pulse, u.at1.z its number; u.flat0.x since the last
// flicker, u.flat0.y its number, u.flat0.w how rose the rays are; u.flat1.x: the two maps have been read.
// The lines of the first drop and the dust of the start are grains (sim.comp, eggAt).
layout(binding = 2) uniform sampler2D earthMap; // the earth by day (NASA Blue Marble); a: its clouds (Solar System Scope, CC BY 4.0)
layout(binding = 3) uniform sampler2D moonMap;  // the moon (NASA LRO); a: how high its ground is (LOLA)

const float PI = 3.14159265;
const vec3 SKY = vec3(0.16, 0.42, 1.0), PALE = vec3(0.74, 0.87, 1.0);
float sm(float a, float b, float x) { return smoothstep(a, b, x); }
float hash31(vec3 p) { p = fract(p * 0.3183099 + 0.1); p *= 17.0; return fract(p.x * p.y * p.z * (p.x + p.y + p.z)); }
float noise3(vec3 x)
{
    vec3 i = floor(x), f = fract(x);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(mix(hash31(i), hash31(i + vec3(1, 0, 0)), f.x), mix(hash31(i + vec3(0, 1, 0)), hash31(i + vec3(1, 1, 0)), f.x), f.y),
               mix(mix(hash31(i + vec3(0, 0, 1)), hash31(i + vec3(1, 0, 1)), f.x), mix(hash31(i + vec3(0, 1, 1)), hash31(i + vec3(1, 1, 1)), f.x), f.y), f.z);
}
float fbm3(vec3 p) { float a = 0.5, s = 0.0; for (int k = 0; k < 4; ++k) { s += a * noise3(p); p = p * 2.03 + vec3(1.7, 9.2, 3.1); a *= 0.5; } return s / 0.9375; }

// Into a world's own frame: rolled in the picture, tipped towards us, spun about its axis. Then where that is on its map.
vec3 turned(vec3 v, vec3 turn)
{
    float c = cos(turn.z), s = sin(turn.z);
    v = vec3(v.x * c + v.y * s, v.y * c - v.x * s, v.z);
    c = cos(turn.y); s = sin(turn.y);
    v = vec3(v.x, v.y * c - v.z * s, v.y * s + v.z * c);
    c = cos(turn.x); s = sin(turn.x);
    return vec3(v.x * c - v.z * s, v.y, v.x * s + v.z * c);
}
vec2 mapAt(vec3 b) { return vec2(atan(b.x, b.z) / TAU + 0.5, 0.5 - asin(clamp(b.y, -1.0, 1.0)) / PI); }

// The earth as the show has it: all in blue, bright and soft, its clouds nearly white; by night dark, with a bright edge of air
// on the side the light comes from. rgb: what it adds; a: how much it hides of what is behind it.
vec4 earthAt(vec2 q)
{
    vec4 e = u.node[0];
    vec3 L = normalize(u.lamp[0].xyz + vec3(0.0, 0.0, 1e-4));
    float wash = u.lamp[0].w, night = u.node[1].w;
    vec2 d = (q - e.xy) / e.z;
    float dd = dot(d, d), rr = sqrt(dd), px = 2.0 / (s_.share.y * e.z), cover = 0.0;
    vec2 out2 = d / max(rr, 1e-4), toward = normalize(L.xy + vec2(1e-4, 0.0));
    float side = 0.5 + 0.5 * dot(out2, toward); // this part of the edge faces the light
    vec3 col = vec3(0.0);
    if (rr < 1.0 + px) {
        vec3 n = vec3(d, sqrt(max(1.0 - dd, 0.0))), b = turned(n, u.node[1].xyz);
        float lod = max(log2(4096.0 / TAU * px / max(n.z, 0.2)), 0.0);
        vec4 t = textureLod(earthMap, mapAt(b), lod);
        // As the recording shows it: nearly its true colours, cool and bright. The sea grey-blue through the haze of
        // the air, the clouds white.
        float cloud = pow(sm(0.04, 0.62, t.a), 0.85), lit = dot(n, L), day = pow(sm(-0.15, 0.85, lit), 1.2);
        vec3 tone = mix(t.rgb * 1.1 + vec3(0.035, 0.07, 0.15), vec3(0.93, 0.96, 1.0), cloud);
        tone = mix(tone, vec3(0.86, 0.93, 1.0), wash);
        vec3 byDay = tone * (0.03 + 1.02 * day) * e.w;
        float rim = 1.0 - n.z, in_ = (1.0 - rr) * e.z; // in_: how far inside its edge, in the window's own measure
        // By night: black, but for its edge of air, and the clouds near that edge, which its light falls on.
        float nightCloud = sm(0.12, 0.85, t.a) * (0.35 + 0.65 * fbm3(b * 4.0));
        float dawn = u.node[9].z; // at the end more of them shows
        vec3 byNight = vec3(0.0005, 0.0012, 0.005) + vec3(0.035, 0.16, 0.55) * nightCloud * exp(-in_ * (3.2 - 1.0 * dawn)) * pow(side, 2.0) * (0.50 + 0.40 * dawn);
        col = mix(byDay, byNight, night);
        col += (SKY * pow(rim, 4.0) * 0.50 + PALE * pow(rim, 14.0) * 0.6) * (0.15 + 0.85 * day) * (1.0 - night) * e.w;
        col += (PALE * exp(-in_ * 42.0) * 1.0 + SKY * exp(-in_ * 6.5) * 0.90 + SKY * exp(-in_ * 2.5) * 0.08) * pow(side, 3.0) * night * e.w;
        cover = sm(1.0 + px, 1.0 - px, rr);
    }
    float o = max(rr - 1.0, 0.0) * e.z; // in the window's own measure
    float lit = mix(0.30 + 0.70 * sm(-0.35, 0.45, dot(out2, L.xy)), 1.2 * pow(side, 3.0), night);
    vec3 air = (PALE * exp(-o * 110.0) * 0.60 + SKY * exp(-o * mix(24.0, 13.0, night)) * 0.50 + SKY * exp(-o * mix(5.5, 4.0, night)) * 0.11) * lit * e.w;
    return vec4(col * cover + air * (1.0 - cover), cover);
}

// The moon: grey ground and craters, tinted like everything else; nearly black where no light falls.
vec4 moonAt(vec2 q)
{
    vec4 m = u.node[2];
    float solid = u.lamp[2].w, cover = 0.0;
    if (solid < 0.002) return vec4(0.0);
    vec3 L = normalize(u.lamp[2].xyz + vec3(0.0, 0.0, -1e-4));
    vec2 d = (q - m.xy) / m.z;
    float dd = dot(d, d), rr = sqrt(dd), px = 2.0 / (s_.share.y * m.z);
    vec3 col = vec3(0.0);
    if (rr < 1.0 + px) {
        vec3 n = vec3(d, sqrt(max(1.0 - dd, 0.0))), turn = u.node[3].xyz, b = turned(n, turn), lb = turned(L, turn);
        vec2 uv = mapAt(b);
        float lod = max(log2(4096.0 / TAU * px / max(n.z, 0.2)), 0.0), step_ = 1.5 * exp2(lod) / 4096.0;
        vec4 t = textureLod(moonMap, uv, lod);
        float hE = textureLod(moonMap, uv + vec2(step_, 0.0), lod).a, hN = textureLod(moonMap, uv - vec2(0.0, step_), lod).a;
        vec3 east = normalize(vec3(b.z, 0.0, -b.x) + vec3(1e-5, 0.0, 0.0)), north = cross(b, east);
        vec3 nb = normalize(b - (east * (hE - t.a) / (step_ * 180.0) + north * (hN - t.a) / (step_ * 90.0))); // its hills three times as steep as they are
        float lit = max(dot(nb, lb), 0.0) * sm(-0.03, 0.08, dot(b, lb)), grey = dot(t.rgb, vec3(0.333));
        col = vec3(0.50, 0.72, 1.0) * grey * lit * 3.4 * m.w + vec3(0.0012, 0.004, 0.015) * (0.5 + grey);
        cover = sm(1.0 + px, 1.0 - px, rr) * solid;
    }
    float o = max(rr - 1.0, 0.0) * m.z;
    float side = pow(max(dot(d / max(rr, 1e-4), normalize(L.xy + vec2(1e-4, 0.0))), 0.0), 2.0) * length(L.xy);
    vec3 air = SKY * (exp(-o * 70.0) * 0.40 + exp(-o * 14.0) * 0.09) * side * m.w * solid;
    return vec4(col * cover + air * (1.0 - cover), cover);
}

// The ring of light around the moon while it stands before the earth: a thin white edge, and flames that lick out of it.
vec3 ringAt(vec2 q)
{
    vec4 m = u.node[2];
    float strong = u.node[4].x, flame = u.node[4].y, t = u.what.w;
    if (strong < 0.002) return vec3(0.0);
    vec2 d = q - m.xy;
    float r = length(d), o = (r - m.z) / m.z;
    if (o < -0.05 || o > 2.2) return vec3(0.0);
    vec2 w = d / max(r, 1e-4);
    float oo = max(o, 0.0), px = 2.0 / (s_.share.y * m.z);
    // As in the recording: white, fine straight rays of different lengths, as around the real sun; a soft glow close in.
    float s1 = noise3(vec3(w * 2.2, 1.0 + t * 0.03)), s2 = noise3(vec3(w * 7.5, 2.0 + t * 0.05)), s3 = noise3(vec3(w * 21.0, 3.0 - t * 0.04));
    float len = flame * (0.25 + 0.60 * s1 * s1), lick = fbm3(vec3(w * 9.0 + 3.0, oo * 3.0 - t * 0.35));
    float body = exp(-oo / max(len, 0.02) * 1.8) * (0.15 + 1.2 * s2 * s2 + 1.0 * s3 * s3 * s2) * (0.7 + 0.6 * lick);
    float soft = exp(-oo * 9.0) * 0.12 + exp(-oo * 26.0) * 0.45;
    float edge = exp(-o * o / ((0.011 + px) * (0.011 + px)));
    vec3 white = mix(vec3(0.92, 0.96, 1.0), vec3(0.35, 0.60, 1.0), sm(0.05, 0.9, oo));
    return (white * (body * 0.85 + soft) + vec3(0.95, 0.97, 1.0) * edge * 1.6) * strong;
}

// Copies of the ring spread out in a row on both sides (11:01 to 11:18), each smaller and farther off than the one before;
// of each only the outer sickle shines. Then they go down with the moon, thin out and are gone, the outermost last.
vec3 sicklesAt(vec2 q, vec3 c)
{
    float S = u.at1.x;
    if (S < 660.2 || S > 680.0) return c;
    vec4 m = u.node[2];
    float open = sm(660.4, 667.0, S) + 0.22 * sm(667.0, 672.0, S), turn = sm(670.5, 675.0, S);
    for (int k = 5; k >= 1; --k) {
        float fk = float(k), born = k == 1 ? 660.4 : k == 2 ? 661.6 : k == 3 ? 662.5 : k == 4 ? 664.5 : 667.5;
        float much = sm(born, born + 1.3, S) * (k < 3 ? 1.0 - sm(670.0, 672.0, S) : k == 3 ? 1.0 - sm(675.0, 677.2, S) : 1.0 - sm(672.6, 674.6, S)) * (1.0 - 0.10 * fk);
        if (much < 0.003) continue;
        float last = k == 3 ? sm(672.5, 675.0, S) : 0.0; // the one that is left moves out and grows
        float R = m.z * (0.98 - 0.115 * fk) * (1.0 + 0.2 * last), off = m.z * open * (0.50 + 0.52 * fk) * (1.0 - 0.40 * turn) * (1.0 + 0.75 * last);
        for (int s = 0; s < 2; ++s) {
            float sgn = s == 0 ? -1.0 : 1.0;
            vec2 at = m.xy + vec2(sgn * off, -0.03 * fk * m.z + 0.10 * turn * fk * m.z), d = q - at; // at the end they stand higher, as thin brows
            float r = length(d), px = 2.0 / s_.share.y;
            if (r > R * 1.9) continue;
            vec2 from = normalize(vec2(sgn * (0.70 - 0.45 * turn), 0.70 + 0.30 * turn)); // where its light is: above and outwards
            float inside = sm(R + px, R - px, r), bite = length(d + from * R * (0.05 + 0.02 * turn));
            float sickle = inside * sm(R * 0.985 - px, R * 0.985 + px + R * 0.05, bite);
            float face = max(dot(d / max(r, 1e-4), from), 0.0), o = max(r - R, 0.0) / R;
            float lick = 0.4 + 1.2 * fbm3(vec3(d / R * 3.0 + fk * 7.0, u.what.w * 0.2));
            vec3 glow = SKY * (exp(-o * 14.0) * 0.28 * lick + exp(-o * 3.5) * 0.05) * pow(face, 1.5) * (1.0 - inside);
            c += (vec3(0.90, 0.95, 1.0) * sickle * 1.15 * sm(0.15, 0.75, face) + glow * 0.35 * sm(0.2, 0.8, face)) * much;
        }
    }
    return c;
}

// The rays of the second drop, as the recording shows them: long soft streaks like smoke that run out from one point low in
// the middle, on the night side of the earth above us; blue and white with orange and rose among them, at the end nearly
// all orange, rose and red. They jump with every flicker. out_: how much of this place is not the earth (fainter there).
vec3 raysAt(vec2 q, float out_)
{
    vec4 A = u.node[7];
    float warm = u.flat0.w, t = u.what.w, set_ = u.flat0.y, flick = exp(-u.flat0.x * 7.0);
    vec2 v = q - A.yz;
    float rho = length(v) + 1e-4, a = atan(v.x, v.y), far = log(rho + 0.05);
    float aa = a + (0.10 * (fbm3(vec3(a * 3.0, rho * 1.3 - t * 0.3, set_ * 0.21)) - 0.5) + 0.035 * (fbm3(vec3(a * 11.0, rho * 3.2 - t * 0.6, 8.0)) - 0.5)) * sm(0.1, 1.0, rho); // not straight: smoke
    float broad = fbm3(vec3(aa * 3.2, far * 0.6 - t * 0.12, 4.0 + set_ * 0.13));
    float mid = fbm3(vec3(aa * 9.0 + 20.0, far * 0.8 - t * 0.22, 7.0 + set_ * 0.09));
    float fine = noise3(vec3(aa * 34.0, far * 1.2 - t * 0.4, 3.0 + set_ * 0.37));
    float ray = sm(0.50 - 0.13 * warm, 0.78 - 0.10 * warm, mid) * (0.15 + 0.85 * sm(0.36 - 0.10 * warm, 0.72 - 0.10 * warm, broad)), core = sm(0.66 - 0.08 * warm, 0.88 - 0.06 * warm, mid) * sm(0.45, 0.78, broad);
    float torn = 0.55 + 0.45 * sm(0.30, 0.65, fbm3(vec3(aa * 7.0, far * 2.6 - t * 0.5, 12.0))); // not the same all along
    float much = sm(0.48, 0.82, broad) * 0.05 + (ray * (0.50 + 0.50 * fine) + core * 0.7) * torn, less = 0.60 * (1.0 - min(A.x, 1.0));
    much = max(much - less, 0.0) / (1.0 - 0.6 * less); // as they go, only a few are left
    // every ray its colour
    float hue = fbm3(vec3(aa * 2.6 + 7.0, far * 0.25, 5.0 + set_ * 0.05)), hot = sm(0.62 - 0.42 * warm, 0.74 - 0.42 * warm, hue), red = sm(0.45, 0.75, noise3(vec3(aa * 5.0, 2.0, set_ * 0.07)));
    vec3 cool = mix(vec3(0.06, 0.26, 1.0), vec3(0.62, 0.82, 1.0), core);
    vec3 fire = mix(mix(vec3(1.0, 0.22, 0.08), vec3(1.0, 0.30, 0.36), red), vec3(1.0, 0.56, 0.50), core * 0.7);
    vec3 col = mix(cool, fire, hot) * much * (0.85 + 0.6 * warm);
    col += mix(vec3(0.02, 0.05, 0.16), vec3(0.20, 0.035, 0.05), sm(0.5, 1.0, warm)) * 0.30 * sm(0.30, 0.70, broad) * A.x * A.x;                      // the dark between them is not black
    col += mix(vec3(0.60, 0.80, 1.0), vec3(1.0, 0.80, 0.78), sm(0.5, 1.0, warm)) * (exp(-rho * 7.0) * 0.45 + exp(-rho * 2.6) * 0.05) * A.x; // white where they come from
    float thin = pow(noise(a * 330.0 + floor(set_) * 13.0), 10.0) * A.w * A.x * A.x;
    col += mix(vec3(0.50, 0.75, 1.0), vec3(1.0, 0.75, 0.70), warm) * thin * 0.08 * sm(0.1, 0.5, rho);
    return col * (0.72 + 0.50 * flick) * (1.0 - 0.96 * out_) * exp(-rho * 0.06) * sm(0.0, 0.25, A.x);
}

// Before the second drop such rays come in bursts: a fan of them from the same point, orange, rose and white, for half a second.
// Some are only seen far up (a ball of fire that falls), the large ones reach from the top down to the earth's edge.
vec3 burst(vec2 q, float age, float id)
{
    if (age < 0.0 || age > 1.2 || id < -0.5) return vec3(0.0);
    float h1 = hash(id * 1.3 + 0.5), h2 = hash(id * 2.7 + 0.1), h3 = hash(id * 3.9 + 0.7), big = mod(id, 2.0) < 0.5 ? 0.0 : 1.0;
    vec2 v = q - u.node[7].yz;
    float rho = length(v) + 1e-4, a = atan(v.x, v.y), far = log(rho + 0.05);
    float a0 = (h1 - 0.5) * 1.5, wide = 0.13 + 0.08 * h3 + 0.14 * big, r0 = 0.05, r1 = 0.9 + 0.5 * h2 + 1.2 * big; // all of them stand on the earth's edge
    float cone = exp(-pow((a - a0) / wide, 2.0)), reach = sm(r0, r0 + 0.40, rho) * (1.0 - sm(r1 - 0.50, r1, rho));
    if (cone * reach < 0.003) return vec3(0.0);
    float aa = a + 0.05 * (fbm3(vec3(a * 8.0, rho * 3.0, id * 1.7)) - 0.5);
    float lanes = noise3(vec3(aa * 30.0, far * 1.2, id * 7.0)), clumps = fbm3(vec3(aa * 13.0, far * 1.6, id * 3.0 + 2.0)), hue = fbm3(vec3(aa * 9.0, far * 0.6, id * 5.0));
    float much = sm(0.34, 0.70, clumps) * (0.65 + 0.45 * lanes) + 0.10;
    float low = 1.0 - sm(r0, r0 + 0.6, rho); // white-hot at its lower end
    vec3 paint = hue < 0.44 ? vec3(1.0, 0.36, 0.13) : hue < 0.56 ? vec3(1.0, 0.44, 0.52) : hue < 0.64 ? vec3(1.0, 0.86, 0.82) : vec3(0.45, 0.66, 1.0);
    paint = mix(paint, vec3(1.0, 0.90, 0.88), 0.55 * low * (1.0 - big));
    return paint * much * 1.9 * cone * reach * sm(0.0, 0.05, age) * exp(-age * 2.6) * (1.1 + 0.3 * big);
}

// 13:32: all dark for a moment, a small comet goes by.
vec3 comet(vec2 q, float age)
{
    if (age < 0.0 || age > 1.6) return vec3(0.0);
    vec2 dir = normalize(vec2(-0.95, -0.30)), head = vec2(1.2, 0.05) + dir * 0.9 * age, rel = q - head;
    float along = dot(rel, -dir), across = dot(rel, vec2(-dir.y, dir.x)), wide = 2.0 / s_.share.y;
    return (vec3(0.35, 0.55, 1.0) * exp(-across * across / (wide * wide)) * step(0.0, along) * exp(-along * 1.6) * 0.8 + vec3(0.9, 0.95, 1.0) * exp(-dot(rel, rel) * 3000.0) * 1.3) * sm(0.0, 0.1, age) * (1.0 - sm(1.3, 1.6, age));
}

vec3 egg(vec2 q)
{
    float S = u.at1.x, t = u.what.w;
    if (u.flat1.x < 0.5) return vec3(0.0); // the maps have not been read yet
    vec4 misc = u.node[8], g = u.node[6];
    vec2 gd = (q - g.xy) / g.z;
    float gr = length(gd);
    vec3 c = vec3(0.0004, 0.0012, 0.005), haze = vec3(0.40, 0.64, 1.0) * g.w * (exp(-gr * gr * 2.4) * 0.11 + exp(-gr * 2.2) * 0.06);
    c = sicklesAt(q, c);
    vec4 e = earthAt(q);
    c = c * (1.0 - e.a) + e.rgb;
    if (u.node[7].x > 0.002) c += raysAt(q, 1.0 - e.a);
    c += ringAt(q);
    vec4 m = moonAt(q);
    c = c * (1.0 - m.a) + m.rgb;
    c += haze * (1.0 - 0.5 * e.a * (1.0 - m.a)); // the haze of the hall hangs before everything: the dark moon is not seen in it, only what it hides
    float lines = u.lamp[4].w;
    if (lines > 0.002) { vec2 ld = q - mix(u.node[0].xy, u.lamp[4].xy, 0.6); c += vec3(0.10, 0.36, 1.0) * lines * 0.05 * exp(-dot(ld, ld) * 0.30) * (0.6 + 0.8 * exp(-u.at1.y * 3.2)); } // the lines of the first drop light the air they hang in
    c += burst(q, misc.w, u.node[9].x);
    if (u.node[9].z > 0.002) { // at the end: white light at the lowest place of the earth's edge, as if the sun were about to come
        vec4 ea = u.node[0];
        vec2 low = vec2(clamp(ea.x, -0.5, 0.5), 0.0);
        low.y = ea.y - sqrt(max(ea.z * ea.z - (low.x - ea.x) * (low.x - ea.x), 0.0));
        vec2 sd = q - low;
        c += vec3(0.82, 0.91, 1.0) * u.node[9].z * (exp(-(sd.x * sd.x * 7.0 + sd.y * sd.y * 90.0)) * 0.75 + exp(-(sd.x * sd.x * 2.5 + sd.y * sd.y * 14.0)) * 0.09);
    }
    c *= 1.0 - misc.y;
    c += comet(q, u.node[9].y) * misc.y;
    c += vec3(0.80, 0.90, 1.0) * exp(-max(S - 711.0, 0.0) * 3.5) * 0.15 * step(711.0, S) * step(S, 713.0); // the drops: white for a moment
    c += vec3(0.80, 0.90, 1.0) * exp(-max(S - 798.0, 0.0) * 3.5) * 0.12 * step(798.0, S) * step(S, 800.0);
    c *= misc.z * (1.0 - 0.75 * misc.x * misc.x); // dark behind the dust of the start
    return any(isnan(c)) || any(isinf(c)) ? vec3(0.0) : max(c, 0.0); // the trails would keep a bad one for ever
}

void main()
{
    vec2 p = (vec2(uv.x, 1.0 - uv.y) * 2.0 - 1.0) * vec2(u.from.z, 1.0);
    vec3 way = normalize(u.ahead.xyz + (u.right.xyz * p.x + u.up.xyz * p.y) * u.from.w), c = u.what.x > 32.5 ? egg(p) : u.what.x > 29.5 ? lines(way) : glass(way);
    if (u.what.x > 29.5 && u.at0.w > 0.01) { // darker where the artist's mark hangs (as in light.frag)
        vec2 d = (p * u.from.w * 4.8 - vec2(0.0, u.at0.x)) / (u.at0.yz + vec2(0.14, 0.12));
        c *= 1.0 - 0.80 * u.at0.w * exp(-dot(d, d) * dot(d, d) * 0.7);
    }
    o = vec4(c * u.what.y * u.what.z * s_.share.x, 1.0);
}
