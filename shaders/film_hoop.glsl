// The light tube by the planet: a string of circles in space (Film::arcs, FilmTube.inc), in planet radii from the camera, each with its middle, its facing and
// its size, one gliding into the next. Everything on it is placed by s (0 at the planet .. 8 the far mouth) and the angle round it. It is the same body whether
// the camera stands beside it, comes through its wall or is inside.
layout(std140, binding = 0) uniform U {
    vec4 view;    // pixels per unit of the film (its width is 1), width, height, film time
    vec4 at[33];   // middle; when the pulse comes there (seconds after the beat)
    vec4 face[33]; // which way it faces; when it has gone by
    vec4 ball;    // the planet's middle (radius 1), the camera's length
    vec4 g;       // gain, fill, how far it has grown, how many threads
    vec4 beat;    // seconds since the beat; from where on the tube is lost towards the far mouth; the pulse's strength; how far inside (0 outside .. 1)
    vec4 size[33]; // the circle's radius (its logarithm); which place of the skin it stands at (the lines keep to those); how high up the tube it stands
    vec4 turn;    // where the tube is narrowest; how far the rings lean to one side, how much their near half stands up (laid, below)
    vec4 knots;   // where in the picture, about its middle, all its rings run together: right, left
} u;
#define TAU 6.2831853
#define sat(x) clamp(x, 0.0, 1.0)
float h11(float p) { p = fract(p * .1031); p *= p + 33.33; p *= p + p; return fract(p); }
vec4 cat4(vec4 a, vec4 b, vec4 c, vec4 d, float t) { return b + .5 * t * (c - a + t * (2. * a - 5. * b + 4. * c - d + t * (3. * (b - c) + d - a))); }
void hoop(float s, out vec3 mid, out vec3 a1, out vec3 a2, out float r)
{
    s = clamp(s, 0., 8.) * 4.; int i = clamp(int(s), 0, 31); float t = s - float(i);
    vec4 b = vec4(u.at[i].xyz, u.size[i].x), c = vec4(u.at[i + 1].xyz, u.size[i + 1].x), a = i > 0 ? vec4(u.at[i - 1].xyz, u.size[i - 1].x) : 2. * b - c, d = i < 31 ? vec4(u.at[i + 2].xyz, u.size[i + 2].x) : 2. * c - b, v = cat4(a, b, c, d, t);
    b = u.face[i]; c = u.face[i + 1]; a = i > 0 ? u.face[i - 1] : 2. * b - c; d = i < 31 ? u.face[i + 2] : 2. * c - b; vec3 n = normalize(cat4(a, b, c, d, t).xyz);
    mid = v.xyz; r = exp(v.w); a1 = normalize(cross(n, vec3(.3, .9, .3))); a2 = cross(n, a1);
}
float waist() { return u.turn.x; } // which circle is the narrowest
// The place on the skin at s, and back.
float skin(float s) { s = clamp(s, 0., 8.) * 4.; int i = clamp(int(s), 0, 31); float t = s - float(i), b = u.size[i].y, c = u.size[i + 1].y, a = i > 0 ? u.size[i - 1].y : 2. * b - c, d = i < 31 ? u.size[i + 2].y : 2. * c - b; return b + .5 * t * (c - a + t * (2. * a - 5. * b + 4. * c - d + t * (3. * (b - c) + d - a))); }
float unskin(float o) { for (int i = 0; i < 32; i++) if (o < u.size[i + 1].y) return (float(i) + max(o - u.size[i].y, -.5 * (u.size[i + 1].y - u.size[i].y)) / (u.size[i + 1].y - u.size[i].y)) * .25; return 8. + (o - u.size[32].y) * .25; }
vec3 onTube(float s, float th) { vec3 m, a, b; float r; hoop(s, m, a, b, r); return m + r * (cos(th) * a + sin(th) * b); }
// Which side of the skin is turned to the viewer: 0 its inside (the far wall, or any wall once the camera is in it) .. 1 its outside (the near wall).
float nearSide(float facing) { return smoothstep(-.10, .30, facing); }
vec4 toClip(vec3 P) { return vec4(P.xy * u.ball.w * vec2(2., -2.) * u.view.x / u.view.yz, .5 * P.z, P.z); }
// How brightly the pulse lights this place now, and a little after it has gone by.
float pulseAt(float s) { s = clamp(s, 0., 8.) * 4.; int i = clamp(int(s), 0, 31); float f = s - float(i), a = mix(u.at[i].w, u.at[i + 1].w, f), b = mix(u.face[i].w, u.face[i + 1].w, f), t = u.beat.x;
    return u.beat.z * (smoothstep(a - .012, a + .012, t) * (1. - smoothstep(b - .012, b + .020, t)) + .045 * step(b, t) * exp(-(t - b) / .05)); }
// Towards the very end of a circle that is seen from the side the light fades: there it would turn back in a point. 0 at the end .. 1.
float tip(float s, vec3 P) { vec3 m, a, b; float r; hoop(s, m, a, b, r); vec3 n = cross(a, b), v = normalize(P), w = v - n * dot(v, n); float open = abs(dot(n, v)), l = length(w), c = abs(dot((P - m) / max(length(P - m), 1e-5), w / max(l, 1e-4)));
    return mix(smoothstep(.04, .55, c), 1., smoothstep(.12, .50, open)); }
// Seen from outside, the bell by the planet is dim from 0:44 on; the light gathers towards the waist.
float low(float s) { return mix(mix(mix(.75, 1., smoothstep(1., 4., s)), mix(.10, 1.15, smoothstep(1.8, 5., s)), smoothstep(43., 46., u.view.w)), mix(.11, 1., smoothstep(2.6, 5.4, s)), u.beat.w); } // (from inside, the part by the planet is nearly dark)
float openness(float s, vec3 P) { vec3 m, a, b; float r; hoop(s, m, a, b, r); return abs(dot(cross(a, b), normalize(P))); } // 0: the circle is seen from its side
// How far inside the outline a place lies, in parts of the picture's width (edge: how edge-on the skin is seen there).
float inside(float edge, float r, float z) { return r / max(z, .05) * u.ball.w * (1. - sqrt(max(1. - edge * edge, 0.))); }
// The rings are no plain circles round the tube: their near half stands up towards the narrow part, the more the closer to the planet, so that it is bent
// far more than the far half, and all of them lean a little to one side. A ring that belongs to height L passes this place of its circle (front: 1 nearest the viewer .. -1) at
float raise(float L) { return 1.155 * (1. - smoothstep(1.06, 2.85, L)) * u.turn.z; }
float bow(float front) { return pow(.5 + .5 * clamp(front, -1., 1.), 2.35); }
vec2 faces(float s, float th) { vec3 m, a, b; float r; hoop(s, m, a, b, r); vec3 ax = cross(a, b), w = normalize(m - ax * dot(m, ax)), d = cos(th) * a + sin(th) * b; return vec2(-dot(d, w), dot(d, cross(ax, w))); } // front, side
float heightAt(float s) { s = clamp(s, 0., 8.) * 4.; int i = clamp(int(s), 0, 31); return mix(u.size[i].z, u.size[i + 1].z, s - float(i)); }
float placeOf(float h) { for (int i = 0; i < 32; i++) if (h < u.size[i + 1].z || i == 31) return (float(i) + (h - u.size[i].z) / (u.size[i + 1].z - u.size[i].z)) * .25; return 8.; }
float skinOf(float h) { for (int i = 0; i < 32; i++) if (h < u.size[i + 1].z || i == 31) return mix(u.size[i].y, u.size[i + 1].y, (h - u.size[i].z) / (u.size[i + 1].z - u.size[i].z)); return 8.; }
// Where on the tube the ring of the place s runs at this angle; and which ring's skin a place of the tube belongs to.
float laid(float s, float th) { vec2 f = faces(s, th); float L = heightAt(s); return clamp(placeOf(L + u.turn.y * f.y + raise(L) * bow(f.x)), 0., 8.); }
float ringAt(float s, float th) { vec2 f = faces(s, th); float h = heightAt(s) - u.turn.y * f.y, k = bow(f.x), lo = h - 1.2, hi = h; for (int i = 0; i < 17; i++) { float m = .5 * (lo + hi); if (m + raise(m) * k < h) lo = m; else hi = m; } return skinOf(.5 * (lo + hi)); }
