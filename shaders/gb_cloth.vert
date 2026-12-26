#version 440
#extension GL_GOOGLE_include_directive : require
// The cloth: rings round the hole, closer together towards it, out to the square's own edge.
layout(location = 0) out vec3 at;
layout(location = 1) out vec3 up;
layout(location = 2) out vec2 mat;
layout(location = 3) out vec4 now;
layout(location = 4) out vec4 was;
layout(location = 5) out float far;
#include "gb.glsl"
#include "gb_place.glsl"
const int N = 960, M = 520;
void main()
{
    int i = gl_VertexIndex / (N + 1), j = gl_VertexIndex - i * (N + 1); float A = 6.2831853 * float(j) / float(N); vec2 a = vec2(cos(A), sin(A));
    float edge = 1. / max(abs(a.x), abs(a.y)), out1 = sqrt(max(edge * edge - u.pull.x, 0.)), f = float(i) / float(M), r = max(out1 * pow(f, 1.45), 1e-4);
    vec2 m, m2; at = place(r, a, 0, m); mat = m;
    float dr = max(.0035, .012 * r), da = .006; vec2 a1 = vec2(cos(A + da), sin(A + da)), a0 = vec2(cos(A - da), sin(A - da)); float r0 = max(r - dr, 1e-4), r1 = r + dr;
    vec3 R = (place(r1, a, 0, m2) - place(r0, a, 0, m2)) / (r1 - r0), F = (place(r, a1, 0, m2) - place(r, a0, 0, m2)) / (2. * da * max(r, .02));
    // R runs along the turned thread; what of it goes round is taken out, so that the two are never nearly the same way
    vec3 e = normalize(F); R -= e * dot(R, e); up = normalize(cross(F, R)); if (up.y < 0. && dot(up, up) > 0.) up = -up;
    far = 1.; if (edge * edge <= u.pull.x) far = 0.;
    float rq = sqrt(max(r * r + u.pull.x - u.pull.y, 0.)); vec3 p0 = place(max(rq, 1e-4), a, 1, m2);
    now = u.vp * vec4(at, 1.); was = u.vp0 * vec4(p0, 1.); gl_Position = now;
}
