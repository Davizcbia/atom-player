#version 440
#extension GL_GOOGLE_include_directive : require
// The cloth's squares and how the light falls on them. What moves fast is smeared along its way, as in a camera.
layout(location = 0) in vec3 at;
layout(location = 1) in vec3 up;
layout(location = 2) in vec2 mat;
layout(location = 3) in vec4 now;
layout(location = 4) in vec4 was;
layout(location = 5) in float far;
layout(location = 0) out vec4 o;
layout(location = 1) out vec4 deep;
#include "gb.glsl"
vec3 lamps(vec3 p, vec3 n, vec3 v, float white, bool under);
#include "gb_light.glsl"
layout(binding = 1) uniform sampler2D table;
vec4 row(float r, int k) { float x = sqrt(clamp(r / 1.5, 0., 1.)) * 511.; int i = min(int(x), 510); return mix(texelFetch(table, ivec2(i, k), 0), texelFetch(table, ivec2(i + 1, k), 0), x - float(i)); }
vec4 brick(float r) { return row(r, 3); }
vec4 cloth(float r) { return row(r, 0); }
float squares(vec2 p, vec2 w) { w = max(w, 1e-4); vec2 i = 2. * (abs(fract((p - .5 * w) * .5) - .5) - abs(fract((p + .5 * w) * .5) - .5)) / w; return .5 - .5 * i.x * i.y; }
void main()
{
    if (far < .999) discard;
    // How the squares are twisted is worked out by itself (GoBack::bricks): small and slanting towards the hole, each still a brick. From 53 s on the arm on the right keeps its large ones.
    float r = length(at.xz); vec4 b = brick(r), c0 = cloth(r); float t = u.clock.x, k = mix(1., smoothstep(-.55, .55, dot(at.xz, vec2(-.78, .62)) / max(r, 1e-4)), smoothstep(55., 63., t));
    k = mix(1., k, c0.w); float e = mix(b.z, b.x, k) - c0.x, c1 = cos(e), s1 = sin(e); vec2 way0 = normalize(mat); vec2 wm = mix(b.w, b.y, k) * vec2(c1 * way0.x + s1 * way0.y, c1 * way0.y - s1 * way0.x);
    vec2 m = (wm + 1.) * .5 * u.turn.z, dx = dFdx(m), dy = dFdy(m);
    vec2 s = (now.xy / now.w - was.xy / was.w) * .5 * vec2(u.pic.x, -u.pic.y); s *= min(1., 90. / max(length(s), 1e-3)); // on the picture, since the shutter opened
    vec2 way = dx * s.x + dy * s.y, w = abs(dx) + abs(dy); float L = length(way); int n = clamp(int(L * 1.6) + 1, 1, 9); float white = 0.;
    for (int k = 0; k < n; k++) white += squares(m - way * ((float(k) + .5) / float(n) - .5), max(w, abs(way) / float(n)));
    white /= float(n); white = mix(white, .5, smoothstep(.55, 1.6, max(w.x, w.y)) * .6);
    bool under = !gl_FrontFacing; vec3 v = normalize(u.eye.xyz - at), nn = normalize(up); under = dot(nn, v) < 0. ; 
    vec3 c = lamps(at, under ? -nn : nn, v, white, under);
    if (!under) { float near = smoothstep(-.35, .75, dot(at.xz / max(r, 1e-4), normalize(u.eye.xz))); c *= 1. - .66 * near * smoothstep(56., 62., t) * smoothstep(.42, .66, r); } // the slope towards us lies in the dark
    if (!under) c *= mix(1., smoothstep(0., .14, dot(nn, v)), smoothstep(.50, .34, length(at.xz)) * smoothstep(57., 60., u.clock.x)); // no bright dots along the funnel's outline from below
    float torn = smoothstep(68.4, 70.9, u.clock.x); // at the end only some of its threads are left: a few broken arcs
    if (torn > 0. && !under) { float q = length(mat), B = atan(mat.y, mat.x), k = .5 + .27 * sin(q * 57. + 2.2 * sin(B + 1.) + 1.4 * sin(2. * B + .5)) + .23 * sin(q * 101. + 2.7 * sin(B + 3.) + 1.7 * sin(3. * B)), cut = mix(-.25, .52, torn); c *= mix(1., 2.7 * smoothstep(cut - .10, cut + .16, k), torn); }
    o = vec4(c, 1.); deep = vec4(now.w, 0, 0, 1);
}
