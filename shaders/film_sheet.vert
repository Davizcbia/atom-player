#version 440
#extension GL_GOOGLE_include_directive : require
// The faint blue between the threads, in bands round the tube (one instance a band, NT steps round it).
#include "film_hoop.glsl"
layout(location = 0) out vec3 st; // s, angle
layout(location = 1) out vec2 spot;
layout(location = 4) out float ring; // which ring's skin it is (film_hoop.glsl: ringAt)
layout(location = 3) out vec3 away; // how far from the camera; the place on the skin; whether it lies at the front or back of its circle (1) or at its sides (0)
layout(location = 2) out vec3 edge; // (z: the tube's radius in the picture) how edge-on it is seen; how far from the end of a circle seen from the side
const int NT = 400, NS = 260;
void main()
{
    ring = 0.; away = vec3(9., 0., 1.); int k = gl_VertexIndex / 2, up = gl_VertexIndex & 1; float s = (float(gl_InstanceIndex) + float(up)) / float(NS) * 8., th = float(k) / float(NT) * TAU;
    if (gl_InstanceIndex >= NS) { // round the funnel lies a second one, very faint, that opens wider: it starts at the narrow part
        float f = (float(gl_InstanceIndex - NS) + float(up)) / 50.; s = mix(waist() - .15, 7.9, f); vec3 m, a, b, m2, a2, b2; float r, r2; hoop(s, m, a, b, r); hoop(s + .05, m2, a2, b2, r2); vec3 q = cos(th) * a + sin(th) * b; float wide = 1. + .24 * smoothstep(0., .8, f);
        vec3 P = m + r * wide * q, Q = m2 + r2 * wide * q, R = m + r * wide * (cos(th + .03) * a + sin(th + .03) * b); vec3 n = normalize(cross(Q - P, R - P));
        st = vec3(s, th, 1.); edge = vec3(dot(n, normalize(P)), 1., f); spot = P.xy / max(P.z, .02) * u.ball.w; away = vec3(length(P), skin(s), 1.); ring = away.y; gl_Position = toClip(P); return; }
    vec3 P = onTube(s, th), Q = onTube(s < 7.9 ? s + .03 : s - .03, th), R = onTube(s, th + .03); if (s >= 7.9) Q = 2. * P - Q;
    vec3 n = normalize(cross(Q - P, R - P)); edge = vec3(dot(n, normalize(P)), tip(s, P), 0.); // (with its sign: below 0 its inside is seen, above 0 its outside, the near wall)
    vec3 m, a, b; float r; hoop(s, m, a, b, r); edge.z = r / max(P.z, .05) * u.ball.w; st = vec3(s, th, 0.); spot = P.xy / max(P.z, .02) * u.ball.w;
    ring = ringAt(s, th); vec3 ax = cross(a, b), v = normalize(P), w = v - ax * dot(v, ax); away = vec3(length(P), skin(s), abs(dot(P - m, w)) / max(r * length(w), 1e-5)); gl_Position = toClip(P);
}
