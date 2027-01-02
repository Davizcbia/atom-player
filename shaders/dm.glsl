// The four places after the Sphere shows (Dome.cpp): what every shader of them is told, and what the grains have in common.
// A place is measured in the numbers of a picture 1920 x 1080 with the eye at the origin, looking along -z; F is the focal length there.
layout(std140, binding = 0) uniform U {
    mat4 vp[2];    // now, and when the shutter opened
    vec4 size;     // width and height of the picture the grains are added up in, how many grains, seconds the shutter is open
    vec4 more;     // time, pixels for one of the 1080 rows, the name's width against its height, how the grains are bright in all
    vec4 fx[16];   // eight for now, eight for when the shutter opened: see each place
    vec4 tone[4];  // colours: main, second, hot, white
    vec4 lamp[8];  // soft lights behind everything: x, y (of 1920 x 1080), radius, how flat (1 round)
    vec4 glow[8];  // their colours; w: how soft
    vec4 end;      // haze over all rgb, bloom
    vec4 beat;     // how strong the beat is just now, seconds since it struck, how hard; how far away the middle of the place is
    vec4 gate;     // what of it is lit just now: the solid lights, their light in the air, the grains; how white the grains are
    vec4 beat2;    // the drum before the last: seconds since, how hard; how long the grains take to fly out, to come back
    vec4 hats;     // how strong a hat is just now; how much of the place before is still to be seen, how far it comes at us meanwhile (dm_mix.frag); how much of the name, the mark and who stands there is together (0: all in dust, and others take their place)
} u;
const float F = 1371.;
#define FIGURE vec2(.5, .5) // of the song's picture (binding 6): the upper left quarter who is in the doorway, the upper right who is the statue, the lower half the lettering
#ifdef GRAIN
layout(std430, binding = 1) readonly buffer Home { vec4 g[]; } home; // where, and in w: what kind * 65536 + how bright (0..255) * 256 + chance (0..255)
layout(std430, binding = 2) buffer Sum { uint n[]; } sum;            // red, green, blue; the nearest ball: how near, its colour
layout(binding = 3) uniform sampler3D fa;  // a field that repeats: how it slopes (xyz), its height
layout(binding = 4) uniform sampler3D fb;
layout(binding = 5) uniform sampler2D deep;
layout(binding = 6) uniform sampler2D cover;
uvec4 pcg(uvec4 v)
{
    v = v * 1664525u + 1013904223u; v.x += v.y * v.w; v.y += v.z * v.x; v.z += v.x * v.y; v.w += v.y * v.z; v ^= v >> 16u;
    v.x += v.y * v.w; v.y += v.z * v.x; v.z += v.x * v.y; v.w += v.y * v.z; return v;
}
vec4 rnd(uint a, uint b) { return vec4(pcg(uvec4(a, b, a ^ 0x9E3779B9u, b + 77u)) >> 8u) / 16777216.; }
vec3 P(float x, float y, float z, float horizon) { return vec3((x - 960.) * z / F, (horizon - y) * z / F, -z); }
// Pushed along the slopes of the field, grains that lay evenly run together into bright folds with loose ones between them: the show's threads.
// f: how many of the field's cubes to a unit, much: 0 nothing, 1 the folds begin, 2 they are sharp and cross each other
vec3 fold(vec3 p, float f, float much, vec3 drift) { vec3 a = textureLod(fa, p * f + drift, 0.).xyz, b = textureLod(fb, p * f * 2.17 - drift * 1.6 + .37, 0.).xyz; return -(a + b * .42) * much * .055 / f; }
// The same taken further: step after step down the field's slopes the grains gather in its valleys, thin lines that meet in bright knots; finer slopes then make the lines
// crooked, all grains of one line together. Little depth in it (z), so that a line seen from the front stays a line. much 0 .. 1, crook: how crooked
vec3 threads(vec3 p, float f, float much, float crook, vec3 go)
{
    vec3 q = p * f, z = vec3(1., 1., .30); q *= z; for (int k = 0; k < 3; k++) q -= textureLod(fa, q + go, 0.).xyz * vec3(1, 1, .5) * (much * .030);
    for (int k = 0; k < 2; k++) q -= textureLod(fb, q * 2.6 - go * 1.7 + .37, 0.).xyz * vec3(1, 1, .5) * (much * .010);
    q += textureLod(fa, q * 5.3 + go.yzx * 2.3, 0.).xyz * vec3(1, 1, .5) * (crook * .0042); return q / (z * f) - p;
}
// Grains lie in the store 128 at a time, each such lot from one spot (Dome.cpp, lots()). A lot is a strand: its grains start close together and are carried off by one and the same
// wind, some less far, some further, so they lie one behind the other on a line that bends as smoke or hair does. Lines that begin side by side run side by side.
uint lot(uint i) { return i >> 7u; }
vec3 root(uint i, uint kind, vec3 own) { vec4 g = home.g[i & ~127u]; return (floatBitsToUint(g.w) >> 16u) == kind ? g.xyz : own; }
vec3 wind(vec3 q) { vec3 v = cross(textureLod(fa, q, 0.).xyz, textureLod(fb, q * 1.13 + .37, 0.).xyz); return v / (.30 + length(v)); } // turns, never gathers or thins out
vec3 walk(vec3 p, float f, float len, vec3 push, vec3 go) { float d = len / 9.; for (int k = 0; k < 9; k++) p += (wind(p * f + go) * vec3(1, 1, .6) + push) * d; return p; }
vec3 stir(vec3 p, float f, vec3 drift) { vec3 a = textureLod(fb, p * f + drift, 0.).xyz, b = textureLod(fa, p * f + drift.zxy + .5, 0.).xyz; return cross(a, b) * .6; } // turns without sources
float bump(vec3 p) { return textureLod(fa, p, 0.).w; }
void put(vec2 q, float R, vec3 I, float chance)
{
    int W = int(u.size.x), H = int(u.size.y); float r = R * 1.75; ivec2 lo = max(ivec2(ceil(q - r - .5)), ivec2(0)), hi = min(ivec2(floor(q + r - .5)), ivec2(W, H) - 1); vec3 k = I * 1024.;
    for (int y = lo.y; y <= hi.y; y++) for (int x = lo.x; x <= hi.x; x++) {
        vec2 d = vec2(x, y) + .5 - q; float g = exp(-dot(d, d) / (R * R)) - .047; if (g <= 0.) continue; uvec3 v = uvec3(k * g + chance); uint at = uint(y * W + x) * 4u;
        if (v.x > 0u) atomicAdd(sum.n[at], v.x); if (v.y > 0u) atomicAdd(sum.n[at + 1u], v.y); if (v.z > 0u) atomicAdd(sum.n[at + 2u], v.z);
    }
}
// Large enough to be seen as what it is: a little ball, lit from above, in front of those behind it.
void ball(vec2 q, float R, vec3 I, float z)
{
    int W = int(u.size.x), H = int(u.size.y); ivec2 lo = max(ivec2(ceil(q - R - .5)), ivec2(0)), hi = min(ivec2(floor(q + R - .5)), ivec2(W, H) - 1); uint near = uint(clamp(65535. * (.9 / (z + .9)), 1., 65535.));
    for (int y = lo.y; y <= hi.y; y++) for (int x = lo.x; x <= hi.x; x++) {
        vec2 d = (vec2(x, y) + .5 - q) / R; float l = dot(d, d); if (l > 1.) continue; float s = (1.06 - .34 * (d.y + .3) - .42 * l * l) * smoothstep(1., .55, l); vec3 c = sqrt(clamp(I * s / 4., 0., 1.));
        uint v = (near << 16u) | (uint(c.x * 31. + .5) << 11u) | (uint(c.y * 63. + .5) << 5u) | uint(c.z * 31. + .5); atomicMax(sum.n[uint(y * W + x) * 4u + 3u], v);
    }
}
// One grain on its way from p0 (when the shutter opened) to p: size in units of the place, light, whether it hides behind solid things
void grain(vec3 p0, vec3 p, float R, vec3 I, float chance, bool hides)
{
    vec4 c = u.vp[0] * vec4(p, 1.), c0 = u.vp[1] * vec4(p0, 1.); if (c.w < .12) return; if (c0.w < .12) c0 = c; float m = max(I.x, max(I.y, I.z)); if (m < .004) return;
    vec2 q = vec2(c.x / c.w * .5 + .5, .5 - c.y / c.w * .5) * u.size.xy, q0 = vec2(c0.x / c0.w * .5 + .5, .5 - c0.y / c0.w * .5) * u.size.xy;
    if (any(lessThan(max(q, q0), vec2(-40.))) || any(greaterThan(min(q, q0), u.size.xy + 40.))) return;
    if (hides) { float d = textureLod(deep, clamp(q / u.size.xy, 0., 1.), 0.).x; if (d > 0. && c.w > d + .05) return; }
    float r = R * F * u.more.y / c.w; float most = 9. * u.more.y; if (r > most) { I *= mix(1., (most * most) / (r * r), .6); r = most; } float L = length(q - q0);
    if (r > 3.4 && L < r * .8) { ball(q, r * 1.15, I * 1.15, c.w); return; } // (from 1.75 on all of them were balls: on a large screen that was gravel, not dust)
    float least = .74; if (r < least) { I *= r * r / (least * least); r = least; }
    if (L < r * 1.2) { put(q, r, I, chance); return; }
    int n = clamp(int(L / (r * 1.1)) + 1, 2, 28); I *= pow(float(n), -.62); for (int k = 0; k < n; k++) put(mix(q0, q, (float(k) + chance) / float(n)), r, I, chance);
}
float fling(float t, float up, float back) { return t <= 0. ? 0. : smoothstep(0., up, t) * exp(-max(t - up, 0.) / back); }
float thrown(float ago, float late) { return u.beat.z * fling(u.beat.y - ago - late, u.beat2.z, u.beat2.w) + u.beat2.y * fling(u.beat2.x - ago - late, u.beat2.z, u.beat2.w); } // how far out it is just now, or so long ago
float fling_ = 1.; // how much a drum throws this grain about by itself; 0 for what is one thing (a stone, a comet, a bolt): a place that has a movement of its own for the beat asks for less
float whole_ = 1.; // below 1 while this grain belongs to a name that goes, or comes
// What was one coarse grain is three fine ones, close to where it lay and a few of them further off: most of them faint, now and then a bright point.
void dust(uint i, bool line, vec3 p0, vec3 p, float R, vec3 I, float chance, bool hides) // line: of a name or a mark; these stay as fine and as sharp as they were drawn
{
    if (whole_ < .999) { float gone = 1. - whole_; vec4 r = rnd(i, 77u); vec3 o = ((r.xyz - .5) * vec3(1., 1., .6) + vec3(0., .25, 0.)) * gone * gone * (.05 + .17 * r.w * r.w) * max(-p.z, 4.); p += o; p0 += o; I *= whole_ * whole_ * (1. + .8 * gone); if (I.x + I.y + I.z < .002) return; } // it comes apart into dust, and the next one comes together out of it
    // Every drum throws the dust outwards from what stands in the middle, those further away a moment later; it comes back until the next. Most of it goes a little way, some of it far, so that
    // a line stays a line and sheds sparks. As far on the picture near by as far away. (In the recordings the grains hardly feel the beat; here one is meant to see that they do.)
    vec3 from = p - vec3(0., -.6, -u.beat.w); float far = length(from * vec3(1., 1., .55)) + .01, late = min(far / 250., .06), now = thrown(0., late), was = thrown(u.size.w, late); vec4 own1 = rnd(i, 211u);
    float much = .30 * clamp(-p.z / 14., .25, 2.4) * (line ? .16 : .40 + 2.3 * own1.x * own1.x * own1.x * own1.x) * smoothstep(.2, 2.5, far) * fling_; vec3 to = normalize(from * vec3(1., 1., .22) / (length(from * vec3(1., 1., .22)) + .01) /* aside, hardly at us: there they would grow coarse */ + (line ? vec3(0.) : (own1.yzw - .5) * vec3(.9, .9, .5) + .35 * vec3(-from.y, from.x, 0.) / far));
    p += to * much * now; p0 += to * much * was; I *= .96 + .10 * min(now, 1.5); if (!line && u.hats.x > .01 && fract(own1.w * 41.7 + floor(u.more.x * 9.) * .381) < .05) I *= 1. + 4.5 * u.hats.x; /* others each time */ if (line) { grain(p0, p, R * .80, I * .95, chance, hides); return; } R *= 1. + .07 * min(now, 1.3); // (light goes with the square of it: more would be a flash)
    for (int n = 0; n < 3; n++) { vec4 g = rnd(i * 3u + uint(n), 131u); vec3 o = (g.xyz - .5) * R * (2.0 + 13. * g.w * g.w * g.w) * vec3(1., 1., .8); float own = fract(g.w * 71.3 + g.x * 9.7); grain(p0 + o, p + o, R * (.44 + .26 * own * own), I * (.46 + 1.7 * own * own * own * own), fract(chance + .618 * float(n)), hides); }
}
// The artist's name: letters one unit high round the origin -> along a line from a to b (their feet), as high as h of the 1080 rows there; bow: how far its middle rises
struct Kind { vec3 p; uint kind; float tone, own; }; // (whole_ is set by take())
Kind take(uint i) { vec4 g = home.g[i]; uint w = floatBitsToUint(g.w), q = w >> 16u; int at = int(u.tone[0].w + .5); if (i + 98304u >= uint(u.size.z) || ((q == 8u || q == 12u) && (at == 2 || at == 6 || at == 7 || at == 10))) whole_ = u.hats.w; /* of the song: its name, its mark */ return Kind(g.xyz, w >> 16u, float((w >> 8u) & 255u) / 255., float(w & 255u) / 255.); }
// Whether the lettering covers this place: x from its middle, y from its foot, its height 1
float written(vec2 l) { float A = max(u.more.z, .1), high = min(.48, .98 / A); if (abs(l.x) > A * .5 || l.y < 0. || l.y > 1.) return 0.; return textureLod(cover, vec2(.5 + l.x * high, .75 + (.5 - l.y) * high), 0.).x; }
#endif
