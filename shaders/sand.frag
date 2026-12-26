#version 440
// The wall of sand before the program's own mark. The mark is of the same sand, only firm: the wind carries off what is loose around
// it. The layer has a thickness: it wears down, opens where it is thin, and its edges crumble (sand.glsl); what flies is sim.comp's.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
layout(std140, binding = 0) uniform U {
    vec4 eye;   // w: st
    vec4 right; // w: half the width of the view
    vec4 up;    // w: is the mark there yet
    vec4 ahead; // w: how much of the light belongs to this frame
    vec4 view;  // half the width and the height of the view at distance 1, the height in pixels, how much of it is seen yet
} u;
layout(binding = 1) uniform sampler2D body; // the mark's shape, see CoverData::body
#extension GL_GOOGLE_include_directive : enable
#include "sand.glsl"

float inside(vec2 p)
{
    float edge = max(abs(p.x), abs(p.y));
    return u.up.w > 0.0 && edge < 0.985 ? -texture(body, vec2(0.5 + p.x * 0.5, 0.5 - p.y * 0.5)).x : -1.0;
}
float ripples(vec2 p)
{
    vec2 w = vec2(sandNoise(p * 0.9 + 5.0), sandNoise(p * 0.9 + 31.0)) - 0.5, w2 = vec2(sandNoise(p * 3.1 + 60.0), sandNoise(p * 3.1 + 83.0)) - 0.5;
    float x = dot(p, vec2(0.94, 0.34)) * 5.6 + w.x * 2.6 + w2.x * 0.75, x2 = dot(p, vec2(0.99, 0.12)) * 8.3 + w.y * 2.2 + w2.y * 0.9 + 0.37;
    float one = 0.5 + 0.5 * sin(6.28318 * x + 0.75 * sin(6.28318 * x)), two = 0.5 + 0.5 * sin(6.28318 * x2 + 0.6 * sin(6.28318 * x2)); // round, a little steeper on the far side
    float here = smoothstep(0.25, 0.75, sandNoise(p * 1.25 + 77.0));
    return mix(one, 0.55 * two, here) * (0.25 + 0.9 * sandNoise(p * 1.6 + 120.0));
}
// x: the surface; y: how much loose sand is left (seconds); z: how far inside the mark
vec3 layer(vec2 p, float st, float W)
{
    float d = inside(p), T = sandFront(p, W), worn = max(st - T, 0.0);
    vec2 from = p + vec2(-0.10, 0.34) * worn * worn; // what has lost its hold slides down, a little with the wind
    float left = sandThick(from, d) - worn;
    float soft = 1.0 - smoothstep(0.0, 0.30, worn); // the ripples go first
    float h = 0.0125 * ripples(from) * soft + 0.05 * sandNoise(p * 0.55 + 2.0) + 0.020 * sandNoise(from * 1.7 + 8.0) + 0.0030 * sandNoise(from * 24.0) + 0.0016 * sandNoise(from * 61.0);
    float firm = smoothstep(-0.006, 0.030, d) * 0.026; // the mark is as high as a thin layer: it comes out by itself
    h += max(0.030 * (1.0 - exp(-max(left, 0.0) * 9.0)), firm);
    return vec3(h, left, d);
}
void main()
{
    vec2 q = vec2(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
    vec3 ray = u.ahead.xyz + u.right.xyz * q.x * u.view.x + u.up.xyz * q.y * u.view.y;
    float far = -u.eye.z / min(ray.z, -0.05);
    vec2 p = u.eye.xy + ray.xy * far;
    float st = u.eye.w, W = u.right.w, dot_ = 2.0 * u.view.y * far / u.view.z; // the size of a pixel there
    vec2 cell = floor(uv * vec2(u.view.x / u.view.y, 1.0) * u.view.z / max(1.0, u.view.z / 1080.0));
    float g0 = sandHash(cell), g1 = sandHash(cell + 513.0), g2 = sandNoise(mat2(0.80, 0.60, -0.60, 0.80) * uv * vec2(u.view.x / u.view.y, 1.0) * min(u.view.z, 1080.0) * 0.62 + 900.0), g3 = sandHash(cell + 2077.0);
    vec3 a = layer(p, st, W);
    float firm = smoothstep(-0.004, 0.004, a.z) * step(sandLoose(p), 0.02 + 0.98 * g3); // these grains stay: the mark
    float loose = step(0.0, a.y + 0.085 * (g1 - 0.62)); // at its edge the layer is single grains
    float stays = firm * (1.0 - smoothstep(0.40, 0.75, st - sandFront(p, W))); // the particles take over there (paint.comp)
    float c = max(loose, stays);
    if (c <= 0.0) { o = vec4(0.0); return; }
    float e = max(1.6 * dot_, 0.0022);
    vec3 n = normalize(vec3(a.x - layer(p + vec2(e, 0.0), st, W).x, a.x - layer(p + vec2(0.0, e), st, W).x, e * 0.80));
    n = normalize(n + vec3(g0 - 0.5, g2 - 0.5, 0.0) * 0.70); // every grain looks its own way
    float lit = max(dot(n, normalize(vec3(-0.74, 0.55, 0.38))), 0.0);
    float light = (0.028 + 0.40 * lit) * (0.52 + 0.42 * g0 + 0.54 * g2) + 0.40 * step(0.9990, g1) * lit;
    float gust = smoothstep(-0.18, 0.10, st - sandFront(p, W)) * (1.0 - smoothstep(0.9, 1.3, st)); // the dust that has been raised stands in the light
    light *= sandLight(p, st) * (1.0 - 0.55 * gust * sandDust(p + vec2(-0.06, 0.05), st));
    o = vec4(vec3(0.973, 0.976, 1.0) * light * c * u.view.w * u.ahead.w, 0.0);
}
