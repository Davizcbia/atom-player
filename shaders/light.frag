#version 440
// Light that is no particles: broad soft ribbons, a tunnel that colour runs through, the haze of two galaxies, and the
// ball of light of a build. Drawn small (it is all soft), and laid behind the subject and under the particles.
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

// After ILLENIUM's show (1:11:05): wedges out of one white point, each with a bright spine and a deeper edge, pointed at
// both ends; they come towards us, faster and longer right after a beat.
vec3 ribbons(vec2 p)
{
    float rho = length(p) + 1e-4, a = atan(p.y, p.x) / TAU, time = u.what.w;
    vec3 near = full(u.pal0.rgb) * 0.62, other = full(u.pal1.rgb) * 0.62, c = vec3(0.0);
    float go = u.pal1.w * exp(-2.4 * u.beat.w);
    float n[6] = float[6](5.0, 7.0, 9.0, 11.0, 14.0, 19.0);
    for (int k = 0; k < 6; ++k) {
        float s = (a + time * 0.004 * (k % 2 == 0 ? 1.0 : -1.0)) * n[k] + hash(float(k) + 0.5), cell = mod(floor(s), n[k]);
        float id = cell + float(k) * 37.0, life = hash(id + 0.31) + u.pal0.w * (0.10 + 0.05 * hash(id + 7.7)), turn = floor(life), along = fract(life);
        float h1 = hash(id + turn * 13.7), h2 = hash(id * 1.7 + turn * 5.3 + 1.0), h3 = hash(id * 2.3 + turn * 3.1 + 2.0);
        if (h1 < 0.22) continue; // not all of them at once
        float far = 0.7 + 2.0 * h2, head = 15.0 * (1.0 - along) - 2.6, z = far / rho, len = (7.0 + 9.0 * h3) * (0.8 + 0.9 * go);
        float q = (z - head) / len;
        if (q <= 0.0 || q >= 1.0) continue;
        float body = smoothstep(0.0, 0.30, q) * (1.0 - smoothstep(0.35, 1.0, q));
        float w = (0.10 + 0.22 * h1) * (0.25 + 0.75 * body);
        float d = fract(s) - 0.5 - 0.24 * (h2 - 0.5) - 0.05 * sin(z * 0.8 + id) * (1.0 - q);
        float spine = exp(-d * d / (w * w) * 2.2), hot = exp(-d * d / (w * w) * 9.0);
        float fine = 0.75 + 0.45 * noise2(vec2(d * 46.0 + id * 3.0, z * 0.35 - u.pal0.w * 0.8));
        vec3 paint = h3 < 0.72 ? near : other;
        c += (paint * spine * fine * 0.85 + mix(paint, vec3(0.8), 0.6) * hot * 0.55) * body * (0.45 + 0.8 * h3) * smoothstep(0.0, 0.10, rho);
    }
    c *= u.beat.z;
    c += mix(near, vec3(1.0), 0.8) * exp(-rho * 17.0) * (1.0 + 1.2 * go) * (0.25 + 0.75 * u.beat.z);
    c += near * exp(-rho * 4.2) * (0.16 + 0.30 * go) * (0.4 + 0.6 * u.beat.z);
    return c + near * 0.022 * exp(-rho * 1.1); // the air around is never quite black
}

// The same show, 54:10: half a beat early a spot of the next colour is born in the middle; with the beat it has grown to a
// bright flower half as high as the window; by the next it has filled the whole tunnel with rings. One beat white-hot, one deep.
vec3 colourOf(float k) { return mod(k, 2.0) < 0.5 ? mix(pow(full(u.pal0.rgb), vec3(1.5)), vec3(1.0), 0.15) * 0.55 : pow(full(mod(k, 4.0) < 2.0 ? u.pal1.rgb : u.pal2.rgb), vec3(1.7)) * 0.36; }
vec3 tunnel(vec2 p)
{
    float rho = length(p) + 1e-4, a = atan(p.y, p.x), time = u.what.w;
    float k = floor(u.beat.x + 0.5), x = u.beat.x - k + 0.5; // the beat itself is at 0.5
    float wave = 0.10 * sin(a * 5.0 + time * 0.7 + k) + 0.06 * sin(a * 3.0 - time + k * 2.0) + 0.03 * sin(a * 11.0 + time * 1.3);
    float front = u.from.w * 0.060 * exp(5.83 * x - 1.74 * x * x) * (1.0 + wave);
    float in_ = 1.0 - smoothstep(0.82, 1.06, rho / front);
    vec3 mine = colourOf(k), last = colourOf(k - 1.0);
    float deep = log(rho) * (1.0 + 0.02 * sin(a * 2.0 + time * 0.3)) + 0.035 * sin(a + time * 0.5), run = u.beat.x * 0.55 + time * 0.10;
    // rings at three sizes, each brighter on some side of it
    float r1 = noise(deep * 9.0 - run * 9.0), r2 = noise(deep * 26.0 - run * 22.0 + 40.0), r3 = noise(deep * 70.0 - run * 50.0 + 90.0);
    float arc = 0.55 + 0.45 * sin(a * (1.0 + floor(3.0 * hash(floor(deep * 9.0 - run * 9.0)))) + 6.0 * r1 + time * 0.8);
    float rings = 0.9 * pow(r1, 4.0) * (0.3 + 1.1 * arc) + 1.1 * pow(r2, 7.0) * (0.4 + 0.8 * arc) + 0.5 * pow(r3, 9.0); // dark between them
    float flower = 1.0 - smoothstep(0.52, 0.80, x);
    vec3 c = mix(last, mine, in_) * rings * mix(0.55, 0.95, in_) * (1.0 - 0.45 * smoothstep(0.35, 0.0, x) * (1.0 - in_)) * smoothstep(0.02, 0.10, rho);
    c += mine * in_ * flower * (0.50 + 0.8 * rings) * (0.45 + 0.85 * smoothstep(front, front * 0.2, rho));
    c += mix(mine, vec3(1.0), 0.5) * exp(-rho * 26.0) * 0.5;
    c += mix(last, mine, in_) * 0.008;
    return c;
}

// A disc of light where each galaxy is: their threads stand in it, and near the core they melt into one light.
vec3 galaxy(vec3 way, vec4 at, vec3 n, float side)
{
    float open = u.pal2.w, lit = u.right.w, white = u.up.w, time = u.what.w;
    vec3 mine = mix(full(u.pal0.rgb), vec3(1.0), 0.75 * white), to = at.xyz - u.eye.xyz;
    float off = length(to - way * dot(to, way)) / at.w; // how far from its core we look past
    vec3 c = mix(mine, vec3(1.0), 0.75) * (1.3 * exp(-off * off * 260.0) + 0.5 * exp(-off * 16.0)) * lit;
    float down = dot(way, n);
    if (abs(down) > 0.03) {
        vec3 ex = normalize(cross(vec3(0.0, 0.0, 1.0), n)), ey = cross(n, ex), hit = u.eye.xyz + way * (dot(to, n) / down) - at.xyz; // (against z: they come to lie level, never upright towards us)
        vec2 q = vec2(dot(hit, ex), dot(hit, ey)) / at.w;
        float rad = length(q) + 1e-4, th = atan(q.y, q.x) * side;
        float turn = th + 3.6 * log(rad) - time * 0.16; // arms, wound the way the threads go
        float arms = 0.5 + 0.5 * sin(turn * 2.0) * (0.6 + 0.4 * sin(turn * 5.0 + 1.0)), wisps = noise2(vec2(turn * 3.0 + 9.0, rad * 15.0 - 0.5 * th));
        float disc = exp(-rad * 3.4) * smoothstep(1.15, 0.6, rad) * smoothstep(0.03, 0.25, abs(down));
        c += mine * disc * (0.16 + 0.80 * arms * (0.35 + 1.1 * wisps)) * 0.62 * lit * open;
    }
    return c;
}

float clouds(vec2 p)
{
    float s = 0.0, k = 0.5;
    for (int i = 0; i < 4; ++i) { s += k * noise2(p); p = vec2(p.x * 1.62 - p.y * 1.18, p.x * 1.18 + p.y * 1.62) + 3.7; k *= 0.5; }
    return s / 0.9375;
}
// The same, but heaped up in round heads with dark creases between them, as clouds are.
float heaps(vec2 p)
{
    float s = 0.0, k = 0.5;
    p = vec2(p.x * 0.83 - p.y * 0.56, p.x * 0.56 + p.y * 0.83);
    for (int i = 0; i < 5; ++i) { s += k * (1.0 - abs(2.0 * noise2(p) - 1.0)); p = vec2(p.x * 1.21 - p.y * 1.66, p.x * 1.66 + p.y * 1.21) + 5.3; k *= 0.52; }
    return s / 0.99;
}
vec3 oneOf(float pick) { return full(pick < 0.5 ? u.pal0.rgb : pick < 0.8 ? u.pal1.rgb : u.pal2.rgb); }

// 33:30 of the show: ten clean lines of light lie round it like the grooves of a record; those behind it are seen bent over
// it and, fainter, under it; blue air all around. The same numbers as in sim.comp.
float grooves(float rad, float th)
{
    float x = (rad - 1.0) / 0.15, line = floor(x + 0.5);
    if (line < 0.0 || line > 9.0) return 0.0;
    float d = abs(x - line), fast = u.what.w * 0.9 / pow(1.0 + 0.15 * line, 1.5);
    float runs = 0.45 + 0.85 * noise((th - fast) * 2.3 + line * 11.0) * (0.6 + 0.6 * noise((th - fast) * 9.0 + line * 5.0));
    return (smoothstep(0.34, 0.10, d) + 0.25 * smoothstep(0.5, 0.2, d)) * runs * (0.55 + 0.7 * hash(line * 3.7 + 1.0)) * (1.0 - 0.06 * line);
}
// 33:23 of the show: white filaments burst out of one point, and what is left of them closes to a small ring, which then grows.
float holeSize(float age) { return mix(0.16, 1.0, 1.0 - pow(1.0 - clamp((age - 0.7) / 2.8, 0.0, 1.0), 2.6)); }
float holeBorn(float age) { return 1.0 - smoothstep(0.35, 1.15, age); } // 1: all of it is still flying about
vec3 hole(vec3 way)
{
    const float R = 0.66;
    vec3 O = vec3(0.0, 0.12, -0.3), to = (O - u.eye.xyz) / holeSize(u.more.z), n = vec3(0.0, 0.975, 0.222), ez = vec3(0.0, -0.222, 0.975);
    float along = dot(to, way), off = length(way * along - to), outside = smoothstep(0.655, 0.675, off);
    vec3 v = (way * along - to) / max(off, 1e-4), near = full(u.pal0.rgb), c = vec3(0.0);
    float high = dot(v, u.up.xyz), go = u.pal1.w * exp(-3.0 * u.beat.w);
    float down = dot(way, n);
    if (abs(down) > 0.004) {
        float t = dot(to, n) / down;
        vec3 h = way * t - to;
        vec2 q = vec2(h.x / 0.82, dot(h, ez) / 0.72);
        float rad = length(q), s1 = q.y / max(rad, 1e-4), bent = smoothstep(0.02, 0.55, -s1) * exp(-0.9 * max(rad - 1.6, 0.0));
        float ring = (rad - 0.9 - 3.6 * u.beat.w) / 0.25; // a beat runs outwards over it
        float g = t > 0.0 && rad < 2.6 ? grooves(rad, atan(q.y, q.x)) * (1.0 + 1.6 * u.pal1.w * exp(-ring * ring)) : 0.0;
        c += mix(vec3(1.0), near, 0.30 + 0.12 * rad) * g * (1.0 - bent) * (s1 > 0.0 ? 1.0 : outside) * 0.85;
    }
    float over = (off / R - 1.10) / 0.22 + 1.0, th = atan(high, dot(v, u.right.xyz));
    c += mix(vec3(1.0), near, 0.25) * grooves(over, th * 0.7) * mix(0.28, 1.0, smoothstep(-0.35, 0.25, high)) * outside * 0.80;
    c *= 0.72 - 0.30 * dot(v, u.right.xyz) * smoothstep(0.3, 1.2, off); // what comes towards us is brighter
    float rim = (off - 0.69) / 0.013;
    c += mix(near, vec3(1.0), 0.8) * exp(-rim * rim) * 0.8;
    c += near * outside * (0.17 + 0.10 * go) * exp(-(off - R) * 2.6);
    float age = u.more.z, born = holeBorn(age);
    c *= 1.0 - born;
    if (age < 2.2) { // the flash it comes out of: a lying ellipse
        float far = length(to), flat_ = length(vec2(dot(v, u.right.xyz) * 0.55, high)) * off * holeSize(age), ease = smoothstep(0.0, 0.12, age);
        c += mix(near, vec3(1.0), 0.75) * (exp(-flat_ * flat_ * 9.0) * 1.3 * exp(-3.0 * age) + exp(-flat_ * 3.2) * 0.8 * exp(-2.4 * age)) * ease;
    }
    return c;
}

// --- places that are built of points, and the light in them ---------------------------------------------------------------
float FLOOR() { return u.flat0.w; }

// 24:10 of the show: light hangs down both sides of the hall like curtains, in folds; it lies in a pool on the floor, and
// the points of the arches glow. It goes on from the far end towards us.
vec3 arch(vec3 way)
{
    vec3 eye = u.eye.xyz, c = vec3(0.0);
    float time = u.what.w, sweep = u.eye.w, pick = hash_(sweep * 0.37 + 2.0), top = FLOOR() + 2.35, go = exp(-2.6 * u.beat.w) * u.pal1.w;
    vec3 light = oneOf(pick);
    float come = mix(-9.0, 4.0, smoothstep(0.0, 1.5, u.more.z)); // how far it is lit
    for (int k = 0; k < 4; ++k) { // two on either side, one behind the other
        float side = k % 2 == 0 ? -1.0 : 1.0, deep = k < 2 ? 1.13 : 0.98, t = (side * deep - eye.x) / way.x;
        if (t <= 0.05 || t > 14.0) continue;
        vec3 p = eye + way * t;
        float z = p.z - time * 0.45, h = (p.y - FLOOR()) / (top - FLOOR());
        if (h < 0.0 || h > 1.15) continue;
        float sway = 0.05 * sin(p.y * 2.2 + time * 0.8 + z * 1.4);
        float folds = noise((z + sway) * 3.4 + float(k) * 31.0), fine = noise((z + sway) * 17.0 + float(k) * 13.0);
        float cloth = smoothstep(0.28, 0.85, folds) * (0.45 + 0.8 * fine);
        float ends = 0.08 + 0.30 * noise(z * 1.3 + float(k) * 7.0); // some hang lower than others
        float body = cloth * smoothstep(ends, ends + 0.35, h) * (1.0 - smoothstep(0.90, 1.12, h)) * (0.25 + 0.95 * h);
        float lit = mod(sweep, 2.0) < 0.5 ? smoothstep(-0.5, 0.5, side) : smoothstep(0.5, -0.5, side);
        float far = exp(-t * 0.21) * smoothstep(0.0, 0.9, t) * smoothstep(come, come - 1.2, p.z);
        c += mix(light, vec3(1.0), 0.18 * h) * body * mix(0.22, 0.95, lit) * far * (k < 2 ? 1.0 : 0.55);
    }
    for (int k = 0; k < 10; ++k) { // a breath of light on every arch; a beat runs through them towards us
        float z = -8.0 + mod(float(k) * 1.15 + time * 0.45, 11.5), t = (z - eye.z) / way.z;
        if (t <= 0.2) continue;
        vec2 p = (eye + way * t).xy;
        float y = p.y - (FLOOR() + 1.35), d = y > 0.0 ? length(vec2(p.x, y)) - 1.22 : abs(p.x) - 1.22;
        if (p.y < FLOOR()) continue;
        float wave = (z + 7.0 - 13.0 * u.beat.w) / 1.6;
        c += mix(light, vec3(1.0), 0.6) * exp(-abs(d) * 22.0) * (0.10 + 0.85 * u.pal1.w * exp(-wave * wave)) * smoothstep(come, come - 1.2, z) * exp(-t * 0.10);
    }
    if (way.y < -0.01) {
        vec3 p = eye + way * ((FLOOR() - eye.y) / way.y);
        if (p.z > -9.0) {
            float gloss = 0.6 + 0.7 * noise2(vec2(p.x * 9.0, (p.z - time * 0.45) * 1.6));
            c += light * exp(-p.x * p.x * 1.1) * (0.10 + 0.20 * go) * gloss * smoothstep(come, come - 1.2, p.z) * exp(-0.10 * distance(p, eye));
        }
    }
    float end = length((eye + way * ((-9.0 - eye.z) / min(way.z, -0.05))).xy - vec2(0.0, 0.1));
    return c + mix(light, vec3(1.0), 0.4) * exp(-end * 1.4) * (0.10 + 0.22 * go);
}

// Two loudspeakers: light on the cones as on drawn metal, and rings of it that leave them with every beat.
vec3 speakers(vec3 way)
{
    vec3 eye = u.eye.xyz, c = vec3(0.0);
    for (int k = 0; k < 2; ++k) {
        float side = k == 0 ? -1.0 : 1.0;
        vec3 O = vec3(side * 2.0, 0.22, -1.5), ax = normalize(vec3(-side * 0.45, 0.0, 1.0)), ex = normalize(cross(vec3(0.0, 1.0, 0.0), ax)), ey = cross(ax, ex);
        float t = dot(O - eye, ax) / dot(way, ax);
        if (t <= 0.0) continue;
        vec3 h = eye + way * t - O;
        vec2 q = vec2(dot(h, ex), dot(h, ey)) / 1.05;
        float r = length(q), a = atan(q.y, q.x), lit = mod(u.eye.w + float(k), 2.0) < 0.5 ? 1.0 : 0.28, kick = exp(-5.0 * u.beat.w) * u.pal1.w * lit;
        vec3 cone = full(u.pal0.rgb), cap = full(u.pal1.rgb);
        float sheen = pow(0.5 + 0.5 * cos(2.0 * (a - 0.9) - 0.5 * u.beat.y), 3.0) + 0.6 * pow(0.5 + 0.5 * cos(2.0 * (a + 0.8)), 8.0);
        float in_ = smoothstep(0.84, 0.78, r) * smoothstep(0.28, 0.32, r);
        c += cone * in_ * (0.10 + 0.36 * sheen) * (0.35 + 0.9 * r) * lit * (1.0 + 0.8 * kick);
        float ball = r / 0.30;
        if (ball < 1.0) c += mix(cap, vec3(1.0), 0.55 * exp(-dot(q - vec2(-0.08, 0.10), q - vec2(-0.08, 0.10)) * 90.0)) * (0.30 + 0.45 * sqrt(1.0 - ball * ball)) * lit * (0.75 + 0.9 * kick) * smoothstep(1.0, 0.93, ball);
        c += mix(cone, vec3(1.0), 0.55) * (exp(-pow((r - 1.0) / 0.035, 2.0)) * 0.50 + exp(-pow((r - 0.86) / 0.022, 2.0)) * 0.22) * lit;
        c += cone * smoothstep(1.0, 1.03, r) * exp(-(r - 1.0) * 2.8) * (0.11 + 0.30 * kick);
        for (int b = 0; b < 2; ++b) { // the last two beats, each on the side that was lit
            float age = b == 0 ? u.beat.w : u.more.x, strong = b == 0 ? u.pal1.w : u.more.y, was = mod(u.eye.w - float(b) + float(k), 2.0) < 0.5 ? 1.0 : 0.25;
            float ring = (r - 1.0 - 2.6 * age) / (0.05 + 0.10 * age);
            c += mix(cone, vec3(1.0), 0.45) * exp(-ring * ring) * strong * was * exp(-2.8 * age) * 0.55 * smoothstep(1.0, 1.06, r);
        }
    }
    return c;
}

// The panels between the ribs of the dome, lit in groups as the ribs are, and the light along its foot.
vec3 dome(vec3 way)
{
    vec3 eye = u.eye.xyz, O = vec3(0.0, FLOOR(), -0.7), to = eye - O, c = vec3(0.0);
    float b = dot(to, way), q = b * b - dot(to, to) + 2.7 * 2.7 * 1.02;
    if (q <= 0.0) return c;
    vec3 p = to + way * (sqrt(q) - b);
    if (p.y > 0.0 && p.z < 1.2) {
        float th = asin(clamp(p.y / 2.72, 0.0, 1.0)), phi = atan(p.x, -p.z), x = (phi / 2.05 + 1.0) * 17.0;
        for (int k = -1; k <= 1; ++k) { // soft across the next ribs
            float rib = floor(x) + float(k);
            if (rib < 0.0 || rib > 33.0) continue;
            float on = hash_(floor(rib / 5.0) * 1.9 + u.eye.w * 0.37) > 0.45 ? 1.0 : 0.16, d = x - rib - 0.5, run = th / 1.5 - 1.9 * u.beat.w + 0.2;
            vec3 light = oneOf(hash_(rib * 2.17 + 5.0 + u.ahead.w * 0.618));
            c += light * exp(-d * d * 2.2) * on * (0.045 + 0.13 * exp(-th * 2.6) + 0.30 * u.pal1.w * exp(-run * run * 40.0)) * (0.75 + 0.4 * noise(th * 9.0 - u.what.w * 0.5 + rib * 5.0));
        }
        c += mix(full(u.pal0.rgb), vec3(1.0), 0.45) * exp(-th * 16.0) * (0.28 + 0.2 * u.beat.y);
    }
    if (way.y < -0.01) {
        vec3 f = eye + way * ((FLOOR() - eye.y) / way.y) - O;
        float r = length(f.xz) / 2.7;
        if (r < 1.0) c += full(u.pal0.rgb) * (0.03 + 0.20 * pow(r, 7.0)) * (0.6 + 0.8 * noise2(f.xz * vec2(5.0, 9.0)));
    }
    return c;
}

// The spray inside the fountain's bell: brightest along its edge, falling in veils, and the basin it lands in.
vec3 fountain(vec3 way)
{
    vec3 eye = u.eye.xyz, c = vec3(0.0);
    float time = u.what.w, bass = u.beat.y, go = exp(-3.0 * u.beat.w) * u.pal1.w, high = 1.85 + 0.5 * bass;
    vec3 p = eye + way * ((-0.35 - eye.z) / min(way.z, -0.05)), near = full(u.pal0.rgb), other = full(u.pal1.rgb);
    float h = (p.y - FLOOR()) / high;
    if (h > 0.0 && h < 1.0) {
        float f = 1.0 - sqrt(1.0 - h), wide = 1.6 * (1.0 - 0.94 * pow(f, 1.6)) + 0.02, d = abs(p.x) / wide;
        float a = asin(clamp(p.x / wide, -1.0, 1.0)), veil = noise(a * 9.0 + 3.0 * noise(time * 0.1)) * 0.6 + 0.6 * noise2(vec2(a * 22.0, f * 5.0 + time * 1.1));
        float body = d < 1.0 ? 0.06 + 0.34 * pow(d, 5.0) : 0.40 * exp(-(d - 1.0) * wide * 13.0);
        c += mix(near, other, smoothstep(0.35, 0.75, noise(a * 2.0 + 5.0 + u.ahead.w))) * body * (0.25 + 1.0 * veil * veil) * (0.75 + 0.7 * go) * (1.0 - 0.45 * h);
    }
    float tip = length(vec2(p.x, (p.y - FLOOR() - high) * 1.3));
    c += mix(near, vec3(1.0), 0.6) * exp(-tip * 5.5) * (0.22 + 0.45 * go);
    if (way.y < -0.01) {
        vec3 w = eye + way * ((FLOOR() - eye.y) / way.y) - vec3(0.0, 0.0, -0.35);
        float r = length(w.xz / vec2(1.6, 0.85)), ring = (r - 1.0 - 1.1 * u.beat.w) / 0.10;
        float water = 0.5 + 0.9 * noise2(vec2(r * 14.0 - time * 1.6, atan(w.z, w.x) * 3.0));
        c += mix(near, vec3(1.0), 0.45) * (exp(-pow((r - 1.0) / 0.12, 2.0)) * 0.16 + exp(-max(r - 1.0, 0.0) * 2.2) * 0.10 * water + exp(-ring * ring) * u.pal1.w * exp(-2.5 * u.beat.w) * 0.45);
    }
    return c;
}

// Cones of light in the haze under the lamps, and the pools they throw. The lamps stand where sim.comp has them.
vec3 lampLight(vec3 way)
{
    vec3 c = vec3(0.0), eye = u.eye.xyz;
    float time = u.what.w, floorY = u.flat0.w, mode = mod(u.eye.w, 4.0);
    for (int k = 0; k < 12; ++k) {
        float lamp = float(k), side = mod(lamp, 2.0) < 0.5 ? -1.0 : 1.0, row = floor(lamp * 0.5);
        float on = mode < 0.5 ? 1.0 : mode < 1.5 ? step(mod(row, 2.0), 0.5) : mode < 2.5 ? step(0.5, mod(row, 2.0)) : step(0.5, hash_(lamp * 3.7 + u.eye.w * 0.37));
        if (on < 0.5) continue;
        vec3 light = oneOf(hash_(u.ahead.w * 0.618 + 0.3 * step(2.5, row)));
        vec3 head = vec3(side * (0.95 + 0.30 * row), 1.28 - 0.06 * row, 0.35 - 0.85 * row);
        vec3 dir = normalize(vec3(side * (0.10 + 0.22 * sin(time * 0.45 + row * 0.9)), -1.0, 0.12 * sin(time * 0.37 + row * 1.7)));
        float far = (floorY - head.y) / dir.y;
        vec3 w0 = eye - head;
        float b = dot(way, dir), d = dot(way, w0), e = dot(dir, w0), t = clamp((e - b * d) / max(1.0 - b * b, 1e-3), 0.0, far);
        vec3 at = head + dir * t;
        float s = max(dot(at - eye, way), 0.05), gap = length(eye + way * s - at), wide = 0.15 * t + 0.022;
        float smoke = 0.65 + 0.7 * noise2(vec2(at.x * 2.0 + gap * 3.0 + lamp * 7.0, at.y * 2.6 - time * 0.22));
        float beam = exp(-gap * gap / (wide * wide) * 1.7) / (0.30 + 2.4 * t / far) * smoke * smoothstep(far * 1.02, far * 0.8, t);
        c += mix(light, vec3(1.0), 0.55 * exp(-5.0 * t / far)) * beam * 0.34;
        float flare = length(cross(way, head - eye));
        c += mix(light, vec3(1.0), 0.7) * (exp(-flare * flare * 420.0) * 1.2 + 0.10 * exp(-flare * 7.0));
        if (way.y < -0.01) {
            vec3 f = eye + way * ((floorY - eye.y) / way.y) - (head + dir * far);
            c += light * exp(-dot(f.xz, f.xz) / (0.026 * far * far) * 1.6) * 0.30;
        }
    }
    return c;
}

// Smoke that is lit from the ground: a soft column round the threads of each plume.
vec3 smoke(vec3 way)
{
    vec3 c = vec3(0.0), eye = u.eye.xyz;
    float time = u.what.w, floorY = u.flat0.w;
    for (int k = 0; k < 7; ++k) {
        float src = float(k), pick = hash_(src * 1.7 + u.ahead.w * 0.37), on = hash_(src * 3.1 + u.ahead.w * 0.77) > 0.4 ? 1.0 : 0.10;
        vec3 r = hash3(src * 3.71 + 1.0);
        vec3 at = vec3((src / 6.0 - 0.5) * 5.4 + (r.x - 0.5) * 0.5, floorY, -2.3 + 2.4 * r.y);
        if (abs(at.x) < 0.8) at.z = -1.7 - r.y;
        vec3 light = oneOf(pick);
        vec3 p = eye + way * ((at.z - eye.z) / min(way.z, -0.05));
        float h = (p.y - floorY) / 2.9;
        if (h < -0.12 || h > 1.45) continue;
        float hp = max(h, 0.0); // below its foot it goes on a little, fading: no hard line on the ground (2026-12-20)
        float bend = (noise(hp * 2.6 - time * 0.16 + src * 9.0) - 0.5) * 1.1 * hp, wide = 0.16 + 0.50 * hp, d = (p.x - at.x - bend) / wide;
        if (abs(d) > 2.6) continue;
        vec2 m = vec2((p.x - bend) * 3.4 + src * 5.0, p.y * 2.6 - time * 0.62);
        float body = heaps(m * 0.8 + 0.8 * (vec2(clouds(m * 0.9 + 4.0), clouds(m * 0.9 + 9.0)) - 0.5));
        body = smoothstep(0.25, 0.95, body);
        // It thins out upwards and fades into the ground below, never cut off (the near columns used to end in a flat line).
        float ends = smoothstep(-0.12, 0.12, h) * (1.0 - smoothstep(0.55, 1.4, h));
        c += mix(light, vec3(1.0), 0.45 * exp(-hp * 12.0)) * ends * exp(-d * d * 1.1) * exp(-hp * 1.9) * (0.05 + 0.95 * body * body) * on * 1.25;
    }
    return c;
}

// The first minute of the show: a black sky, and with the beat a light goes off somewhere inside the clouds and shows them
// from within: up in a tenth of a second, held for a moment, gone after a second. Never twice in the same place.
vec3 thunder(vec3 way)
{
    float time = u.what.w;
    vec2 q = vec2(atan(way.x, -way.z), way.y) * 3.7, drift = vec2(time * 0.020, -time * 0.008);
    vec2 bend = vec2(clouds(q * 1.3 + drift), clouds(q * 1.3 + 7.3 - drift)) - 0.5;
    float thick = clouds(q * 0.9 - drift + 2.0), body = smoothstep(0.22, 0.95, heaps(q * 1.15 + 0.9 * bend + drift) * (0.45 + 0.95 * thick));
    vec3 near = pow(full(u.pal0.rgb), vec3(1.3)), other = pow(full(u.pal1.rgb), vec3(1.3)), c = near * 0.012 * body;
    for (int k = 0; k < 3; ++k) { // the last two beats, and one that wanders about faintly
        float age = k == 0 ? u.beat.w : u.more.x, strong = k == 0 ? u.pal1.w : u.more.y, id = u.flat1.w - float(k);
        vec2 at = vec2((hash_(id * 1.7 + 0.3) - 0.5) * 3.0, hash_(id * 2.9 + 1.1) * 1.25 - 0.35);
        float lit = strong * smoothstep(0.0, 0.07, age) * exp(-3.4 * max(age - 0.22, 0.0));
        if (k == 2) { at = vec2(1.1 * sin(time * 0.21), 0.25 + 0.4 * sin(time * 0.33 + 1.0)); lit = 0.16 + 0.08 * sin(time * 0.9); }
        if (lit < 0.004) continue;
        vec2 to = at - q - 0.7 * bend;
        float d = length(to), size = 0.60 + 0.50 * strong;
        vec2 nearer = q + to / max(d, 0.05) * 0.10;
        float before = smoothstep(0.22, 0.95, heaps(nearer * 1.15 + 0.9 * bend + drift) * (0.45 + 0.95 * thick)); // how thick it is towards the light
        float shade = clamp(0.55 + 1.6 * (body - before), 0.10, 1.5);
        vec3 paint = mix(mix(near, other * 0.7, 0.8 * smoothstep(0.25, 1.4, d)), vec3(1.0), 0.75 * exp(-d * d * 16.0));
        c += paint * lit * (exp(-d * d / (size * size) * 1.5) * (0.04 + 1.15 * body) * shade + 0.55 * exp(-d * d * 14.0) * (0.3 + body) + 0.05 * exp(-d * 1.5));
    }
    return c;
}

// 13:20 of the show: the edge of a world glows low over the ground, rays stand up from it in a fan, and with every beat a
// few others of them flare, in another colour.
vec3 aurora(vec2 q)
{
    q /= u.from.w; // half the window is 1
    float time = u.what.w, edge = 0.05 + 0.13 * q.x + 0.11 * q.x * q.x, d = q.y - edge, a = atan(q.y + 0.10, q.x) / 3.14159, rho = length(q + vec2(0.0, 0.10));
    vec3 near = full(u.pal0.rgb), c = vec3(0.0);
    float above = smoothstep(-0.02, 0.12, d);
    float veil = pow(noise(a * 17.0 + time * 0.10), 2.0) * 0.75 + pow(noise(a * 46.0 - time * 0.16 + 30.0), 3.0) * 0.8 + 0.35 * pow(noise(a * 130.0 + time * 0.2 + 70.0), 4.0);
    veil *= 0.6 + 0.8 * noise(a * 5.0 - time * 0.2 + 11.0);
    c += near * veil * above * smoothstep(0.02, 0.35, rho) * exp(-rho * 1.55) * (0.46 + 0.22 * u.beat.y);
    for (int k = 0; k < 8; ++k) {
        bool last = k < 4;
        float age = last ? u.beat.w : u.more.x, strong = last ? u.pal1.w : u.more.y, id = (u.flat1.w - (last ? 0.0 : 1.0)) * 4.0 + float(k % 4);
        float lit = strong * smoothstep(0.0, 0.04, age) * exp(-2.0 * age);
        if (lit < 0.01) continue;
        float h1 = hash_(id * 1.31 + 0.7), h2 = hash_(id * 2.17 + 3.1), h3 = hash_(id * 3.71 + 5.9), from = 0.10 + 0.45 * h2, len = 0.7 + 0.9 * h3;
        float wide = 0.010 + 0.022 * h2, off = a - (0.10 + 0.80 * h1) + 0.010 * sin(rho * 6.0 + id + time);
        float fine = 0.55 + 0.8 * noise(off * 420.0 + id * 5.0);
        float ray = exp(-off * off / (wide * wide)) * fine * smoothstep(from, from + 0.12, rho) * (1.0 - smoothstep(from + 0.25 * len, from + len, rho));
        c += mix(oneOf(h3), vec3(1.0), 0.35 * (1.0 - smoothstep(from, from + 0.5, rho))) * ray * lit * 1.25 * above;
    }
    float bright = 0.35 + 0.65 * smoothstep(-1.4, 0.5, q.x);
    c += mix(near, vec3(1.0), 0.55) * (exp(-d * d * 1400.0) * 0.75 + exp(-d * d * 120.0) * 0.16) * bright;
    c += near * (exp(-abs(d) * 4.5) * 0.17 * bright + 0.055 * exp(-rho * 0.8));
    return c;
}

// 45:31 of the show: a bright sun behind the subject, and soft broad rays all around it, others with every beat.
vec3 sunRays(vec2 q)
{
    q /= u.from.w;
    float rho = length(q) + 1e-4, a = atan(q.y, q.x) / TAU, time = u.what.w, go = u.pal1.w * exp(-2.6 * u.beat.w);
    vec3 near = full(u.pal0.rgb), c = vec3(0.0);
    float n[3] = float[3](9.0, 15.0, 26.0);
    for (int k = 0; k < 3; ++k) {
        float s = (a + time * 0.006 * (k == 1 ? -1.0 : 1.0)) * n[k], cell = mod(floor(s), n[k]), id = cell + float(k) * 41.0;
        float on = hash_(id * 1.9 + u.ahead.w * 0.77), d = fract(s) - 0.5 - 0.22 * (hash_(id) - 0.5);
        float wide = 0.13 + 0.17 * hash_(id * 2.3);
        vec3 light = oneOf(hash_(id * 1.7 + u.ahead.w * 0.37));
        c += mix(light, vec3(1.0), 0.25 * exp(-rho * 2.0)) * exp(-d * d / (wide * wide)) * (on > 0.45 ? on : 0.10) * smoothstep(0.10, 0.45, rho) * exp(-rho * 0.95);
    }
    c *= 0.42 + 0.35 * go;
    float ball = rho / (0.40 * (1.0 + 0.10 * u.beat.y));
    c += mix(near, vec3(1.0), 0.70) * (smoothstep(1.10, 0.75, ball) * 0.06 + exp(-ball * ball * 2.2) * 0.62) * (0.75 + 0.6 * go);
    return c + near * exp(-rho * 2.3) * (0.22 + 0.25 * go);
}


// The white ring of ILLENIUM's show (24:30 to 25:46 of the recording), there of feathers, here of grains, kept simple.
// light.frag and sim.comp know the same numbers. Measured: it goes off around everything, draws away above us ever more
// slowly, and is still there when the next one comes.
const float RINGY = 1.30;
float ringSize(float age) { return 0.36 + 1.16 * exp(-0.93 * age); }
float ringEdge(float a, float age) { return 0.016 * sin(a * 3.0 + 2.0) + 0.012 * sin(a * 8.0 - age * 2.0); }

// Once more: with the first beat of every bar a ring of feathers goes off around everything and draws away above us; with every
// other beat a white surf stands up all along the ground. Large feathers tumble down through it.
vec3 feathers(vec3 way, vec2 p)
{
    vec3 eye = u.eye.xyz, near = full(u.pal0.rgb), white = mix(near, vec3(0.88, 0.94, 1.0), 0.74), c = vec3(0.0);
    float time = u.what.w, age = u.at1.x, loud = u.at1.y, surf = max(u.at1.w, 0.0), dip = max(-u.at1.w, 0.0);
    vec2 m = (eye + way * ((-0.34 - eye.z) / way.z)).xy * 4.6 / 4.94; // as at the place of the cover, half the window high is 1
    float side = m.x * m.x;
    // the air: clear and full of colour over the middle, nearly black at both sides. The numbers are the picture's own, taken back through final.frag.
    float from = length((m - vec2(u.at0.x, -0.25)) * vec2(0.80, 0.85));
    float air = 0.31 * exp(-1.15 * from * from) + 0.065;
    air *= 1.0 - 0.28 * dip;
    air = mix(air, 0.20, 0.55 * surf);
    c += near * air * (0.9 + 0.2 * u.beat.y);
    // the rings: only the haze between the grains
    if (loud > 0.01) {
        vec2 w0 = (eye + way * ((-1.0 - eye.z) / way.z)).xy * 4.6 / 5.6 - vec2(0.0, RINGY);
        for (int k = 0; k < 2; ++k) {
            float old = k == 0 ? age : u.at1.z;
            if (old > 12.0) continue;
            vec2 w = w0;
            if (k == 0) { float cs = cos(u.flat0.y), sn = sin(u.flat0.y); w = vec2(w.x * cs + w.y * sn, w.y * cs - w.x * sn); }
            w.x /= u.flat0.z;
            float rad = length(w), R = ringSize(old);
            vec2 round_ = w / max(rad, 1e-3);
            float sideways = abs(round_.x), a = atan(round_.y, round_.x);
            R += ringEdge(a, old);
            float torn = clouds(round_ * 6.0 + rad * 3.0 - vec2(old * 1.1, old * 1.7) + 20.0 + 30.0 * float(k)) - 0.5;
            float wide = 0.085 * (1.0 + 1.1 * sideways), x = (rad - R) / wide + torn * 1.1 - 0.5;
            float out_ = x > 0.0 ? x / (1.0 + 30.0 * exp(-11.0 * old)) : x; // at first everything outside it is white
            float core = exp(-out_ * out_ * 0.75), lit = loud * smoothstep(5.5, 3.0, old);
            c += white * core * (0.20 + 0.28 * torn) * lit * (1.0 + 2.5 * exp(-9.0 * old));
            c += near * (0.20 * exp(-0.45 * abs(x)) + (k == 0 ? 0.10 * exp(-0.35 * old) * (1.0 - smoothstep(-2.0, 0.3, x)) : 0.0)) * lit;
        }
        c += mix(near, white, 0.35) * 0.95 * loud * exp(-age * age * 60.0); // the flash is light blue, not white
    }
    // the surf: white at once over the whole width, for 0.28 s, and gone at once
    float ground = -0.64 - 0.085 * side; // we stand on something round
    if (surf > 0.005) {
        float torn = clouds(m * vec2(3.2, 4.0) + vec2(0.0, -time * 0.8) + 40.0 + 3.1 * u.eye.w) - 0.5;
        float top = -0.36 + 0.17 * side + 0.10 * torn;
        c += mix(near, white, 0.6) * surf * 0.20 * (1.0 - smoothstep(top - 0.06, top + 0.13 + 0.05 * side, m.y));
        c += mix(near, white, 0.45) * surf * 0.22 * exp(-4.5 * max(m.y - top, 0.0)) * (0.8 + 0.8 * torn);
    }
    // where the artist's mark hangs it is darker, so that white stands out from white
    if (u.at0.z > 0.01) { vec2 d = (m - u.at0.xy) / vec2(u.at0.z + 0.16, 0.40); c *= 1.0 - (0.45 + 0.35 * max(surf, exp(-3.0 * age) * loud)) * u.at0.w * exp(-dot(d, d) * dot(d, d) * 0.8); }
    // the ground: deep colour, a bright edge, what stands on it lies in it as light
    float under = ground - m.y;
    if (under > -0.04) {
        float lay = exp(-0.55 * side), in_ = smoothstep(-0.012, 0.02, under);
        vec3 deep = near * near * (0.30 + 0.55 * surf + 0.12 * u.beat.y) * lay * exp(-1.2 * max(under, 0.0)) + near * 0.10 * lay;
        vec2 d = vec2(m.x - u.at0.x, under - 0.07) * vec2(1.7, 7.0);
        deep += mix(near, white, 0.45) * (0.34 * exp(-dot(d, d)) + (0.10 + 0.55 * surf) * exp(-max(under, 0.0) * 34.0) * lay) * (1.0 - 0.3 * dip);
        c = mix(c, deep, in_);
    }
    return c;
}


// ILLENIUM's rope of light (32:31 of the recording). sim.comp and light.frag know the same numbers.
// How far its middle is off to the side at this height: it stands still at its foot.
float ropeMid(float y, float t) { return (0.150 * sin(y * 2.3 + t * 1.5) + 0.060 * sin(y * 5.1 - t * 2.3) + 0.014 * sin(y * 12.0 + t * 4.0)) * smoothstep(-1.0, -0.1, y); }
// Since a drum tore at it: 0.25 s farther and farther, and thin again at once.
float ropePull(float since) { return (0.22 + 0.78 * min(since / 0.20, 1.0)) * (1.0 - smoothstep(0.25, 0.31, since)); }
float ropeCurl(float s, float c) { return smoothstep(0.0, 1.0, clamp(c * 1.8 - 0.8 * (1.0 - s), 0.0, 1.0)); } // from the top down

vec3 ropeGlow(vec3 way)
{
    vec3 eye = u.eye.xyz, near = full(u.pal0.rgb);
    vec2 m = (eye + way * (-eye.z / way.z)).xy;
    float since = u.at1.x, hard = u.at1.y, curl = smoothstep(0.2, 0.9, u.at1.w), time = u.what.w, fl = hard * (since < 0.28 ? min(since / 0.05, 1.0) : exp(-(since - 0.28) / 0.05));
    float off = abs(m.x - ropeMid(m.y, time));
    vec3 c = near * (0.065 * exp(-off * 3.6) + 0.018 * exp(-off * 0.9)) * (1.0 + 0.2 * u.beat.y) * (1.0 - curl);
    c += mix(near, vec3(1.0), 0.18) * fl * (0.15 * exp(-off * 2.6) + 0.055 * exp(-off * 0.8)) * (1.0 - 0.5 * curl);
    vec2 q = (m - vec2(0.0, 0.04)) / vec2(1.32, 1.0);
    float a = atan(q.y, q.x), gone = smoothstep(-0.75, -0.95, sin(a)), ring = abs(length(q) - 0.94);
    c += near * curl * (0.09 * exp(-ring * 3.4) * (1.0 - gone) + 0.030 * exp(-length(q) * 0.8) + 0.075 * exp(-ring * 2.4) * fl);
    c += near * near * 0.26 * exp(-length((m - vec2(0.0, -1.10)) * vec2(1.1, 1.7)) * 2.8) * (0.8 + 0.5 * fl); // at its foot
    return c;
}

// Four large balls of light, or a net of small ones, see Conductor::placeNodes. Hot and white in the middle, with an edge, and much light around them.
vec3 nodeGlow(vec3 way)
{
    vec3 eye = u.eye.xyz, near = full(u.pal0.rgb), c = vec3(0.0), all = vec3(0.0);
    int many = int(u.at1.x);
    for (int k = 0; k < many; ++k) {
        vec3 to = u.node[k].xyz - eye;
        float along = dot(to, way), r = u.node[k].w, off = length(to - way * along) / r, far = exp(-0.10 * max(along - 4.6, 0.0));
        vec3 light = u.lamp[k].rgb;
        float most = max(light.r, max(light.g, light.b));
        light = most * full(light + 1e-4) * far;
        light = pow(light, vec3(1.25));
        // air that the lamp lights: much close to it, little far away
        c += light * (0.16 * most * exp(-off * 0.75) + 0.085 / (1.0 + 0.30 * off * off) + 0.020 * most / (1.0 + 0.030 * off * off * r * 4.0));
    }
    c += near * 0.0035;
    return c;
}

// Only a haze: red over the subject, white where the threads have just turned white.
vec3 currentGlow(vec3 way)
{
    vec3 eye = u.eye.xyz, near = full(u.pal0.rgb);
    vec2 m = (eye + way * ((-0.6 - eye.z) / way.z)).xy * 4.6 / 5.2;
    float time = u.what.w, torn = clouds(m * 1.8 + vec2(time * 0.05, -time * 0.08));
    vec3 c = mix(near, near * near, 0.7) * 0.085 * smoothstep(0.45, 0.80, torn) * torn * exp(-0.5 * dot(m - vec2(0.0, 0.5), m - vec2(0.0, 0.5)) * vec2(0.4, 1.0).x) * (0.7 + 0.8 * u.beat.y);
    for (int k = 0; k < 2; ++k) {
        vec3 a = hash3(floor(u.at1.z) * 0.373 + float(k) * 3.1);
        vec2 d = m - vec2((k == 0 ? -1.0 : 1.0) * (1.05 + 0.55 * a.x), 0.05 + 0.75 * a.y);
        c += mix(near, vec3(0.9, 0.93, 1.0), 0.55) * (k == 0 ? u.at1.x : u.at1.y) * 0.09 * exp(-2.2 * dot(d, d)) * (0.3 + torn);
    }
    return c;
}

// ILLENIUM's ball of flakes (60:16 of the recording). sim.comp and light.frag know the same numbers.
const vec3 BALL = vec3(0.0, 0.24, -1.35), CORE = vec3(0.04, -0.565, 0.824); // its middle; from there the way to its core
const float ROUND = 1.04; // half the height of the picture across, a little above its middle, with room all round for what flies off it
// How much light falls on this place of it (from its middle, 1 is its surface).
float ballLight(vec3 n) { vec3 d = n - u.node[0].xyz; return u.lamp[0].x * exp(-dot(d, d) / (u.node[0].w * u.node[0].w)); }
// Where its surface is closed, a white cloud (1), and where one looks between the flakes into the dark (0).
float ballFull(vec3 n, float t)
{
    float s = 0.47 + 0.30 * sin(n.x * 3.9 + 1.6 * sin(n.y * 2.7 + t) + 0.6) + 0.22 * sin(n.y * 5.1 - 1.4 * sin(n.x * 3.3 - t) + n.z * 2.0) + 0.10 * sin(n.x * 11.0 + 3.0 * sin(n.y * 7.0)) * sin(n.y * 13.0 + 1.0);
    vec3 d = n - vec3(0.18, 0.30, 0.93);
    return smoothstep(0.27, 0.46, s - 0.62 * exp(-dot(d, d) * 9.0));
}
// The lines from pole to pole: where the poles are.
const vec2 POLES = vec2(1.42, -0.92); // half the way between them; how high
// How much light a wave has brought here. x: its age, 1 when it has crossed the picture; y: how strong; w: from which side.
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
// The windows of the broken rings: the angle, half as wide, from how far to how far out.
vec4 windowAt(int k, float set_)
{
    const vec4 all[9] = vec4[9](vec4(3.27, 1.30, 0.26, 0.74), vec4(1.07, 0.55, 0.26, 0.92), vec4(2.28, 0.16, 0.36, 0.84), vec4(-0.62, 0.30, 0.42, 0.92), vec4(0.92, 0.58, 1.04, 2.40),
                                vec4(3.28, 0.15, 1.08, 1.50), vec4(-0.42, 0.11, 1.35, 1.70), vec4(2.34, 0.06, 1.15, 1.40), vec4(4.71, 0.07, 0.26, 0.84));
    vec4 a = all[k];
    if (set_ > 0.5) { a.x = (mod(set_, 2.0) > 0.5 ? 3.14159 - a.x : a.x) + 0.8 * (hash_(set_ * 0.713) - 0.5) + 0.35 * (hash_(set_ * 1.9 + float(k)) - 0.5); a.y *= 0.8 + 0.5 * hash_(set_ * 2.3 + float(k)); }
    return a;
}

vec3 tinted(float n) // a grey one would only be a white flash: its place is taken by a neighbour of the first (also in paint.comp)
{
    vec3 near = full(u.pal0.rgb), c = full(n < 0.5 ? u.pal0.rgb : n < 1.5 ? u.pal1.rgb : u.pal2.rgb);
    if (n < 0.5) return near;
    float rich = max(c.r, max(c.g, c.b)) - min(c.r, min(c.g, c.b));
    return mix(near * 0.75 + (n < 1.5 ? near.gbr : near.brg) * 0.38, c, smoothstep(0.25, 0.55, rich));
}

// The haze that fills the ball where light falls on it, with darker holes, and what is torn off it on all sides.
vec3 shellGlow(vec3 way)
{
    vec3 eye = u.eye.xyz, near = tinted(u.at1.w), white = mix(near, vec3(0.88, 0.94, 1.0), 0.62), c = vec3(0.0), o = eye - BALL;
    float b = dot(o, way), e = dot(o, o) - ROUND * ROUND, h = b * b - e, core = u.at1.y, air = u.at1.z;
    vec3 closest = o - way * b;
    float out_ = length(closest) / ROUND;
    vec2 m = closest.xy / ROUND;
    if (h > 0.0) {
        vec3 n = (o + way * (-b - sqrt(h))) / ROUND;
        float angle = 1.0 - dot(n, CORE), holes, closed = ballFull(n, u.at1.x * 0.02);
        vec2 at = mat2(0.80, 0.60, -0.60, 0.80) * n.xy * 2.1 + vec2(2.3, -1.4) * n.z + vec2(0.0, u.at1.x * 0.05) + 20.0;
        at += 0.55 * vec2(sin(at.y * 2.3), sin(at.x * 1.9 + 1.0)); // or one sees the squares the noise is made of
        holes = smoothstep(0.30, 0.70, clouds(at));
        float lit = ballLight(n);
        c += mix(near, white, 0.70 + 0.30 * holes) * closed * (0.22 + 0.75 * lit) * (0.66 + 0.40 * holes) * smoothstep(1.00, 0.965, out_ + 0.10 * (clouds(m * 5.0 + 9.0) - 0.5));
        c += near * near * (0.05 + 0.20 * lit) * (1.0 - closed) * smoothstep(1.02, 0.90, out_); // deep colour in the holes
        c += (u.at1.w > 0.5 ? mix(near, vec3(1.0, 0.85, 0.45), 0.35) : white) * core * 0.44 * smoothstep(0.12, 0.62, exp(-(n.x - CORE.x) * (n.x - CORE.x) * 6.5 - (n.y - CORE.y) * (n.y - CORE.y) * 22.0) * (0.35 + 1.0 * clouds(vec2(n.x * 9.0, n.y * 13.0) + 50.0) + 0.3 * holes)) * (0.55 + 0.6 * holes);
        c += near * core * 0.07 * exp(-angle * 3.0);
    }
    float edge = exp(-max(out_ - 1.0, 0.0) * 2.4) * (h > 0.0 ? out_ * out_ : 1.0);
    vec2 to = m - u.node[0].xy * 1.1;
    float side = 0.12 + 0.88 * exp(-dot(to, to) * 0.55);
    c += near * edge * 0.055 * (u.lamp[0].x * side + 0.4 * air);
    // What makes it huge (60:21, 60:37): the air around it glows far out, and shafts of light stand in it, straight out from the ball.
    {
        float burst = step(1.5, u.at1.w), power = u.lamp[0].x * (0.45 + 0.55 * side) + 0.35 * air, away = max(out_ - 1.0, 0.0);
        vec2 ray = m / max(out_, 0.05);
        float far = log(max(out_, 0.3)) - u.at1.x * 0.06;
        float shafts = pow(noise2(ray * 4.5 + 3.0) * 0.6 + noise2(ray * 15.0 + far * 0.7 + 20.0) * 0.4, 3.0) * 2.4 + 0.5 * pow(noise2(ray * 38.0 - far + 50.0), 5.0);
        vec3 glow = mix(near, white, 0.35 + 0.35 * burst);
        c += glow * power * (0.040 + 0.035 * burst) * exp(-away * (1.25 - 0.45 * burst));
        c += glow * power * (0.050 + 0.060 * burst) * shafts * exp(-away * (0.75 - 0.30 * burst)) * smoothstep(0.75, 1.15, out_);
        // The other colour alone (60:30, 60:33): fire that climbs out of the core, and its red in all the air.
        float fire = u.at1.y * (1.0 - smoothstep(0.30, 0.70, u.lamp[0].x)) * (1.0 - burst);
        if (fire > 0.01) {
            vec2 f = m - CORE.xy * vec2(1.0, 0.9);
            float up = f.y + 0.10, lick = clouds(vec2(f.x * 2.6, up * 1.7 - u.what.w * 1.1) + 70.0) + 0.5 * clouds(vec2(f.x * 6.0, up * 3.6 - u.what.w * 2.3) + 90.0);
            float body = exp(-f.x * f.x * (2.2 + 2.4 * max(up, 0.0))) * smoothstep(-0.25, 0.10, up) * exp(-max(up, 0.0) * 0.75);
            vec3 hot = mix(tinted(1.0), vec3(1.0, 0.82, 0.45), smoothstep(0.75, 1.25, body * lick));
            c += hot * fire * 1.7 * smoothstep(0.40, 1.00, body * (0.35 + lick));
            c += tinted(1.0) * fire * 0.07 * exp(-dot(f, f) * 0.6);
        }
    }
    // large torn pieces close to us, at the edges of the picture
    if (out_ > 1.0) {
        // torn like cloth, frayed along the way they fly; no separate strips: those looked like feathers
        vec2 dir = m / out_;
        float far = log(out_) - u.at1.x * 0.045;
        float torn = clouds(dir * 4.4 + 40.0 + far * vec2(1.5, 1.1)) + 0.20 * (clouds(dir * 23.0 + 7.0 + far * vec2(2.2, -1.9)) - 0.5) + 0.10 * (clouds(dir * 61.0 + 3.0 + far * vec2(5.0, 4.0)) - 0.5);
        c += mix(near, white, 0.6) * (0.25 + 0.75 * air) * (0.35 + 0.65 * side) * 0.0 * smoothstep(0.650, 0.690, torn) * smoothstep(2.1, 2.6, out_); // gone: flat pale pieces, and the dark around the ball is what makes it large
    }
    c += near * 0.030 * exp(-0.5 * out_) * (0.5 + u.beat.y);
    return c;
}

vec3 fieldGlow(vec3 way)
{
    vec3 eye = u.eye.xyz, c = vec3(0.0);
    vec2 m = (eye + way * ((-1.2 - eye.z) / way.z)).xy * 4.6 / 5.8 + vec2(0.0, 0.22), q = vec2(m.x, m.y - POLES.y);
    float net = u.at1.w, ground = net > 1.5 ? 1.0 : net > 0.5 ? smoothstep(-1.15, -0.75, m.y) : smoothstep(-0.96, -0.84, m.y); // not bent with the rest
    m += (vec2(noise2(m * 1.3 + u.at1.y), noise2(m * 1.3 + u.at1.y + 9.0)) - 0.5) * 0.9 * u.at1.x;
    q = vec2(m.x, m.y - POLES.y);
    float line = atanh(clamp(2.0 * POLES.x * q.x / (POLES.x * POLES.x + dot(q, q)), -0.999, 0.999));
    if (net > 1.5) { line = log(max(length(m - HUB), 0.01)); line += petals(atan(m.x - HUB.x, m.y - HUB.y), line, u.at1.x, u.at1.y); }
    else if (net > 0.5) line = 5.0 * length(m - vec2(0.12, -2.10));
    float bands = 0.35 + 0.65 * noise(line * 9.0 + 40.0 + u.at1.y * 3.0) * (0.6 + 0.8 * noise(line * 31.0 + 90.0));
    for (int k = 0; k < 2; ++k) { // only a breath of it; the lines and what lies between them are in pane.frag
        float lit = washAt(u.node[k], net, m, line, u.at1.y - float(k));
        vec3 near = tinted(u.node[k].z);
        c += near * near * (0.09 * lit + 0.010 * u.node[k].y * (1.0 - smoothstep(0.5, 1.1, u.node[k].x)));
    }
    c *= 0.8 + 0.4 * bands;
    return c * ground + tinted(1.0) * 0.004;
}

vec3 arcsGlow(vec3 way)
{
    vec3 eye = u.eye.xyz, near = tinted(0.0), c = vec3(0.0);
    vec2 m = ((eye + way * ((-0.6 - eye.z) / way.z)).xy - vec2(0.0, 0.02)) * 4.6 / 5.2 / vec2(1.06, 1.0);
    float r = length(m), a = atan(m.y, m.x);
    c += near * u.at1.y * (0.075 * exp(-r * r * 2.4) + 0.035 * exp(-r * 0.9));
    for (int k = 0; k < 8; ++k) {
        vec4 one = u.node[k];
        float R = 0.86 * one.x - 0.15, d = (r - R) / 0.22, lit = one.y * exp(-0.5 * one.x) * exp(-d * d) * step(one.x, 6.0);
        if (lit < 0.004) continue;
        for (int j = 0; j < 8; ++j) {
            vec4 w = windowAt(j, u.at1.x);
            float off = abs(mod(a - w.x + 3.14159, TAU) - 3.14159) / (w.y * 1.15);
            c += near * lit * 0.045 * exp(-off * off * 1.6) * smoothstep(w.z - 0.15, w.z + 0.1, r) * (1.0 - smoothstep(w.w - 0.15, w.w + 0.15, r)) * (j == 5 ? 2.2 : 1.0);
        }
    }
    return c + near * 0.006;
}

void main()
{
    vec2 p = (vec2(uv.x, 1.0 - uv.y) * 2.0 - 1.0) * vec2(u.from.z, 1.0);
    vec3 c = vec3(0.0);
    float shape = u.what.x;
    if (u.what.y > 0.002) {
        vec2 q = (p - u.from.xy * vec2(u.from.z, 1.0)) * u.from.w;
        if (shape > 18.5 && shape < 19.5) c = ribbons(q);
        else if (shape > 19.5 && shape < 20.5) c = tunnel(q);
        else if (shape > 22.5 && shape < 23.5) {
            vec3 way = normalize(u.ahead.xyz + (u.right.xyz * p.x + u.up.xyz * p.y) * u.from.w);
            c = galaxy(way, u.at0, u.flat0.xyz, -1.0) + galaxy(way, u.at1, u.flat1.xyz, 1.0);
        }
        else if (shape > 10.5 && shape < 11.5) c = sunRays(q);
        else if (shape > 24.5 && shape < 25.5) c = aurora(q);
        else {
            vec3 way = normalize(u.ahead.xyz + (u.right.xyz * p.x + u.up.xyz * p.y) * u.from.w);
            if (shape > 21.5 && shape < 22.5) c = hole(way);
            else if (shape > 16.5 && shape < 17.5) c = lampLight(way);
            else if (shape > 7.5 && shape < 8.5) c = smoke(way);
            else if (shape > 11.5 && shape < 12.5) c = thunder(way);
            else if (shape > 32.5) c = vec3(0.0); // the easter egg is all in pane.frag
            else if (shape > 31.5) c = arcsGlow(way);
            else if (shape > 30.5) c = fieldGlow(way);
            else if (shape > 29.5) c = shellGlow(way);
            else if (shape > 28.5) c = currentGlow(way);
            else if (shape > 27.5) c = nodeGlow(way);
            else if (shape > 26.5) c = ropeGlow(way);
            else if (shape > 25.5) c = feathers(way, p);
            else {
                c = shape < 2.5 ? arch(way) : shape < 5.5 ? dome(way) : shape < 6.5 ? fountain(way) : speakers(way);
                c *= 1.0 - 0.8 * smoothstep(0.05, 0.6, u.more.w);
            }
        }
        if (shape > 29.5 && u.at0.w > 0.01) { // darker where the artist's mark hangs, so that white stands out from white
            vec2 d = (p * u.from.w * 4.8 - vec2(0.0, u.at0.x)) / (u.at0.yz + vec2(0.14, 0.12));
            c *= 1.0 - (shape < 30.5 ? 0.90 : 0.62) * u.at0.w * exp(-dot(d, d) * dot(d, d) * 0.7);
        }
        c *= u.what.y * u.what.z;
    }
    if (u.core.z > 0.003) {
        vec2 q = (p - u.core.xy * vec2(u.from.z, 1.0)) / u.core.w;
        float a = atan(q.y, q.x), r = length(q);
        r *= 1.0 + 0.12 * sin(a * 5.0 + u.what.w * 5.0) + 0.07 * sin(a * 9.0 - u.what.w * 8.0);
        vec3 paint = full(u.pal1.rgb);
        c += (mix(paint, vec3(1.0), 0.65) * exp(-r * r * 3.0) * 0.95 + paint * exp(-r * 1.9) * 0.5) * u.core.z;
    }
    o = vec4(c, 1.0);
}
