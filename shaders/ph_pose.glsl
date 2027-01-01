// The second easter egg (Phoenix.cpp): where the bird was at any second, read from a table made when the program starts.
// Everything that hangs in the air is worked out from the wing that left it there, so any second can be drawn on its own.
layout(std140, binding = 0) uniform U {
    vec4 a;  // the picture's width and height in pixels, one unit (the width of the show's picture) in pixels, the time
    vec4 b;  // the table: its first second, how many a second, how many there are; how strong the light in the air is
    vec4 c;  // focal length, the way the bird glows, how far its head is bent down, how far its neck is raised
    vec4 e;  // the sky's light, how many pixels of the light's own picture there are to one, how far its head is turned aside, how much it still stands there
    vec4 f;  // how far the air has gone by, how far it has flown
    vec4 centre; // projected x/y (y up), half-span, wingbeat
    vec4 wake;   // distant, close, vortex, last dive
    vec4 fire;   // how much larger the fan of its tail is, how far that opens; how much the light falls as a curtain; the pass over the hall
    vec4 eye;    // the middle of what is seen: in the show's picture (x, y down), and how far that is from the picture's own (x, y up)
    vec4 lie;    // the picture of the fire (ph_embers.glsl): its middle from the picture's own (x, y up), its width; w: how far the tail's fan is raised (radians)
    vec4 near;   // nothing of the bird is drawn closer than this; how bright it is lit; how much of its eye's fire is its own; how much the light keeps up with it
    vec4 head;   // how its head is turned against its body
} u;
layout(binding = 1) uniform sampler2D pose;
struct Pose { vec3 p; float amp; vec4 q; vec4 w; vec3 d; float warm; vec4 b; vec4 g; vec4 v; vec4 s; vec4 r; vec4 l1; vec4 l2; vec4 h; }; // h: its head, how large, moved aside and up (as we see it), how large its beak; // l1, l2: its left and its right leg: forward at the hip, aside, the knee bent, the toes let down; s: the right wing swept forward of the left (arm, hand), its head turned aside and up; r: tail aside, up, fan extension and elevation. // w: beat, fold, light left behind, white light on it; b: how far it has flown, arm, hand, how the long feathers bend; g: twist, glide, legs drawn in, how far the body nods; v: the right wing higher (arm, hand), both swept (arm, hand)
const int ROWS = 12;
vec4 row(int i, int k) { int n = i * ROWS + k; return texelFetch(pose, ivec2(n & 2047, n >> 11), 0); }
float wayAt(float t) { float x = clamp((t - u.b.x) * u.b.y, 0., u.b.z - 2.); int i = int(x); return mix(row(i, 4).x, row(i + 1, 4).x, x - float(i)); } // how far it has flown
Pose poseAt(float t)
{
    float x = clamp((t - u.b.x) * u.b.y, 0., u.b.z - 2.); int i = int(x); float f = x - float(i);
    vec4 A = mix(row(i, 0), row(i + 1, 0), f), Q = mix(row(i, 1), row(i + 1, 1), f), W = mix(row(i, 2), row(i + 1, 2), f), D = mix(row(i, 3), row(i + 1, 3), f);
    Pose P; P.p = A.xyz; P.amp = A.w; P.q = normalize(Q); P.w = W; P.d = D.xyz; P.warm = D.w; P.b = mix(row(i, 4), row(i + 1, 4), f); P.g = mix(row(i, 5), row(i + 1, 5), f); P.v = mix(row(i, 6), row(i + 1, 6), f); P.s = mix(row(i, 7), row(i + 1, 7), f); P.r = mix(row(i, 8), row(i + 1, 8), f); P.l1 = mix(row(i, 9), row(i + 1, 9), f); P.l2 = mix(row(i, 10), row(i + 1, 10), f); P.h = mix(row(i, 11), row(i + 1, 11), f); return P;
}
vec3 turn(vec4 q, vec3 v) { return v + 2. * cross(q.xyz, cross(q.xyz, v) + q.w * v); }
// The front edge of a wing, x = 0 at the shoulder .. .50 where the hand ends (beyond it the outermost feather goes on), in the bird's own axes
// (right, up, forward; half its span is 1): out to the wrist at .28 the arm's angle, then the hand's. back: how the feathers lie, twisted with the wing.
// Where it passes close over us (41 .. 52 s, 114 .. 126 s).
float closeBy(float t) { return smoothstep(40.5, 42., t) * (1. - smoothstep(51.5, 53., t)) + smoothstep(113.5, 115., t) * (1. - smoothstep(125., 127., t)); }
float archAt(float t) { return smoothstep(40.6, 42.2, t) * (1. - smoothstep(52.0, 53.0, t)) + smoothstep(113.8, 115., t) * (1. - smoothstep(117., 117.7, t)) + smoothstep(120.3, 121., t) * (1. - smoothstep(124.2, 125.2, t)); }
void wing(Pose P, float side, float x, out vec3 at, out vec3 al, out vec3 up, out vec3 back)
{
    float fold = max(0., P.w.y); { float near = 1. - smoothstep(0., .21, x); near *= near; at = vec3(side * (.034 - .013 * near), .016 - .002 * near, .062 + .031 * near); } /* it joins the body at the side of the neck: from the shoulder alone its front edge bent forward first and left a pit between them (2026-12-31) */ al = vec3(side, 0, 0);
    const int N = 7; float ds = x / float(N), arch = archAt(u.a.w); // close by it is one round arch, highest near the shoulders, its ends hanging down
    for (int i = 0; i <= N; i++) {
        float y = i == N ? x : x * (float(i) + .5) / float(N), h = smoothstep(.145, .405, y);
        float lift = (P.b.y + side * P.v.x) * mix(.55, 1.15, smoothstep(.02, .18, y)) * (1. - h) + (P.b.z + side * P.v.y) * h + P.b.w * .45 * smoothstep(.32, .6, y) + arch * (.34 * (1. - smoothstep(.06, .26, y)) - .95 * smoothstep(.22, .58, y));
        float fo = min(fold, 1.2), sweep = mix(.22, -.04, smoothstep(.04, .30, y)) * (1. - min(fo, 1.)) - .34 * smoothstep(.28, .50, y) - fo * (.42 + .72 * h) + max(0., -P.w.y) * (-.13 + 1.04 * h) + (P.v.z + side * P.s.x) * (1. - h) + (P.v.w + side * P.s.y) * h;
        vec2 l = vec2(cos(lift), sin(lift)), g = vec2(cos(sweep), sin(sweep));
        al = vec3(side * l.x * g.x, l.y * g.x, g.y); up = vec3(-side * l.y, l.x, 0);
        if (i < N) at += al * ds;
    }
    vec3 b0 = normalize(vec3(0, 0, -1) + al * al.z); up = normalize(cross(al, b0) * side); float tw = P.g.x * mix(mix(.12, 1., smoothstep(.08, .36, x)), mix(.6, 1., smoothstep(0., .2, x)), P.g.z); vec2 c = vec2(cos(tw), sin(tw)); back = b0 * c.x - up * c.y; up = up * c.x + b0 * c.y;
}
float bump(float x) { return exp(-x * x); }
// A point on a feather that grows at `at`, lies towards `dir` and is `len` long, v of its length from the root; the wing's air bends it.
vec3 onFeather(vec3 at, vec3 dir, vec3 up, vec3 in1, float len, float v, float curl, float flex) { return at + dir * len * v + (in1 * curl + up * flex) * len * v * v; }
// The rest of the bird's joints, for its feathers (ph_feather.vert) and its solid parts (ph_skin.vert) alike: p a point, a and b directions with it.
vec3 yz(vec3 p, float a) { float c = cos(a), s = sin(a); return vec3(p.x, mat2(c, s, -s, c) * p.yz); }
vec3 xz(vec3 p, float a) { float c = cos(a), s = sin(a); vec2 q = mat2(c, s, -s, c) * p.xz; return vec3(q.x, p.y, q.y); }
void neckPose(Pose P, inout vec3 p, inout vec3 a, inout vec3 b) // it rises, nods (u.c.z) and turns aside (u.e.z)
{
    float w = smoothstep(.036, .088, p.z); if (w <= 0.) return;
    vec4 q = normalize(mix(vec4(0, 0, 0, 1), u.head, w)); vec3 rise = vec3(0, .030, -.012) * u.c.w, o = vec3(0., .004, .066);
    p = turn(q, p - o) * mix(1., P.h.x, smoothstep(.055, .088, p.z)) + o + rise * w + turn(vec4(-P.q.xyz, P.q.w), vec3(P.h.yz, -(.060 * smoothstep(4.8, 6.4, u.a.w) + .045 * smoothstep(6.5, 7.1, u.a.w)) * (1. - P.g.z))) * w; a = turn(q, a); b = turn(q, b);
    { float n = P.g.w * .8 * w; p = yz(p - o, n) + o; a = yz(a, n); b = yz(b, n); }
    { float s = -P.s.z * w, n = -P.s.w * w; p = yz(xz(p - o, s), n) + o; a = yz(xz(a, s), n); b = yz(xz(b, s), n); } // into a turn it looks first // the head stays level while the body nods
}
void tailPoseAt(float time, Pose P, inout vec3 p, inout vec3 a, inout vec3 b) // it follows the body's rise and fall and hangs a little behind it
{
    float z = min(0., p.z + .13), beat = P.w.x * 6.2831853; if (z >= 0.) return;
    float up = -1.1 * z * z * sin(beat - 1.2 + z * 3.) * P.amp * .55, s = 2.2 * z * sin(beat - 1.2 + z * 3.) * P.amp * .55; p.y += up; p.x += .22 * z * z * sin(time * 1.1 + z * 5.);
    a = yz(a, -s * .7); b = yz(b, -s * .7);
    { vec3 o = vec3(0, 0, -.13); float w = smoothstep(-.13, -.44, p.z), s = P.r.x * w, n = -P.r.y * w; p = yz(xz(p - o, s), -n) + o; a = yz(xz(a, s), -n); b = yz(xz(b, s), -n); } // and follows late when the bird turns
    float bend = 0.; if (bend > .001) { vec3 o = vec3(0, 0, -.15); float w = bend * smoothstep(-.15, -.30, p.z); p = yz(p - o, w) + o; a = yz(a, w); b = yz(b, w); } // while it stands the tail hangs behind it
    if (P.r.w > .001) { vec3 o = vec3(0, 0, -.40); float w = P.r.w * smoothstep(-.34, -.42, p.z); p = yz(p - o, w) + o; a = yz(a, w); b = yz(b, w); } // over the hall it raises the fan at its end
}
void tailPose(Pose P, inout vec3 p, inout vec3 a, inout vec3 b) {
    tailPoseAt(u.a.w,P,p,a,b);
}
vec3 hinge(vec3 p, float at, float a) { float c = cos(a), s = sin(a); return vec3(p.x, at + c * (p.y - at) - s * p.z, s * (p.y - at) + c * p.z); } // down towards the front, about a joint this far below the hip
void legPose(Pose P, float side, inout vec3 p, inout vec3 a, inout vec3 b) // from across, down, front of the hip: they hang while it stands, each by itself, and lie along the belly when it flies
{
    float tuck = P.g.z, on = 1. - tuck; vec4 J = side < 0. ? P.l1 : P.l2; float y0 = p.y;
    vec3 down = turn(vec4(-P.q.xyz, P.q.w), vec3(side * .04, -1, 0)); down = normalize(mix(down, vec3(0, -.16, -1), tuck)); vec3 lat = normalize(cross(down, vec3(0, .35, 1))), fr = cross(lat, down); if (lat.x < 0.) lat = -lat; if (fr.z < 0.) fr = -fr;
    float w1 = smoothstep(.104, .120, y0) * (-J.w * on - 1.15 * tuck), w2 = smoothstep(.040, .072, y0) * -J.z * on, w3 = J.x * on, w4 = side * J.y * on;
    p = hinge(hinge(hinge(p, .112, w1), .056, w2), 0., w3); a = hinge(hinge(hinge(a, 0., w1), 0., w2), 0., w3); b = hinge(hinge(hinge(b, 0., w1), 0., w2), 0., w3);
    { float c = cos(w4), s = sin(w4); mat2 R = mat2(c, -s, s, c); p.xy = R * p.xy; a.xy = R * a.xy; b.xy = R * b.xy; }
    mat3 M = mat3(lat, down, fr); p = vec3(side * mix(.032, .029, tuck), mix(-.014, -.018, tuck), mix(-.088, -.062, tuck)) + M * vec3(p.x, p.y * mix(1.06, .84, tuck), p.z); a = M * a; b = M * b;
}
// In the opening, seen from below and before it is off, its body is slight between the great wings: smaller about the shoulders, the head hardly.
float opening(float t) { return smoothstep(2.9, 3.7, t) * (1. - smoothstep(8.5, 10., t)); }
vec3 slight(vec3 p, float t, bool leg) { float k = opening(t); if (k <= 0.) return p; vec3 o = vec3(0., .016, .062); return o + (p - o) * mix(1., leg ? .90 : mix(.80, .96, smoothstep(.045, .090, p.z)), k); }
float hangs(Pose P) { return (1. - P.g.z) * smoothstep(1.6, 2.2, u.a.w); } // not yet in the close view of its head
vec3 breast(Pose P, vec3 p) { float on = hangs(P); if (on < .001) return p; float w = .15 * bump((p.z - .022) / .050) + .42 * bump((p.z - .062) / .026) - .24 * smoothstep(-.005, -.10, p.z); p.xy *= 1. + on * w * vec2(1., .72); if (p.y > 0.) p.y *= 1. - .45 * on * smoothstep(.025, .055, p.z) * smoothstep(.105, .085, p.z); return p; } // before it flies the plumage of its breast and neck stands full
// Use the same primary shaft, including individual curl, on the
// feather mesh and in every historical sample of its emitted fire.
float followThrough(float t) {
    float hero=smoothstep(149.5,151.3,t)*(1.-smoothstep(229.,230.5,t));
    return mix(.50*smoothstep(8.,10.,t),1.,hero);
}
void primaryPose(Pose P, vec4 A, vec4 B, vec4 C, float seed, float t, float v,
                 out vec3 root, out vec3 dir, out vec3 up, out vec3 inward,
                 out float curl, out float flex) {
    vec3 al,back;
    wing(P,A.x,A.y,root,al,up,back);
    float hand=smoothstep(.24,.46,A.y), beat=P.w.x*6.2831853;
    float f=mix(B.x,B.x*.88+.06,P.g.y)*(1.-.40*clamp(P.w.y,0.,1.)*hand);
    dir=back*cos(f)+al*sin(f);
    inward=back*sin(f)-al*cos(f);
    root+=back*A.z+up*B.y;
    dir=normalize(dir+up*(.030*sin(beat+C.y*6.+seed*6.)*P.amp-clamp(B.y*.22/max(B.w,.03),-.30,.30)));
    float tip=followThrough(t)*hand*P.amp;
    curl=B.z+.05*(seed-.5)+.040*sin(beat+C.y*5.)*hand+tip*.066*cos(beat-1.3*C.y);
    flex=P.b.w*(.12+.55*smoothstep(.30,.50,A.y))*(.82+.36*seed)
         +(.020+.035*hand)*sin(t*(6.+5.*seed)+seed*50.+C.y*9.)*smoothstep(.05,.20,B.w)*P.g.z
         +tip*.082*sin(beat-1.6*C.y-.87*v);
}
// Where the light comes from: the same back edge, without the notches between the feathers.
vec3 lights(Pose P, float side, float e, float v)
{
    vec3 at, al, up, back; wing(P, side, mix(.05, .50, e), at, al, up, back); float f = mix(-.38, .12, smoothstep(0., .5, e)) + 2.02 * smoothstep(.42, 1.02, e), hand = smoothstep(.24, .46, mix(.05, .50, e)); f = mix(f, f * .88 + .06, P.g.y) * (1. - .40 * clamp(P.w.y, 0., 1.) * hand); float c = cos(f), n = sin(f);
    return onFeather(at, back * c + al * n, up, back * n - al * c, .29 + .18 * smoothstep(.35, 1., e), v, .10 * smoothstep(.4, 1., e), P.b.w * (.15 + .55 * smoothstep(.35, 1., e)));
}
vec4 onto(vec3 p) { float k = u.a.z; return vec4(2. * (u.c.x * p.x - u.eye.z * p.z) * k / u.a.x, 2. * (u.c.x * p.y - u.eye.w * p.z) * k / u.a.y, p.z - u.near.x, p.z); } // the picture's camera, z into the picture
bool softAt(float T) { return (T > 50.4 && T < 55.7) || (T > 124.8 && T < 128.9) || (T > 231.6 && T < 236.3); } // when there are large soft sparks (ph_dust.glsl): on Metal they are drawn apart
// At 218.3 s it falls through the ground, and the fire it brought splashes over it: a steep hill on the left, a broad one on the right, low between them; then it sinks.
float splashOn(float T) { return T < 218.1 || T > 221. ? 0. : smoothstep(218.1, 218.6, T) * (1. - smoothstep(219.4, 220.8, T)); }
const vec2 SPLASH = vec2(-.0115, -.246); // the ground's middle, from the picture's own (y up)
float vn2(vec2 p);
float splashHigh(float x, float T)
{
    float l = (x + .187) / (x < -.187 ? .030 : .052), m = (x + .085) / .06, r = (x - .165) / .085, y = .034 + .098 * exp(-l * l) + .026 * exp(-m * m) + .060 * exp(-r * r);
    return y * (.55 + .85 * vn2(vec2(x * 24. + 7., T * .45))) * smoothstep(.34, .25, abs(x)) * mix(1., .50, smoothstep(219.2, 220.9, T));
}
float h11(float p) { p = fract(p * .1031); p *= p + 33.33; p *= p + p; return fract(p); }
vec4 h41(float p) { vec4 q = fract(vec4(p) * vec4(.1031, .1030, .0973, .1099)); q += dot(q, q.wzxy + 33.33); return fract((q.xxyz + q.yzzw) * q.zywx); }
float h21(vec2 p) { vec3 q = fract(vec3(p.xyx) * .1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }
float vn1(float x) { float i = floor(x), f = fract(x); f = f * f * (3. - 2. * f); return mix(h11(i), h11(i + 1.), f); }
float vn2(vec2 p) { vec2 i = floor(p), f = fract(p); f = f * f * (3. - 2. * f); return mix(mix(h21(i), h21(i + vec2(1, 0)), f.x), mix(h21(i + vec2(0, 1)), h21(i + vec2(1, 1)), f.x), f.y); }
float fbm(vec2 p) { float s = 0., a = .5; for (int i = 0; i < 4; i++) { s += a * vn2(p); p = mat2(1.6, 1.2, -1.2, 1.6) * p + 7.1; a *= .5; } return s; }
// How the air carries what was left at second te, a seconds ago: the slow swirls are the same for neighbours, the small ones pull threads apart.
vec3 drift(float te, float s, float a)
{
    vec2 n = vec2(vn1(te * 1.7 + s * 5.) + vn1(te * .8 - s * 9. + 40.), vn1(te * 1.4 - s * 6. + 90.) + vn1(te * .9 + s * 7. + 20.)) - 1.;
    vec2 q = vec2(s * 9., te * 4.), m = vec2(vn2(q + 7.), vn2(q + 61.)) - .5, l = vec2(vn2(q * 2.7 + 17.), vn2(q * 2.7 + 91.)) - .5;
    return vec3(n * .030 * a * sqrt(a) + m * .085 * min(a, 1.6) + l * .050 * min(a, 1.2), 0.);
}
// The streams the light gathers in as it ages, about eleven to a wing: where the nearest is.
float stream(float s, float side) { float m = floor(s * 11.); return (m + .25 + .5 * h11(m * 1.7 + side * 5. + 9.)) / 11.; }
// How much of what was left there is still held together (0 .. 1.6): lumps, streams, then holes.
float held(float s, float side, float te, float way, float old)
{
    float k = side * 7. + 20., y = way + te * .35; vec2 g = vec2(s * 5. + k * 9., y * 1.6); float w = (vn2(g + 3.) - .5) * .10, v = y + .25 * (vn2(g + 41.) - .5);
    float st = vn2(vec2((s + w * .6) * 14. + k * 19., v * .30 + 3.)), fr = vn2(vec2((s + w * .8) * 21. + k * 7., v * .55)), fine = pow(1. - abs(2. * fr - 1.), 5.), lump = smoothstep(.25, .72, fbm(vec2((s + w) * 9. + k * 3., v * 3.5)));
    float full = smoothstep(.62, .88, s) * .40 * smoothstep(.25, .65, vn1(te * .45 + side * 3.7 + 11.)), f = .60 * smoothstep(.18, .82, st) + .16 * fine + .24 * lump + full, th = mix(.02, .70, smoothstep(.02, 1.0, old));
    return smoothstep(th, th + .26, f) * (.14 + .50 * lump * lump + 1.5 * fine);
}
vec3 gold(float x, float warm) { return mix(vec3(1., .44, .40), vec3(1., .225, .043), warm) * x; } // the light in the air: rose white .. orange
