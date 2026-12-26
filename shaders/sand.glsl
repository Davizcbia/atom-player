// The start: a wall of sand, and the wind that takes it away (sand.frag, sim.comp, paint.comp know the same wind).
// Places are those of the plane the cover stands in. st: seconds since the wind began (below 0: it is still); it is over at 1.45.
const vec2 WIND = vec2(0.966, 0.259);
const float SANDH = 1.2326; // half the height of the view there (Stage: kFovDegrees, kCameraDistance)
float sandHash(vec2 p)
{
    uvec2 q = uvec2(ivec2(floor(p)) + 32768);
    uint d = (q.x * 1664525u + q.y * 22695477u) ^ (q.x << 13u);
    d = d * 747796405u + 2891336453u;
    d = ((d >> ((d >> 28u) + 4u)) ^ d) * 277803737u;
    return float((d ^ (d >> 22u)) >> 8u) / 16777216.0;
}
float sandNoise(vec2 p)
{
    vec2 i = floor(p), f = p - i;
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(sandHash(i), sandHash(i + vec2(1, 0)), f.x), mix(sandHash(i + vec2(0, 1)), sandHash(i + vec2(1, 1)), f.x), f.y);
}
// The gust reaches a place: from the left on, not everywhere at once. W: half the width of the view.
float sandFront(vec2 p, float W)
{
    float al = dot(p, WIND), ac = dot(p, vec2(-WIND.y, WIND.x)), L = WIND.x * W + WIND.y * SANDH;
    float torn = 0.65 * sandNoise(vec2(al * 0.8 + 3.0, ac * 1.5 + 11.0)) + 0.35 * sandNoise(vec2(al * 2.0, ac * 4.0 + 40.0));
    return 0.02 + 0.42 * clamp(al / (2.0 * L) + 0.5, 0.0, 1.0) + 0.20 * (torn - 0.5);
}
// How far the note has come apart there (Cover.cpp, noteLoose).
float sandLoose(vec2 p)
{
    vec2 q = vec2(p.x * 0.5 + 0.5, 0.5 - p.y * 0.5) * 640.0;
    float al = (q.x - 320.0) / 640.0 * 0.80 - (q.y - 320.0) / 640.0 * 0.60;
    float wave = 0.012 * sin(q.x * 0.055 + q.y * 0.021) + 0.009 * sin(q.y * 0.083 - q.x * 0.047 + 2.0);
    return max(smoothstep(0.22, 0.47, al + wave), smoothstep(0.25, 0.47, wave - al));
}
// How much loose sand lies there, told in the seconds the wind needs for it: thin places open first and the holes grow from
// them. d: how far inside the note (below 0: outside of it). Beside it the sand holds longer, most of all behind it.
float sandThick(vec2 p, float d)
{
    float al = dot(p, WIND), ac = dot(p, vec2(-WIND.y, WIND.x));
    float n = sandNoise(vec2(al * 1.0, ac * 1.7) + 21.0), n2 = sandNoise(vec2(al * 3.2, ac * 5.0) + 57.0), n3 = sandNoise(vec2(al * 9.0, ac * 13.0) + 91.0), n4 = sandNoise(vec2(al * 27.0, ac * 36.0) + 133.0);
    return 0.05 + 0.34 * n * n + 0.23 * n2 + 0.11 * n3 + 0.05 * n4 + 0.13 * smoothstep(-0.16, 0.0, d);
}
// The light: one low beam on the middle, the rest of the wall lies in the dark. It comes through as the dust settles; at the end it is the
// light everything else in the program has (1). The sand, what flies of it and the mark all take it from here.
float sandLight(vec2 p, float st)
{
    vec2 q = (p - vec2(-0.10, 0.10)) * mat2(0.94, -0.34, 0.34, 0.94);
    float beam = 0.035 + 0.66 * exp(-dot(q * q, vec2(0.80, 1.90)));
    float far = smoothstep(0.85, 1.55, length(p)) * (1.0 - smoothstep(1.45, 2.30, st)); // far out it stays dark until the sand is gone
    return mix(beam, 1.0, smoothstep(0.62, 1.40, st) * (1.0 - far));
}
// How much dust is in the air before a place, for the shadow it throws.
float sandDust(vec2 p, float st)
{
    float al = dot(p, WIND), ac = dot(p, vec2(-WIND.y, WIND.x));
    float a = sandNoise(vec2(al * 1.3 - st * 5.2, ac * 2.4 + st * 0.7 + 15.0)), b = sandNoise(vec2(al * 3.4 - st * 9.0, ac * 6.5 + st * 1.3 + 47.0));
    return clamp((a * 0.7 + b * 0.5 - 0.30) * 1.9, 0.0, 1.0);
}
// Afterwards a light air goes on over the mark's loose ends: every grain there goes a little way, sinks and is followed by the next.
// lot: its own number, time: seconds. xy: how far it is from its place, z: how much of it is seen
vec3 sandTrickle(vec2 p, float lot, float time)
{
    float l = fract(lot * 17.31 + time * (0.075 + 0.06 * fract(lot * 91.7))), far = 0.6 + 0.8 * fract(lot * 53.9);
    vec2 way = p.x * 0.8 + p.y * 0.6 > 0.0 ? vec2(0.30, 0.07 - 0.20 * l) : vec2(-0.05, -0.22 - 0.08 * l);
    return vec3(way * (l - 0.30) * far, 1.35 * smoothstep(0.0, 0.22, l) * (1.0 - smoothstep(0.65, 1.0, l)));
}
