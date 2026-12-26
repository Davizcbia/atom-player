#include "Sculpt.h"
#include "Body.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <thread>

namespace {
void spread(int n, const std::function<void(int)>& f)
{
    const int k = std::max(2, int(std::thread::hardware_concurrency()) - 2);
    std::vector<std::thread> all; std::atomic<int> next{0};
    for (int i = 0; i < std::min(k, 12); ++i) all.emplace_back([&] { for (int j; (j = next++) < n;) f(j); });
    for (auto& t : all) t.join();
}

// How far every point near a body is from its skin, below 0 inside: what lets a mesh melt together with everything else.
struct Field {
    V lo; float step = 1; int n[3] = {}; std::vector<float> d;
    float& at(int x, int y, int z) { return d[(size_t(z) * size_t(n[1]) + size_t(y)) * size_t(n[0]) + size_t(x)]; }
    float at(int x, int y, int z) const { return d[(size_t(z) * size_t(n[1]) + size_t(y)) * size_t(n[0]) + size_t(x)]; }
    float look(V p) const
    {
        const float q[3] = {(p.x - lo.x) / step, (p.y - lo.y) / step, (p.z - lo.z) / step}; float f[3], over = 0; int i[3];
        for (int a = 0; a < 3; ++a) { const float x = std::clamp(q[a], 0.f, float(n[a]) - 1.001f); over += (q[a] - x) * (q[a] - x); i[a] = int(x); f[a] = x - float(i[a]); }
        auto v = [&](int x, int y, int z) { return at(i[0] + x, i[1] + y, i[2] + z); };
        const float in = mix(mix(mix(v(0, 0, 0), v(1, 0, 0), f[0]), mix(v(0, 1, 0), v(1, 1, 0), f[0]), f[1]), mix(mix(v(0, 0, 1), v(1, 0, 1), f[0]), mix(v(0, 1, 1), v(1, 1, 1), f[0]), f[1]), f[2]);
        return over > 0 ? std::sqrt(over * step * step + std::max(0.f, in) * std::max(0.f, in)) : in;
    }
};
float toTriangle(V p, V a, V b, V c, bool* front) // how far, and on which side of it
{
    const V ab = b - a, ac = c - a, n = cross(ab, ac), ap = p - a; const float d1 = dot(ab, ap), d2 = dot(ac, ap);
    V q;
    const V bp = p - b, cp = p - c; const float d3 = dot(ab, bp), d4 = dot(ac, bp), d5 = dot(ab, cp), d6 = dot(ac, cp), vc = d1 * d4 - d3 * d2, vb = d5 * d2 - d1 * d6, va = d3 * d6 - d5 * d4;
    if (d1 <= 0 && d2 <= 0) q = a; else if (d3 >= 0 && d4 <= d3) q = b; else if (vc <= 0 && d1 >= 0 && d3 <= 0) q = a + ab * (d1 / std::max(1e-12f, d1 - d3)); else if (d6 >= 0 && d5 <= d6) q = c;
    else if (vb <= 0 && d2 >= 0 && d6 <= 0) q = a + ac * (d2 / std::max(1e-12f, d2 - d6)); else if (va <= 0 && d4 - d3 >= 0 && d5 - d6 >= 0) q = b + (c - b) * ((d4 - d3) / std::max(1e-12f, (d4 - d3) + (d5 - d6)));
    else { const float k = 1 / std::max(1e-20f, va + vb + vc); q = a + ab * (vb * k) + ac * (vc * k); }
    *front = dot(p - q, n) >= 0; return len(p - q);
}
Field fieldOf(const std::vector<V>& at, const std::vector<uint32_t>& tri, float step, V from, V to) // only between `from` and `to`
{
    Field f; f.step = step; V lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
    for (uint32_t c : tri) { const V p = at[c]; lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)}; hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)}; }
    lo = {std::max(lo.x, from.x), std::max(lo.y, from.y), std::max(lo.z, from.z)}; hi = {std::max(lo.x, std::min(hi.x, to.x)), std::max(lo.y, std::min(hi.y, to.y)), std::max(lo.z, std::min(hi.z, to.z))};
    const float more = step * 9; f.lo = lo - V{more, more, more};
    const float size[3] = {hi.x - lo.x, hi.y - lo.y, hi.z - lo.z}; for (int a = 0; a < 3; ++a) f.n[a] = int((size[a] + 2 * more) / step) + 2;
    const size_t all = size_t(f.n[0]) * size_t(f.n[1]) * size_t(f.n[2]); f.d.assign(all, 1e9f); std::vector<uint8_t> behind(all, 0);
    const int R = 3, slab = 8;
    spread((f.n[2] + slab - 1) / slab, [&](int s) {
        const int z0 = s * slab, z1 = std::min(f.n[2], z0 + slab);
        for (size_t i = 0; i + 2 < tri.size(); i += 3) {
            const V a = (at[tri[i]] - f.lo) * (1 / step), b = (at[tri[i + 1]] - f.lo) * (1 / step), c = (at[tri[i + 2]] - f.lo) * (1 / step);
            const int k0 = std::max(z0, int(std::min({a.z, b.z, c.z})) - R), k1 = std::min(z1 - 1, int(std::max({a.z, b.z, c.z})) + R + 1); if (k0 > k1) continue;
            const int j0 = std::max(0, int(std::min({a.y, b.y, c.y})) - R), j1 = std::min(f.n[1] - 1, int(std::max({a.y, b.y, c.y})) + R + 1), i0 = std::max(0, int(std::min({a.x, b.x, c.x})) - R), i1 = std::min(f.n[0] - 1, int(std::max({a.x, b.x, c.x})) + R + 1);
            for (int z = k0; z <= k1; ++z) for (int y = j0; y <= j1; ++y) for (int x = i0; x <= i1; ++x) {
                bool front; const float d = toTriangle({float(x), float(y), float(z)}, a, b, c, &front); float& e = f.at(x, y, z);
                if (d < e - 1e-4f || (d < e + 1e-4f && front)) { e = d; behind[size_t(&e - f.d.data())] = !front; }
            }
        }
    });
    // Outside is what can be reached from the corner without coming close to the skin: bodies may run through one another.
    std::vector<uint8_t> outside(all, 0); std::vector<uint32_t> go{0}; outside[0] = 1;
    const int64_t sx = 1, sy = f.n[0], sz = int64_t(f.n[0]) * f.n[1];
    while (!go.empty()) {
        const uint32_t c = go.back(); go.pop_back(); const int x = int(c % uint32_t(f.n[0])), y = int(c / uint32_t(f.n[0]) % uint32_t(f.n[1])), z = int(int64_t(c) / sz);
        auto to = [&](bool in, int64_t by) { if (!in) return; const size_t k = size_t(int64_t(c) + by); if (!outside[k] && f.d[k] > .56f) { outside[k] = 1; go.push_back(uint32_t(k)); } };
        to(x > 0, -sx); to(x + 1 < f.n[0], sx); to(y > 0, -sy); to(y + 1 < f.n[1], sy); to(z > 0, -sz); to(z + 1 < f.n[2], sz);
    }
    for (int pass = 0; pass < 2; ++pass) { // farther off roughly is enough
        const int s = pass ? -1 : 1;
        for (int z = pass ? f.n[2] - 1 : 0; z >= 0 && z < f.n[2]; z += s) for (int y = pass ? f.n[1] - 1 : 0; y >= 0 && y < f.n[1]; y += s) for (int x = pass ? f.n[0] - 1 : 0; x >= 0 && x < f.n[0]; x += s) {
            float& e = f.at(x, y, z); if (e < 2.5f) continue;
            for (int c = -1; c <= 0; ++c) for (int b = -1; b <= 1; ++b) for (int a = -1; a <= 1; ++a) {
                if (c == 0 && (b > 0 || (b == 0 && a >= 0))) continue; const int X = x + a * s, Y = y + b * s, Z = z + c * s;
                if (X < 0 || Y < 0 || Z < 0 || X >= f.n[0] || Y >= f.n[1] || Z >= f.n[2]) continue;
                const int k = std::abs(a) + std::abs(b) + std::abs(c); e = std::min(e, f.at(X, Y, Z) + (k == 1 ? .95f : k == 2 ? 1.36f : 1.66f));
            }
        }
    }
    for (size_t i = 0; i < all; ++i) f.d[i] *= step * (outside[i] || (f.d[i] <= .56f && !behind[i]) ? 1.f : -1.f);
    return f;
}

// What a sculpture is made of. Lengths are those of the drawing it was laid out in; `unitLong` of them are 1.
struct Part {
    enum Kind { Ball, Bone, Blade, Slab, Ring, Bend, Cast, Limb } kind;
    V a, b, c;             // ball: middle, half widths; bone: from, to; blade: from, to, which way its flat faces; bend: from, over, to
    float r0, r1, w;       // thick at either end; blade: half its width; ring: its own radius
    float soft;            // how it melts into the others
    float fray, glow;      // how it frays, how it shines by itself
    int cut;               // 1: taken away
    float turn;            // ball, slab, ring: turned about z, tilt about y
    float tilt;
    float heat = 1, cold = 1; // how much of the warm light it takes, and of the cool one
    float puff = 0, puffs = 1; // how far it billows, and how long a billow is
    int cast = 0;          // which of the plan's bodies, or of its limbs
};
float ballAt(V p, const Part& q)
{
    p = p - q.a;
    if (q.turn != 0) { const float c = std::cos(q.turn), s = std::sin(q.turn); p = {p.x * c + p.y * s, p.y * c - p.x * s, p.z}; }
    if (q.tilt != 0) { const float c = std::cos(q.tilt), s = std::sin(q.tilt); p = {p.x * c + p.z * s, p.y, p.z * c - p.x * s}; }
    const V k = {p.x / q.b.x, p.y / q.b.y, p.z / q.b.z}, g = {k.x / q.b.x, k.y / q.b.y, k.z / q.b.z};
    const float l = len(k), m = len(g);
    return l < 1e-5f ? -std::min({q.b.x, q.b.y, q.b.z}) : l * (l - 1) / std::max(1e-6f, m);
}
float boneAt(V p, V a, V b, float r0, float r1) { const V d = b - a; const float t = clamp1(dot(p - a, d) / std::max(1e-9f, dot(d, d))); return len(p - a - d * t) - mix(r0, r1, t); }
float bladeAt(V p, const Part& q) // a feather's shape: broad, thin, narrowing to its end
{
    const V d = q.b - q.a, l = unit(d), s = unit(cross(l, q.c)), n = cross(s, l);
    const float L = len(d), u = dot(p - q.a, l), t = clamp1(u / L), wide = q.w * mix(.55f, 1.f, ss(0, .35f, t)) * std::sqrt(std::max(.02f, 1 - std::pow(std::max(0.f, (t - .55f) / .45f), 2.f))), thick = mix(q.r0, q.r1, t);
    const float x = dot(p - q.a, s), y = dot(p - q.a, n), k = thick / std::max(thick, wide), over = u < 0 ? -u : u > L ? u - L : 0;
    return std::sqrt(over * over + x * x * k * k + y * y) - thick;
}
float slabAt(V p, const Part& q)
{
    p = p - q.a;
    { const float c = std::cos(q.tilt), s = std::sin(q.tilt); p = {p.x * c + p.z * s, p.y, p.z * c - p.x * s}; }
    const V e = {std::abs(p.x) - q.b.x + q.r0, std::abs(p.y) - q.b.y + q.r0, std::abs(p.z) - q.b.z + q.r0}, o = {std::max(e.x, 0.f), std::max(e.y, 0.f), std::max(e.z, 0.f)};
    return len(o) + std::min(0.f, std::max({e.x, e.y, e.z})) - q.r0;
}
float ringAt(V p, const Part& q) // like a rope: thicker and thinner as it goes round
{
    p = p - q.a;
    { const float c = std::cos(q.tilt), s = std::sin(q.tilt); p = {p.x * c + p.z * s, p.y, p.z * c - p.x * s}; }
    const float a = std::atan2(p.y, p.x), k = .5f + .5f * std::cos(a - q.turn), lump = 1 + .20f * std::sin(a * 9) + .12f * std::sin(a * 17 + 2);
    const float x = std::sqrt(p.x * p.x + p.y * p.y) - q.w;
    return std::sqrt(x * x + p.z * p.z) - mix(q.r1, q.r0, k) * lump;
}
float bendAt(V p, const Part& q)
{
    float best = 1e9f; V last = q.a;
    for (int i = 1; i <= 8; ++i) { const float t = float(i) / 8, s = 1 - t; const V now = q.a * (s * s) + q.b * (2 * s * t) + q.c * (t * t); best = std::min(best, boneAt(p, last, now, mix(q.r0, q.r1, t - .125f), mix(q.r0, q.r1, t))); last = now; }
    return best;
}
float wave3(V p);
struct Plan {
    std::vector<Part> part;
    float cx, cy, unitLong;      // the drawing's middle, and how long 1 is
    V lo, hi, cool, warm;        // the block; where the two lights stand
    float soft = 10, fray = .3f, heat = 1, cold = 1, puff = 0, puffs = 1;
    std::vector<Field> cast;     // bodies, measured in the block's lengths
    std::vector<std::pair<Body::Mesh, float>> mesh; // before that
    struct Knot { V at; float r, glow; }; std::vector<std::vector<Knot>> limbs; // arms and legs: one smooth line each, as thick as it says on the way, without a swelling at a joint
    void limb(const std::vector<std::array<float, 5>>& way, float folds = 0, float fine = 20); // folds: how deep its cloth wrinkles
    float lumps = 0; // and how deep the small lumps on it are
    float limbAt(V p, const Part& q, float* glow) const
    {
        const auto& k = limbs[size_t(q.cast)]; float best = 1e9f; for (size_t i = 1; i < k.size(); ++i) { const V d = k[i].at - k[i - 1].at, e = p - k[i - 1].at; const float t = clamp1(dot(e, d) / std::max(1e-9f, dot(d, d))), l = len(e - d * t) - mix(k[i - 1].r, k[i].r, t); if (l < best) { best = l; if (glow) *glow = mix(k[i - 1].glow, k[i].glow, t); } } if (q.w > 0 && best < q.w * 3) best -= q.w * 2 * (wave3({p.x * q.r0, p.y * q.r0 * 1.5f, p.z * q.r0}) - .5f) + (q.r1 > 0 ? q.r1 * 2 * (wave3({p.x * q.r0 * 2.7f + 5, p.y * q.r0 * 2.9f, p.z * q.r0 * 2.7f}) - .5f) : 0); return best;
    }
    bool flip = true;            // the drawing's y goes down
    Part& add(Part p) { p.heat = heat; p.cold = cold; p.puff = puff; p.puffs = puffs; part.push_back(p); return part.back(); }
    void ball(float x, float y, float z, float a, float b, float c, float turn = 0, float tilt = 0) { add({Part::Ball, {x, y, z}, {a, b, c}, {}, 0, 0, 0, soft, fray, 0, 0, turn, tilt}); }
    void bone(V a, V b, float r0, float r1) { add({Part::Bone, a, b, {}, r0, r1, 0, soft, fray, 0, 0, 0, 0}); }
    void bones(std::initializer_list<std::array<float, 4>> way) { const std::array<float, 4>* last = nullptr; for (const auto& w : way) { if (last) bone({(*last)[0], (*last)[1], (*last)[2]}, {w[0], w[1], w[2]}, (*last)[3], w[3]); last = &w; } }
    void blade(V a, V b, V face, float wide, float r0, float r1) { add({Part::Blade, a, b, face, r0, r1, wide, soft, fray, 0, 0, 0, 0}); }
    void bend(V a, V b, V c, float r0, float r1) { add({Part::Bend, a, b, c, r0, r1, 0, soft, fray, 0, 0, 0, 0}); }
    void body(const Body::Mesh& m, float thicker = 0) { Part p{Part::Cast, {}, {}, {}, thicker, 0, 0, soft, fray, 0, 0, 0, 0}; p.cast = int(mesh.size()); mesh.push_back({m, thicker}); add(p); }
    V own(V p) const { return {(p.x - cx) / unitLong, (flip ? -1 : 1) * (p.y - cy) / unitLong, p.z / unitLong}; }
    // Threads of cloud along a smooth line: `wide` across it (from its start to its end), `n` of them, each only a stretch of the way. Neighbours wave together.
    struct Silk { float fine = .006f, deep = .5f, wave = .5f, shortest = .25f, longest = .9f, clump = 1, hides = .5f; bool behind = false; float cloud = .85f, drawn = .35f, grain = 16; V sun{-.5f, .8f, 0}; float folds = 7, shade = .22f; };
    // A rope of cloud: so thick at every point of its way, melted into the block; flat: how much thinner it is from front to back.
    struct Rope { std::vector<V> at; std::vector<float> r; float fray, flat, milk, heat, cold; }; std::vector<Rope> ropes;
    void rope(const std::vector<V>& way, const std::vector<float>& wide, float frays, float flat = 1, float milk = 0) { Rope o; o.fray = frays; o.flat = flat; o.milk = milk; o.heat = heat; o.cold = cold; for (const V& p : way) o.at.push_back(own(p)); for (float w : wide) o.r.push_back(w / unitLong); ropes.push_back(o); }
    std::vector<Sculpt::Wisp> glints; // leaves of light: drawn as they are
    std::vector<Sculpt::Wisp> wisp, behind; float burns = 0; // 1: its warm colours burn deeper when it is near
    void silk(const std::vector<V>& way, const std::vector<float>& wide, int n, V from, V to, float bright, const Silk& o);
    void rim(const std::vector<V>& way, V colour, float bright, float fine, float glow = 5, bool back = false); // a bright edge with a glow round it
    // A soft cloud that is only smoke: threads as thick as it, darker on the side away from `sun` (x, y).
    void smoke(V at, float a, float b, int n, V dark, V lit, V sun, float bright, float hides, bool back = false, float grain = 11, float rough = .85f, V along = {1, 0, 0});
    // A patch (a long, b wide) of one large cloud: where patches with the same `layer` meet, its billows run on. `drawn` below 1 draws them out along `along`.
    void fleece(V at, float a, float b, V dark, V lit, V sun, float bright, float hides, float grain, float rough, V along = {1, 0, 0}, float drawn = .7f, float layer = .37f, bool back = false);
    // One thread by itself, from p to q, bent aside; `cloud` how much of the noise shows in it.
    // A band of fleece along a way: `wide` and `bright` (0 .. 2, dark blue to pale) are given along it, its folds run with it.
    void band(const std::vector<V>& way, const std::vector<float>& wide, const std::vector<float>& bright, V dark, V lit, V sun, float hides, float grain, float rough, float drawn = .5f, float layer = .37f, bool back = false);
    void stroke(V p, V q, V bend, float r0, float r1, float b0, float b1, V colour, float hides, float cloud = 0, float grain = 16);
    // One thread through many points without a joint to be seen: how thick and bright it is at each, its colour from its start (0) to its end (1); the cloud in it runs on along it.
    void chain(const std::vector<V>& p, const std::vector<float>& r, const std::vector<float>& b, const std::function<V(float)>& colour, float hides, float cloud = 0, float grain = 16, float aside = 0, float chance = -1);
    // Where something is that a picture taken from `look` (how far off, where in the show's picture 0, 0 is) shows at x, y, when it stands z nearer.
    V look{6, .5f, .28125f}; V on(float x, float y, float z) const { const float k = 1 - z / look.x; return {x * k - (look.y - .5f) * z / .8f, y * k + (look.z - .28125f) * z / .8f, z}; }
    void leaf(V at, float size, float turn, V colour, float bright); // two or three short strokes in a glow
    uint32_t dice = 7;
    float roll() { dice = dice * 1664525u + 1013904223u; const uint32_t h = (dice ^ (dice >> 15)) * 2246822519u; return float((h ^ (h >> 13)) & 0xffffff) / 16777216.f; }
    void cutBall(float x, float y, float z, float a, float b, float c, float turn = 0) { add({Part::Ball, {x, y, z}, {a, b, c}, {}, 0, 0, 0, soft, fray, 0, 1, turn, 0}); }
};
V along(const std::vector<V>& way, float t);
float chance(int x, int y, int z, int k);
float wave3(V p) // smooth chance, 0 .. 1
{
    const int x = int(std::floor(p.x)), y = int(std::floor(p.y)), z = int(std::floor(p.z)); auto s = [](float v) { return v * v * (3 - 2 * v); }; const float a = s(p.x - float(x)), b = s(p.y - float(y)), c = s(p.z - float(z));
    auto h = [&](int i, int j, int k) { return chance(x + i, y + j, z + k, 9); };
    return mix(mix(mix(h(0, 0, 0), h(1, 0, 0), a), mix(h(0, 1, 0), h(1, 1, 0), a), b), mix(mix(h(0, 0, 1), h(1, 0, 1), a), mix(h(0, 1, 1), h(1, 1, 1), a), b), c);
}
void Plan::silk(const std::vector<V>& way, const std::vector<float>& wide, int n, V from, V to, float bright, const Silk& o)
{
    float L = 0; { V last = way.front(); for (int i = 1; i <= 24; ++i) { const V q = along(way, float(i) / 24); L += len(q - last); last = q; } }
    const float seed = 50 * roll(); auto widthAt = [&](float t) { const float x = clamp1(t) * float(wide.size() - 1); const size_t i = std::min(wide.size() - 1, size_t(x)), j = std::min(wide.size() - 1, i + 1); return mix(wide[i], wide[j], x - float(i)); };
    // So many of them lie over one another that together they are about as bright as asked for.
    float mean = 0; for (float w : wide) mean += std::abs(w) / float(wide.size());
    if (o.hides < .9f) bright *= std::min(1.f, 1.5f / std::max(1e-3f, float(n) * .5f * (o.shortest + o.longest) * .62f * o.fine / std::max(o.fine, mean)));
    for (int i = 0; i < n; ++i) {
        const float u = (roll() + roll() + roll()) / 1.5f - 1, w = (roll() + roll()) - 1, l = mix(o.shortest, o.longest, roll()), t0 = roll() * (1 - l) , light = bright * (.45f + 1.1f * roll()), thick = o.fine * (.55f + .9f * roll()), hue = clamp1(.5f + u * .35f + .7f * (roll() - .5f));
        const V colour = mix(from, to, hue); const int K = std::clamp(int(std::ceil(l * L / .09f)), 2, 14);
        auto at = [&](float t) {
            const V p = along(way, t), d = along(way, std::min(1.f, t + .01f)) - along(way, std::max(0.f, t - .01f)); const V side = unit(cross(d, V{0, 0, 1})); const float a = widthAt(t), s = t * L;
            const float e = (wave3({s * 5.5f + seed, u * 1.6f + seed, 1}) - .5f) * 2 + (wave3({s * 13, u * 4 + seed, 5}) - .5f) * .9f, f = (wave3({s * 5 + seed, w * 1.6f, 12}) - .5f) * 2;
            return p + side * (a * (u + o.wave * e)) + V{0, 0, a * o.deep * (w + o.wave * f)};
        };
        auto shine = [&](float t) { const float x = (t - t0) / l, k = ss(0, .28f, x) * ss(1.f, .62f, x), c = wave3({u * 3.2f + seed, t * L * 3.5f, 3}); return light * k * mix(1.f, 2.6f * c * c, o.clump); };
        const float chance4 = seed * .137f; std::vector<V> node(size_t(K + 1)); std::vector<float> glow(size_t(K + 1)); for (int j = 0; j <= K; ++j) { const float t = t0 + l * float(j) / float(K); node[size_t(j)] = at(t); glow[size_t(j)] = shine(t); }
        const float tag = std::floor(clamp1(o.hides) * 99) / 100 + .0099f * roll();
        for (int j = 0; j < K; ++j) {
            const V p = node[size_t(j)], q = node[size_t(j + 1)], m0 = (q - node[size_t(std::max(0, j - 1))]) * (j ? .5f : 1.f), m1 = (node[size_t(std::min(K, j + 2))] - p) * (j + 1 < K ? .5f : 1.f), c = p + m0 * (1 / 3.f), d = q - m1 * (1 / 3.f);
            if (glow[size_t(j)] + glow[size_t(j + 1)] < .004f) continue;
            const auto P = own(p), Q = own(q), C = own(c), D = own(d); const float r = thick / unitLong;
            (o.behind ? behind : wisp).push_back({{P.x, P.y, P.z, r}, {Q.x, Q.y, Q.z, r}, {C.x, C.y, C.z, glow[size_t(j)]}, {D.x, D.y, D.z, glow[size_t(j + 1)]}, {colour.x, colour.y, colour.z, tag}, {(t0 + l * float(j) / float(K)) * L, (t0 + l * float(j + 1) / float(K)) * L, widthAt(t0 + l * float(j) / float(K)) * u, widthAt(t0 + l * float(j + 1) / float(K)) * u}, {o.cloud, o.drawn, o.grain, chance4 + .0015f * w}, {dot(unit(q - p), o.sun) * .5f, dot(unit(cross(q - p, V{0, 0, 1})), o.sun), o.folds, 0}, {colour.x * o.shade, colour.y * o.shade, colour.z * o.shade, burns}});
        }
    }
}
void Plan::rim(const std::vector<V>& way, V colour, float bright, float fine, float glow, bool back)
{
    Silk o; o.behind = back; o.fine = fine; o.deep = 0; o.wave = 2.2f; o.shortest = .55f; o.longest = 1.f; o.clump = .35f; o.cloud = .25f; o.grain = 60; silk(way, {fine * .7f}, 6, colour, mix(colour, V{1, 1, 1}, .25f), bright * 1.25f, o);
    if (glow > 0) { o.fine = fine * glow; o.hides = 0; o.clump = .2f; o.shortest = .8f; o.cloud = 0; silk(way, {fine}, 3, colour * .7f, colour * .7f, bright * .20f, o); }
}
void Plan::smoke(V at, float a, float b, int n, V dark, V lit, V sun, float bright, float hides, bool back, float grain, float rough, V along)
{
    const float s = std::max(1e-4f, std::hypot(sun.x, sun.y));
    for (int i = 0; i < n; ++i) { // the first fills it, the others are smaller heads on it
        const float g = 6.2832f * roll(), r = i ? .62f * std::sqrt(roll()) : 0, size = i ? .40f + .30f * roll() : .95f; const V m = at + V{std::cos(g) * r * a, std::sin(g) * r * b, .004f * float(i)}, d = along * (a * size), bent{0, .10f * b * (roll() - .5f), 0};
        const V P = own(m - d), Q = own(m + d), C = own(m - d * .33f + bent), D = own(m + d * .33f + bent); const float R = b * size / unitLong / 1.55f;
        (back ? behind : wisp).push_back({{P.x, P.y, P.z, R}, {Q.x, Q.y, Q.z, R}, {C.x, C.y, C.z, bright}, {D.x, D.y, D.z, bright}, {lit.x, lit.y, lit.z, std::floor(clamp1(hides) * 99) / 100 + .0099f * roll()}, {P.x, Q.x, m.y / unitLong, m.y / unitLong}, {rough, 1.f, grain, roll()}, {(sun.x * along.x + sun.y * along.y) / s, (sun.y * along.x - sun.x * along.y) / s, 2.6f, 1}, {dark.x, dark.y, dark.z, burns}});
    }
}
void Plan::fleece(V at, float a, float b, V dark, V lit, V sun, float bright, float hides, float grain, float rough, V along, float drawn, float layer, bool back)
{
    along = unit(along); const V side{-along.y, along.x, 0}; V d = along * a; a *= 1.4f; b *= 1.4f; d = d * 1.4f; const V P = own(at - d), Q = own(at + d), C = own(at - d * .333f), D = own(at + d * .333f); const float R = b / unitLong / 1.55f, s = std::max(1e-4f, std::hypot(sun.x, sun.y)), u = dot(at, along) / unitLong, v = dot(at, side) / unitLong;
    (back ? behind : wisp).push_back({{P.x, P.y, P.z, R}, {Q.x, Q.y, Q.z, R}, {C.x, C.y, C.z, bright}, {D.x, D.y, D.z, bright}, {lit.x, lit.y, lit.z, std::floor(clamp1(hides) * 99) / 100 + .0099f * layer}, {u - a / unitLong, u + a / unitLong, v, v}, {rough, drawn, grain, layer}, {dot(sun, along) / s, dot(sun, side) / s, 5.5f, 3}, {dark.x, dark.y, dark.z, burns}});
}
void Plan::band(const std::vector<V>& way, const std::vector<float>& wide, const std::vector<float>& bright, V dark, V lit, V sun, float hides, float grain, float rough, float drawn, float layer, bool back)
{
    auto of = [](const std::vector<float>& v, float t) { const float x = clamp1(t) * float(v.size() - 1); const size_t i = std::min(v.size() - 1, size_t(x)), j = std::min(v.size() - 1, i + 1); return mix(v[i], v[j], ss(0, 1, x - float(i))); };
    const int K = std::max(3, int(way.size() - 1) * 3); std::vector<V> p; for (int i = 0; i <= K; ++i) p.push_back(along(way, float(i) / float(K)));
    auto to = [&](int i) { return (p[size_t(std::min(K, i + 1))] - p[size_t(std::max(0, i - 1))]) * (i == 0 || i == K ? 1.f : .5f); };
    const float s = std::max(1e-4f, std::hypot(sun.x, sun.y)), aside = 3.1f * layer; float far = 0;
    for (int i = 0; i < K; ++i) {
        const float t0 = float(i) / float(K), t1 = float(i + 1) / float(K); const V a = p[size_t(i)], b = p[size_t(i + 1)], P = own(a), Q = own(b), C = own(a + to(i) * .3333f), D = own(b - to(i + 1) * .3333f), d = unit(b - a), o{-d.y, d.x, 0}; const float l = len(b - a) / unitLong;
        (back ? behind : wisp).push_back({{P.x, P.y, P.z, of(wide, t0) * 1.4f / unitLong / 1.55f}, {Q.x, Q.y, Q.z, of(wide, t1) * 1.4f / unitLong / 1.55f}, {C.x, C.y, C.z, of(bright, t0)}, {D.x, D.y, D.z, of(bright, t1)}, {lit.x, lit.y, lit.z, std::floor(clamp1(hides) * 99) / 100 + .0099f * layer}, {far, far + l, aside, aside}, {rough, drawn, grain, layer}, {dot(sun, d) / s, dot(sun, o) / s, 5.5f, 4}, {dark.x, dark.y, dark.z, burns}});
        far += l;
    }
}
void Plan::stroke(V p, V q, V bend, float r0, float r1, float b0, float b1, V colour, float hides, float cloud, float grain)
{
    const V P = own(p), Q = own(q), C = own(mix(p, q, .33f) + bend), D = own(mix(p, q, .67f) + bend), d = unit(q - p), sun{-.5f, .8f, 0}; const float L = std::sqrt(dot(q - p, q - p)) / unitLong, x = 7 * roll();
    wisp.push_back({{P.x, P.y, P.z, r0 / unitLong}, {Q.x, Q.y, Q.z, r1 / unitLong}, {C.x, C.y, C.z, b0}, {D.x, D.y, D.z, b1}, {colour.x, colour.y, colour.z, std::floor(clamp1(hides) * 99) / 100 + .0099f * roll()}, {x, x + L, 0, 0}, {cloud, .5f, grain, roll()}, {dot(d, sun) * .5f, dot(unit(cross(d, V{0, 0, 1})), sun), 3, 0}, {colour.x * .3f, colour.y * .3f, colour.z * .3f, burns}});
}
void Plan::chain(const std::vector<V>& p, const std::vector<float>& r, const std::vector<float>& b, const std::function<V(float)>& colour, float hides, float cloud, float grain, float aside, float chance)
{
    const int n = int(p.size()) - 1; if (n < 1) return; if (chance < 0) chance = roll(); const float x0 = 7 * chance; float far = 0; const V sun{-.5f, .8f, 0};
    auto to = [&](int i) { return (p[size_t(std::min(n, i + 1))] - p[size_t(std::max(0, i - 1))]) * (i == 0 || i == n ? 1.f : .5f); };
    for (int i = 0; i < n; ++i) {
        const V P = own(p[size_t(i)]), Q = own(p[size_t(i + 1)]), C = own(p[size_t(i)] + to(i) * .3333f), D = own(p[size_t(i + 1)] - to(i + 1) * .3333f), d = unit(p[size_t(i + 1)] - p[size_t(i)]), c = colour((float(i) + .5f) / float(n)); const float l = len(p[size_t(i + 1)] - p[size_t(i)]) / unitLong;
        if (b[size_t(i)] > .004f || b[size_t(i + 1)] > .004f) wisp.push_back({{P.x, P.y, P.z, r[size_t(i)] / unitLong}, {Q.x, Q.y, Q.z, r[size_t(i + 1)] / unitLong}, {C.x, C.y, C.z, b[size_t(i)]}, {D.x, D.y, D.z, b[size_t(i + 1)]}, {c.x, c.y, c.z, std::floor(clamp1(hides) * 99) / 100 + .0099f * chance}, {x0 + far, x0 + far + l, aside, aside}, {cloud, .5f, grain, chance}, {dot(d, sun) * .5f, dot(unit(cross(d, V{0, 0, 1})), sun), 4, 0}, {c.x * .3f, c.y * .3f, c.z * .3f, burns}});
        far += l;
    }
}
void Plan::leaf(V at, float size, float turn, V colour, float bright)
{
    const V l{std::cos(turn), std::sin(turn), 0}, n{-l.y, l.x, 0};
    auto put = [&](V o, float half, float thick, float bend, float b, float hides, V c) { const V P = own(o - l * half), Q = own(o + l * half), C = own(o - l * half * .33f + n * bend), D = own(o + l * half * .33f + n * bend); glints.push_back({{P.x, P.y, P.z, thick / unitLong}, {Q.x, Q.y, Q.z, thick / unitLong}, {C.x, C.y, C.z, b}, {D.x, D.y, D.z, b}, {c.x, c.y, c.z, std::floor(hides * 99) / 100 + .0099f * roll()}, {}, {}, {0, 0, 0, 2}, {}}); };
    // the glow, wide and faint, then nearer and brighter; in it one stroke, seldom two or three
    put(at, size * 2.0f, size * 1.3f, 0, bright * .20f, 0, V{colour.x * .10f, colour.y * .55f, colour.z}); put(at, size * .95f, size * .55f, 0, bright * .42f, 0, V{colour.x * .5f, colour.y * .9f, colour.z});
    const int k = roll() < .78f ? 1 : 2;
    for (int i = 0; i < k; ++i) put(at + n * (size * .32f * (float(i) - .5f * float(k - 1))) + l * (size * .3f * (roll() - .5f)), size * (.62f + .25f * roll()), size * .085f, size * .14f, bright * (1.f + .6f * roll()), .5f, mix(colour, V{1, 1, 1}, .45f));
}
// The distance, with everything melted together; also what frays and shines there.
float chance(int x, int y, int z, int k) { uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + uint32_t(z) * 2147483647u + uint32_t(k) * 974711u; h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16; return float(h & 0xffffff) / 16777216.f; }
float billow(V p) // round heads packed close, with creases between them: 0 in a crease, 1 on top
{
    const int x = int(std::floor(p.x)), y = int(std::floor(p.y)), z = int(std::floor(p.z)); float best = 9;
    for (int c = -1; c <= 1; ++c) for (int b = -1; b <= 1; ++b) for (int a = -1; a <= 1; ++a) {
        const int X = x + a, Y = y + b, Z = z + c; const V q = {float(X) + chance(X, Y, Z, 1) - p.x, float(Y) + chance(X, Y, Z, 2) - p.y, float(Z) + chance(X, Y, Z, 3) - p.z}; best = std::min(best, dot(q, q));
    }
    return clamp1(1 - best * 1.15f);
}
float partAt(const Plan& s, V p, const Part& q)
{
    switch (q.kind) {
    case Part::Ball: return ballAt(p, q);
    case Part::Bone: return boneAt(p, q.a, q.b, q.r0, q.r1);
    case Part::Blade: return bladeAt(p, q);
    case Part::Slab: return slabAt(p, q);
    case Part::Ring: return ringAt(p, q);
    case Part::Bend: return bendAt(p, q);
    case Part::Limb: return s.limbAt(p, q, nullptr);
    case Part::Cast: return s.cast[size_t(q.cast)].look(s.own(p)) * s.unitLong - q.r0;
    }
    return 1e9f;
}
using Those = std::vector<const Part*>;
float farAt(const Plan& s, const Those& those, V p, float* fray, float* glow, float* heat = nullptr, float* cold = nullptr)
{
    float d = 1e9f, f = 0, g = 0, w = 0, t = 0, r = 0, puff = 0, puffs = 0, pw = 0, pq = 0;
    for (const Part* o : those) {
        const Part& q = *o; const float e = partAt(s, p, q), k = std::max(1e-3f, q.soft);
        if (q.cut) { const float h = clamp1(.5f - .5f * (d + e) / k); d = mix(d, -e, h) + k * h * (1 - h); continue; }
        if (d > 1e8f) d = e; else { const float h = clamp1(.5f + .5f * (d - e) / k); d = mix(d, e, h) - k * h * (1 - h); }
        const float m = std::exp(-std::max(0.f, e) / (k * .6f + .0035f * s.unitLong)); pw += m;
        if (q.puff > 0) { puff += m * q.puff; puffs += m * q.puffs; pq += m; }
        if (fray) { f += m * q.fray; if (q.kind == Part::Limb) { float own = 0; s.limbAt(p, q, &own); g += m * own; } else g += m * q.glow; t += m * q.heat; r += m * q.cold; w += m; }
    }
    if (puff > 0 && pw > 1e-4f && d < puff / pw * 1.6f) {
        const float a = puff / pw, l = puffs / std::max(1e-6f, pq); const V q = p * (1 / std::max(1e-6f, l)); const V bent = q + V{billow(q * .5f + V{7, 1, 3}), billow(q * .5f + V{2, 9, 4}), billow(q * .5f + V{5, 3, 8})} * .5f;
        d -= a * (billow(bent) * .62f + billow(bent * 2.3f) * .26f + billow(bent * 5.1f) * .12f - .30f);
    }
    if (fray) { *fray = w > 1e-6f ? f / w : 0; *glow = w > 1e-6f ? g / w : 0; *heat = w > 1e-6f ? t / w : 1; *cold = w > 1e-6f ? r / w : 1; }
    return d;
}
// What of it matters within `reach` of a point: all else is too far to be seen or to melt in there.
float nearOf(const Plan& s, V p, float reach, Those& those, std::vector<float>& e)
{
    float best = 1e9f; e.resize(s.part.size());
    for (size_t i = 0; i < s.part.size(); ++i) { e[i] = partAt(s, p, s.part[i]); if (!s.part[i].cut) best = std::min(best, e[i]); }
    those.clear();
    for (size_t i = 0; i < s.part.size(); ++i) if (e[i] < (s.part[i].cut ? reach + s.part[i].soft : best + 2 * reach + 1.2f * s.part[i].soft + s.part[i].puff)) those.push_back(&s.part[i]);
    return best;
}
uint16_t half(float v)
{
    uint32_t b; std::memcpy(&b, &v, 4);
    const uint32_t s = (b >> 16) & 0x8000; int e = int((b >> 23) & 255) - 112; uint32_t m = b & 0x7fffff;
    if (e <= 0) { if (e < -10) return uint16_t(s); m = (m | 0x800000) >> (1 - e); return uint16_t(s | ((m + 0x1000) >> 13)); }
    if (e > 30) return uint16_t(s | 0x7bff);
    return uint16_t(s | (uint32_t(e) << 10) | (m >> 13)) + uint16_t((m >> 12) & 1);
}
// ---- The six ----
Plan tree() // a tree whose crown is a storm cloud, on a bank of clouds
{   // measured on the recording's second 157 (a unit is 1120 of its points; 0, 0 is in the crown)
    Plan s; s.cx = s.cy = 0; s.unitLong = 1; s.flip = false; s.cool = {-.62f, .70f, -.36f}; s.warm = {.93f, .22f, -.12f};
    auto balls = [&](std::initializer_list<std::array<float, 7>> all) { for (const auto& b : all) s.ball(b[0], b[1], b[2], b[3], b[4], b[5], b[6]); };
    // The crown: a dark heart, a knob at its left end, a head above, heavy masses on the right down to below the first branches.
    s.soft = .05f; s.fray = .75f; s.puff = .030f; s.puffs = .13f; s.heat = .03f; s.cold = .55f;
    balls({{-.03f, .085f, 0, .27f, .090f, .17f, .04f}, {-.20f, .12f, 0, .14f, .060f, .13f, .10f}, {-.405f, .075f, .02f, .055f, .060f, .07f, 0}, {.02f, .20f, -.04f, .20f, .070f, .13f, .16f}, {-.18f, .20f, -.05f, .17f, .060f, .11f, .16f}});
    s.cold = 1.25f; balls({{-.28f, .235f, .05f, .150f, .035f, .09f, .22f}, {-.08f, .270f, .06f, .150f, .035f, .09f, .06f}, {.05f, .285f, .06f, .090f, .028f, .07f, -.05f}, {-.42f, .160f, .05f, .050f, .040f, .06f, .9f}, {-.20f, .330f, .0f, .110f, .030f, .07f, .25f}});
    s.cold = .9f; balls({{.13f, .415f, -.02f, .100f, .058f, .09f, -.1f}, {.04f, .345f, -.04f, .090f, .050f, .08f, .3f}, {.18f, .315f, .00f, .085f, .070f, .10f, 0}});
    s.heat = .42f; s.cold = .25f; balls({{.245f, .385f, -.01f, .050f, .055f, .07f, -.6f}, {.325f, .285f, .00f, .050f, .065f, .08f, .5f}, {.350f, .195f, .00f, .038f, .050f, .07f, 0}, {.345f, .080f, -.02f, .025f, .080f, .06f, 0}});
    s.heat = .34f; s.cold = .10f; balls({{.17f, .060f, .03f, .130f, .115f, .14f, -.2f}, {.19f, -.060f, .03f, .130f, .095f, .13f, -.15f}});
    // Trunk and roots: thin, bent, wider below, standing astride on the clouds.
    s.soft = .030f; s.fray = .16f; s.puff = .006f; s.puffs = .05f; s.heat = .02f; s.cold = .5f;
    s.bones({{.015f, .00f, 0, .075f}, {.005f, -.09f, 0, .050f}, {.010f, -.15f, 0, .036f}, {.010f, -.21f, 0, .034f}, {.008f, -.27f, 0, .036f}, {.002f, -.33f, 0, .045f}, {.005f, -.39f, 0, .058f}, {.010f, -.44f, 0, .070f}}); s.soft = .018f;
    s.bend({-.045f, -.37f, .02f}, {-.075f, -.41f, .03f}, {-.115f, -.49f, .04f}, .024f, .014f); s.bend({-.020f, -.40f, .04f}, {-.045f, -.44f, .07f}, {-.050f, -.53f, .08f}, .022f, .012f); s.bend({.015f, -.40f, .05f}, {.025f, -.45f, .08f}, {.015f, -.54f, .09f}, .022f, .014f); s.bend({.050f, -.38f, .02f}, {.095f, -.42f, .04f}, {.120f, -.50f, .05f}, .026f, .014f); s.bend({.060f, -.37f, .0f}, {.125f, -.41f, .01f}, {.175f, -.485f, .02f}, .022f, .010f);
    // The bank it stands on: bright heads of cumulus in front, dark ones farther off.
    s.soft = .035f; s.fray = .60f; s.puff = .040f; s.puffs = .070f; s.heat = .10f; s.cold = 1.75f;
    balls({{-.215f, -.545f, .06f, .070f, .070f, .07f, 0}, {-.125f, -.545f, .08f, .060f, .055f, .07f, 0}, {-.050f, -.575f, .10f, .060f, .045f, .06f, 0}, {.035f, -.570f, .11f, .050f, .040f, .06f, 0}, {.100f, -.555f, .08f, .040f, .035f, .05f, 0}, {.250f, -.500f, .03f, .060f, .030f, .05f, 0}, {.375f, -.505f, .02f, .055f, .040f, .05f, 0}, {.480f, -.570f, .04f, .050f, .045f, .05f, .3f}, {.445f, -.630f, .06f, .035f, .030f, .04f, 0}});
    s.cold = .20f; s.heat = .05f; s.fray = 1.1f; balls({{.300f, -.590f, .03f, .120f, .050f, .08f, 0}, {.200f, -.630f, .05f, .110f, .040f, .08f, 0}, {.420f, -.660f, .02f, .090f, .045f, .07f, 0}, {.535f, -.630f, .00f, .035f, .050f, .05f, 0}, {-.02f, -.640f, .04f, .200f, .035f, .08f, 0}});
    // ---- What the wind draws out of it ----
    const V cyan{.130f, .68f, 1.02f}, pale{.33f, .88f, 1.10f}, blue{.012f, .24f, .85f}, deep{.004f, .060f, .30f}, rose{.86f, .52f, .58f}, dark{.004f, .010f, .045f};
    Plan::Silk o; const float z = .16f; auto way = [&](std::initializer_list<std::array<float, 2>> all, float at) { std::vector<V> w; for (const auto& a : all) w.push_back({a[0], a[1], at}); return w; };
    // the glow it all stands in
    o = {.055f, .3f, .4f, .4f, .9f, .2f, 0, true}; s.silk(way({{-.50f, .02f}, {-.42f, .24f}, {-.22f, .36f}, {.0f, .44f}, {.14f, .54f}}, -.1f), {.07f, .10f, .10f, .08f}, 40, blue * .8f, cyan * .5f, .30f, o); s.silk(way({{-.50f, .0f}, {-.30f, -.06f}, {-.10f, -.12f}, {-.07f, -.30f}, {-.14f, -.45f}, {-.28f, -.52f}}, -.1f), {.05f, .04f, .04f, .05f}, 30, blue * .8f, blue, .30f, o); s.silk(way({{.36f, -.08f}, {.40f, .0f}, {.42f, .10f}}, -.1f), {.05f}, 8, blue, blue, .20f, o);
    o = {.030f, .6f, .6f, .3f, .8f, .8f, .15f, false}; s.silk(way({{-.46f, .10f}, {-.36f, .24f}, {-.20f, .33f}, {-.02f, .40f}, {.08f, .46f}}, z - .06f), {.03f, .07f, .08f, .06f, .03f}, 46, blue, cyan * .6f, .75f, o);
    // the bright fleece over the roof, streaming from the left end up to the head: bands of cloud, one over the other, their folds running with them
    const V wind{-.45f, .80f, 0}, tide{.003f, .040f, .17f}, foam2 = mix(cyan, pale, .4f);
    s.band(way({{-.40f, .24f}, {-.30f, .315f}, {-.17f, .355f}, {-.05f, .395f}, {.03f, .455f}, {.10f, .495f}, {.19f, .495f}}, z - .05f), {.03f, .055f, .065f, .070f, .060f, .040f, .02f}, {0, .75f, .85f, .92f, 1.02f, 1.10f, .1f}, tide, foam2, wind, .55f, 6.5f, 1.2f, .62f, .55f);
    s.band(way({{-.03f, .37f}, {.05f, .385f}, {.11f, .43f}, {.18f, .44f}, {.23f, .41f}}, z - .04f), {.04f, .050f, .045f, .040f, .02f}, {0, .75f, .75f, .65f, 0}, tide, foam2, wind, .50f, 7.5f, 1.2f, .65f, .62f);
    s.band(way({{.02f, .335f}, {.09f, .345f}, {.15f, .375f}, {.21f, .390f}, {.25f, .385f}}, z - .01f), {.02f, .026f, .024f, .018f, .01f}, {0, .9f, .9f, .8f, 0}, tide, foam2, wind, .35f, 11, 1.1f, .5f, .67f);
    s.band(way({{-.48f, .07f}, {-.455f, .165f}, {-.38f, .235f}, {-.27f, .275f}, {-.13f, .300f}, {.00f, .312f}, {.10f, .300f}, {.17f, .27f}}, z - .03f), {.03f, .050f, .065f, .075f, .080f, .075f, .050f, .02f}, {.1f, .95f, 1.2f, 1.42f, 1.5f, 1.42f, 1.1f, 0}, tide, foam2, wind, .60f, 6, 1.2f, .60f, .41f);
    s.band(way({{-.42f, .16f}, {-.34f, .225f}, {-.22f, .255f}, {-.09f, .262f}, {.04f, .262f}, {.13f, .245f}}, z), {.015f, .034f, .042f, .038f, .030f, .012f}, {0, 1.2f, 1.6f, 1.55f, 1.25f, 0}, V{0, .010f, .04f}, foam2, wind, .25f, 9, 1.6f, .48f, .47f);
    s.band(way({{-.36f, .18f}, {-.25f, .212f}, {-.12f, .218f}, {.02f, .222f}, {.12f, .222f}}, z + .01f), {.012f, .022f, .024f, .020f, .008f}, {0, 1.2f, 1.4f, 1.1f, 0}, V{0, 0, 0}, foam2, wind, .05f, 11, 1.8f, .34f, .73f);
    o = {.0036f, .6f, .90f, .20f, .60f, .60f, .45f, false};
    // rose where both lights meet: over the head, and a ribbon with a loop in it across the front
    s.silk(way({{.16f, .51f}, {.21f, .48f}, {.255f, .44f}, {.285f, .40f}}, z + .01f), {.007f, .011f, .010f, .008f}, 30, rose, rose, .55f, o);
    s.silk(way({{.09f, .305f}, {.12f, .275f}, {.155f, .235f}, {.20f, .220f}, {.255f, .235f}}, z + .03f), {.008f, .011f, .010f, .012f, .008f}, 40, rose, V{.55f, .72f, .95f}, .55f, o); s.silk(way({{.155f, .185f}, {.185f, .158f}, {.225f, .170f}, {.245f, .205f}, {.27f, .215f}}, z + .03f), {.006f, .008f, .012f, .010f}, 30, cyan, rose, .50f, o);
    // the fire on the right: a lumpy ridge outside, a long band inside it
    { const V heat{.95f, .20f, 0}, coal{.030f, .007f, .010f}, blaze{1.05f, .37f, .060f};
      s.band(way({{.225f, .465f}, {.265f, .420f}, {.295f, .360f}, {.345f, .315f}, {.385f, .255f}, {.402f, .195f}, {.390f, .130f}, {.375f, .08f}}, z - .01f), {.020f, .036f, .044f, .048f, .046f, .042f, .034f, .02f}, {.1f, .95f, 1.05f, 1.15f, 1.15f, 1.f, .6f, 0}, coal, blaze, heat, .55f, 11, 1.1f, .9f, .44f);
      s.band(way({{.265f, .36f}, {.285f, .305f}, {.325f, .265f}, {.340f, .215f}, {.335f, .16f}}, z - .02f), {.02f, .036f, .040f, .036f, .02f}, {0, .62f, .60f, .5f, 0}, coal, blaze, heat, .45f, 12, 1.f, 1.f, .58f);
      s.band(way({{.215f, .222f}, {.265f, .185f}, {.292f, .125f}, {.305f, .060f}, {.314f, -.010f}, {.320f, -.075f}, {.290f, -.125f}, {.235f, -.14f}}, z), {.014f, .028f, .034f, .032f, .030f, .030f, .024f, .012f}, {0, 1.35f, 1.8f, 1.75f, 1.6f, 1.35f, .8f, 0}, coal, blaze, heat, .45f, 6, .7f, .30f, .47f);
      s.band(way({{.20f, .17f}, {.235f, .10f}, {.25f, .02f}, {.255f, -.06f}, {.23f, -.12f}}, z - .01f), {.03f, .055f, .060f, .055f, .02f}, {0, .55f, .55f, .5f, 0}, coal * .6f, blaze, heat, .35f, 7, .9f, .4f, .39f); }
    // its bright lower edges, and the light down the trunk
    o = {.0058f, .4f, .50f, .30f, .8f, .7f, .55f, false};
    { const V below{-.2f, -.7f, 0};
      s.band(way({{-.470f, .135f}, {-.500f, .070f}, {-.475f, .010f}, {-.410f, -.025f}, {-.320f, -.034f}, {-.225f, -.028f}, {-.150f, -.036f}}, z), {.012f, .030f, .040f, .044f, .046f, .038f, .014f}, {.2f, 1.f, 1.35f, 1.6f, 1.65f, 1.35f, 0}, tide * .5f, foam2, below, .35f, 9, 1.2f, .42f, .52f);
      s.band(way({{-.17f, -.055f}, {-.115f, -.080f}, {-.070f, -.098f}, {-.040f, -.125f}}, z), {.012f, .030f, .028f, .010f}, {0, 1.5f, 1.4f, .2f}, tide * .5f, foam2, below, .30f, 11, 1.2f, .5f, .59f);
      s.band(way({{-.41f, .02f}, {-.31f, .025f}, {-.21f, .020f}, {-.14f, .010f}}, z - .02f), {.02f, .044f, .040f, .01f}, {0, .9f, .8f, 0}, tide * .3f, foam2, below, .25f, 9, 1.2f, .45f, .64f);
      s.band(way({{-.475f, .115f}, {-.435f, .150f}, {-.39f, .135f}, {-.355f, .085f}, {-.335f, .03f}}, z), {.012f, .022f, .022f, .024f, .012f}, {.2f, .8f, .6f, .45f, 0}, V{0, 0, 0}, foam2, below, .1f, 11, 1.3f, .5f, .71f); }
    s.rim(way({{-.31f, .070f}, {-.25f, .045f}, {-.18f, .035f}, {-.135f, .030f}, {-.09f, .005f}, {-.066f, -.030f}}, z), cyan * .7f, .16f, .0016f, 4);
    const V vein{.40f, .95f, 1.02f}; s.rim(way({{-.072f, -.065f}, {-.050f, -.100f}, {-.036f, -.145f}, {-.030f, -.180f}, {-.042f, -.230f}, {-.030f, -.272f}, {-.042f, -.315f}, {-.066f, -.358f}, {-.064f, -.384f}, {-.090f, -.422f}, {-.122f, -.470f}}, z), vein, .95f, .0019f, 7);
    s.rim(way({{.050f, -.150f}, {.040f, -.205f}, {.050f, -.255f}, {.048f, -.305f}, {.060f, -.360f}, {.082f, -.390f}, {.125f, -.415f}, {.158f, -.450f}}, z), vein * .8f, .55f, .0016f, 6); s.rim(way({{-.075f, -.40f}, {-.095f, -.455f}, {-.14f, -.485f}}, z), vein, .4f, .0020f, 4);
    { const V lamp{-.6f, .6f, 0}, moss{.006f, .036f, .080f}, sheen = cyan * .85f; // its foot: thick roots with folds between them, wrapped in cloud
      for (const auto& r : {std::array<float, 9>{-.022f, -.345f, -.062f, -.405f, -.100f, -.455f, -.150f, -.515f, .85f}, {-.008f, -.365f, -.032f, -.425f, -.050f, -.480f, -.075f, -.545f, .80f}, {.012f, -.375f, .008f, -.430f, -.010f, -.485f, -.015f, -.555f, .62f}, {.028f, -.375f, .040f, -.420f, .048f, -.475f, .040f, -.545f, .55f}, {.046f, -.360f, .075f, -.405f, .105f, -.450f, .135f, -.520f, .50f}})
          s.band(way({{r[0], r[1]}, {r[2], r[3]}, {r[4], r[5]}, {r[6], r[7]}}, z - .02f), {.012f, .022f, .028f, .022f}, {.2f, r[8], r[8] * 1.15f, .1f}, moss, sheen, lamp, .75f, 9, .6f, .4f, .2f + r[8]); }
    const V sun{-.5f, .8f, 0}, plum{.026f, .014f, .075f};
    // soft clouds behind it and beside it
    const V left = sun, up{.2f, .9f, 0}; const float B = -.15f; const V azure{.10f, .55f, 1.15f}, violet{.30f, .16f, .52f}, teal{.24f, .74f, .84f};
    s.band(way({{.06f, -.34f}, {.16f, -.315f}, {.27f, -.335f}, {.38f, -.40f}, {.50f, -.45f}, {.62f, -.49f}, {.72f, -.53f}}, B), {.04f, .100f, .120f, .110f, .095f, .070f, .02f}, {0, .5f, .5f, .45f, .4f, .4f, 0}, plum, violet, up, .85f, 5, .9f, .8f, .21f, true);
    s.band(way({{-.36f, -.47f}, {-.26f, -.42f}, {-.16f, -.40f}, {-.05f, -.41f}, {.04f, -.38f}, {.10f, -.32f}, {.14f, -.35f}}, B), {.02f, .070f, .090f, .080f, .065f, .055f, .02f}, {0, 1.1f, 1.2f, 1.f, 1.f, 1.2f, 0}, deep, azure, left, .75f, 7, .9f, .8f, .27f, true);
    // dark ones in front of them, with blue light on their backs
    s.band(way({{-.86f, -.58f}, {-.70f, -.56f}, {-.55f, -.59f}, {-.40f, -.63f}, {-.25f, -.67f}, {-.08f, -.69f}, {.10f, -.68f}}, 0), {.04f, .100f, .120f, .115f, .100f, .080f, .03f}, {0, .5f, .55f, .8f, .9f, .7f, 0}, dark, azure, up, .95f, 4.5f, .9f, .7f, .33f, true);
    s.band(way({{-.56f, -.525f}, {-.46f, -.535f}, {-.37f, -.565f}, {-.31f, -.61f}, {-.25f, -.66f}, {-.15f, -.685f}}, .02f), {.015f, .040f, .050f, .046f, .040f, .015f}, {0, 1.2f, 1.6f, 1.5f, 1.1f, 0}, deep, azure, up, .45f, 7, 1.2f, .55f, .43f);
    s.band(way({{.12f, -.62f}, {.24f, -.645f}, {.36f, -.655f}, {.48f, -.68f}, {.58f, -.66f}, {.66f, -.61f}}, .08f), {.03f, .090f, .110f, .100f, .080f, .03f}, {0, .45f, .5f, .45f, .4f, 0}, dark, violet, up, .85f, 5, .9f, .8f, .51f);
    s.band(way({{-.12f, -.63f}, {.0f, -.645f}, {.12f, -.635f}, {.22f, -.60f}}, .10f), {.02f, .040f, .040f, .02f}, {0, .7f, .6f, 0}, deep, azure, up, .55f, 7, 1.1f, .6f, .57f);
    s.band(way({{-.80f, -.76f}, {-.60f, -.74f}, {-.40f, -.76f}, {-.18f, -.79f}, {.05f, -.80f}, {.28f, -.78f}, {.5f, -.77f}, {.70f, -.75f}}, .10f), {.04f, .100f, .115f, .110f, .100f, .090f, .075f, .03f}, {0, .42f, .45f, .4f, .4f, .4f, .35f, 0}, dark, violet * .8f, up, .85f, 4.5f, .9f, .7f, .61f);
    s.band(way({{-.62f, -.85f}, {-.40f, -.86f}, {-.15f, -.88f}, {.12f, -.90f}, {.35f, -.90f}}, .10f), {.04f, .085f, .100f, .080f, .03f}, {0, .4f, .4f, .35f, 0}, dark, violet * .7f, up, .75f, 4.5f, 1.f, .7f, .67f);
    // its heads, bright towards the crown's light: domes one before the other, the far ones first
    { const V navy{.006f, .040f, .110f}, plumb{.024f, .022f, .070f}, cream{.62f, .74f, .72f};
      struct Head { float x, y, a, b, light; V dark, lit; };
      const Head head[] = {{-.150f, -.435f, .085f, .055f, .45f, navy, azure}, {-.235f, -.455f, .060f, .040f, .45f, navy, azure}, {.075f, -.335f, .045f, .045f, .50f, navy, azure}, {.115f, -.375f, .040f, .035f, .35f, navy, azure},
          {.210f, -.360f, .110f, .075f, .14f, plumb, violet}, {.300f, -.420f, .110f, .070f, .12f, plumb, violet}, {.440f, -.470f, .100f, .065f, .12f, plumb, violet}, {.590f, -.520f, .080f, .070f, .10f, navy, violet},
          {-.550f, -.600f, .150f, .080f, .18f, plumb * .5f, azure}, {-.420f, -.600f, .120f, .070f, .42f, navy, azure}, {-.340f, -.575f, .080f, .055f, .75f, navy, azure}, {-.300f, -.650f, .110f, .060f, .50f, navy, azure}, {-.650f, -.630f, .100f, .080f, .12f, plumb * .4f, azure},
          {.300f, -.610f, .150f, .095f, .16f, plumb, violet}, {.480f, -.650f, .120f, .085f, .13f, plumb, violet}, {.150f, -.640f, .130f, .070f, .26f, navy, azure}, {-.100f, -.665f, .170f, .055f, .45f, navy, azure},
          {.215f, -.505f, .062f, .044f, .70f, navy, teal}, {.285f, -.500f, .064f, .048f, .70f, navy, teal}, {.400f, -.510f, .058f, .046f, .80f, navy, teal}, {.345f, -.515f, .060f, .048f, .85f, navy, teal}, {.120f, -.550f, .060f, .036f, .50f, navy, teal},
          {-.235f, -.545f, .085f, .072f, 1.0f, navy, teal}, {-.140f, -.525f, .070f, .055f, .90f, navy, teal}, {-.185f, -.580f, .085f, .060f, .92f, navy, teal}, {-.055f, -.565f, .070f, .050f, .80f, navy, teal}, {-.105f, -.595f, .080f, .046f, .75f, navy, teal}, {.025f, -.575f, .070f, .046f, .62f, navy, teal}, {-.010f, -.615f, .085f, .042f, .55f, navy, teal}, {.085f, -.590f, .060f, .040f, .50f, navy, teal},
          {.500f, -.575f, .060f, .055f, .95f, navy, mix(teal, cream, .5f)}, {.455f, -.640f, .042f, .048f, .80f, navy, mix(teal, cream, .3f)}};
      for (const Head& h : head) s.fleece({h.x, h.y, h.y > -.45f || h.light < .2f ? .05f : .15f}, h.a, h.b, h.dark, h.lit * h.light, V{-.55f, .70f, 0}, 1, h.light < .2f ? .82f : .92f, 7, .62f, V{1, 0, 0}, .9f, .23f + .0007f * float(&h - head)); }
    // long rose shreds below
    { const V dusk{.030f, .020f, .070f}, blush{.74f, .44f, .47f};
      const V over{.2f, .9f, 0};
      s.band(way({{-.33f, -.700f}, {-.22f, -.712f}, {-.10f, -.738f}, {.02f, -.775f}, {.12f, -.815f}, {.22f, -.850f}, {.34f, -.870f}}, .17f), {.014f, .040f, .056f, .072f, .068f, .046f, .015f}, {0, .75f, .95f, .85f, .75f, .5f, 0}, dusk, blush, over, .35f, 7.f, 1.1f, .6f, .33f);
      s.band(way({{.16f, -.805f}, {.27f, -.822f}, {.38f, -.812f}, {.50f, -.800f}, {.64f, -.815f}, {.80f, -.835f}}, .17f), {.014f, .036f, .036f, .032f, .028f, .012f}, {0, .8f, .95f, 1.2f, 1.f, 0}, dusk, blush, over, .25f, 7, 1.5f, .5f, .38f);
      s.band(way({{-.24f, -.635f}, {-.17f, -.642f}, {-.10f, -.668f}, {-.03f, -.70f}}, .17f), {.01f, .024f, .024f, .01f}, {0, .6f, .5f, 0}, dusk, blush, over, .30f, 9, 1.1f, .5f, .45f); s.band(way({{-.62f, -.75f}, {-.53f, -.768f}, {-.43f, -.765f}, {-.35f, -.75f}}, .17f), {.01f, .030f, .030f, .01f}, {0, .5f, .4f, 0}, dusk, blush, over, .30f, 7, 1.1f, .5f, .52f); }
    // Leaves of light round the crown (measured), and a few that have flown farther.
    const float leaves[][3] = {{-.32f, .61f, 1.2f}, {-.27f, .600f, 1.1f}, {-.115f, .560f, 1.f}, {-.065f, .575f, .8f}, {-.055f, .535f, 1.8f}, {-.025f, .590f, .9f}, {.080f, .585f, 1.3f}, {.105f, .555f, .7f}, {.160f, .600f, 1.5f}, {.190f, .545f, 1.1f}, {.240f, .495f, 1.4f}, {.260f, .415f, .7f}, {.385f, .468f, 1.1f}, {.435f, .562f, .8f}, {.355f, .378f, .7f}, {.445f, .350f, 1.3f}, {.435f, .345f, .8f}, {.490f, .285f, .7f}, {.550f, .295f, .9f}, {.440f, .218f, .7f}, {.413f, .200f, .9f}, {.372f, .204f, .6f}, {.485f, .180f, .5f}, {.447f, .155f, 1.1f}, {.437f, .125f, 1.2f}, {.530f, .155f, .8f}, {.375f, .090f, .5f}, {.500f, .100f, .5f}, {.400f, .030f, .5f}, {.505f, .040f, .5f}, {.370f, -.038f, .9f}, {.350f, -.078f, .6f}, {.370f, -.092f, .5f}, {-.300f, .535f, .9f}, {-.435f, .468f, 1.f}, {-.395f, .372f, 1.8f}, {-.350f, .398f, .7f}, {-.250f, .345f, .8f}, {-.180f, .410f, .9f}, {-.280f, .380f, .5f}, {-.580f, .362f, 1.f}, {-.520f, .380f, .8f}, {-.350f, .262f, .8f}, {-.415f, .255f, .9f}, {-.545f, .220f, 1.2f}, {-.470f, .200f, .7f}, {-.445f, .110f, 1.2f}, {-.595f, .110f, .7f}, {-.410f, -.005f, .7f}, {-.290f, .030f, .6f}, {-.510f, -.060f, 1.2f}, {-.630f, -.065f, .9f}, {-.040f, .030f, 1.0f}, {.085f, .050f, .6f}, {-.110f, -.180f, .8f}, {.070f, -.222f, .6f}, {.215f, -.245f, .5f}, {.105f, -.355f, .7f}, {.145f, -.405f, .5f}, {-.050f, .360f, .5f}, {.155f, .175f, .4f}, {.545f, .210f, .6f}, {.02f, .63f, .9f}, {-.17f, .64f, .8f}, {.30f, .60f, .7f}, {.52f, .43f, .8f}, {-.66f, .27f, .7f}};
    for (const auto& l : leaves) s.leaf({l[0], l[1], .20f + .45f * s.roll()}, .021f * l[2], .5f + 1.9f * s.roll(), V{.16f, .88f, .90f}, 1.15f);
    for (int i = 0; i < 26; ++i) { const float a = 6.2832f * s.roll(), r = .50f + .30f * s.roll(); s.leaf({-.04f + r * 1.05f * std::cos(a), .24f + r * .85f * std::sin(a), .1f + .6f * s.roll()}, .008f + .010f * s.roll(), .5f + 1.9f * s.roll(), V{.16f, .88f, .86f}, .8f); }
    s.lo = {-.72f, -.74f, -.24f}; s.hi = {.64f, .54f, .24f};
    return s;
}
Plan walker() // somebody with a rucksack on a dark island of his own, looking up at the tree
{   // measured on the recording's second 155.5 (a unit is his height; 0, 0 is at his feet)
    Plan s; s.cx = s.cy = 0; s.unitLong = 1; s.flip = false; s.cool = {.78f, .56f, -.30f}; s.warm = {.30f, -.60f, .74f};
    s.soft = .12f; s.fray = .62f; s.puff = .035f; s.puffs = .22f; s.heat = 0; s.cold = .10f;
    for (const auto& b : {std::array<float, 7>{-1.02f, -.60f, .05f, .55f, .24f, .30f, .06f}, {-.45f, -.42f, .05f, .70f, .27f, .36f, .12f}, {.10f, -.36f, .05f, .80f, .25f, .36f, .10f}, {.75f, -.30f, .05f, .55f, .22f, .30f, .08f}, {1.10f, -.24f, .03f, .28f, .17f, .20f, 0}, {.10f, -.12f, -.02f, .45f, .09f, .24f, .05f}, {-1.30f, -.22f, -.05f, .16f, .08f, .10f, 0}}) s.ball(b[0], b[1], b[2], b[3], b[4], b[5], b[6]);
    // Cap, rolled collar, jacket, rucksack, his hands low before him, boots.
    s.puff = 0; s.fray = .03f; s.soft = .018f; s.cold = .75f; const float k = .0583f;
    Body::Pose p(true, {-.035f, .535f, .0f}, k); p.turn("root", 0, 82, 0); p.spine(-2, 4, 0); p.neck(-12, 0, 0);
    p.leg('R', {-.035f, .055f, .055f}, {.35f, .30f, .10f}); p.leg('L', {.000f, .055f, -.055f}, {.40f, .30f, -.10f}); p.foot('R', {1, -.02f, .15f}, {0, -1, 0}); p.foot('L', {1, -.02f, -.15f}, {0, -1, 0});
    p.arm('R', {.085f, .500f, .085f}, {-.10f, .62f, .30f}); p.arm('L', {.105f, .490f, -.060f}, {-.05f, .62f, -.30f}); p.hand('R', {.4f, -.95f, 0}, {-.6f, 0, .5f}, 30, 0, 20); p.hand('L', {.4f, -.95f, 0}, {-.6f, 0, -.5f}, 30, 0, 20);
    Body::Mesh m = p.mesh(); m.swell([](V r, int) { return r.y > 6.9f ? .05f : r.y > -.6f ? .75f : r.y > -7.4f ? .45f : .40f; }, k); s.body(m);
    auto on = [&](const char* b, float x, float y, float z) { return p.place(b, {x, y, z}); };
    { const V c = on("head", 0, 8.55f, .45f); s.ball(c.x, c.y, c.z, .92f * k, .80f * k, 1.02f * k); s.blade(on("head", 0, 8.45f, 1.2f), on("head", 0, 8.35f, 2.35f), {.1f, 1, 0}, .62f * k, .10f * k, .07f * k); }
    for (int i = 0; i < 12; ++i) { auto at = [&](int j) { const float a = float(j) * .5236f; return on("neck02", std::sin(a) * 1.05f, 6.75f + .16f * std::cos(a), .30f + std::cos(a) * 1.05f); }; s.bone(at(i), at(i + 1), .42f * k, .42f * k); }
    s.soft = .03f; s.cold = .25f; s.ball(-.215f, .660f, .0f, .105f, .105f, .12f, .15f); s.ball(-.225f, .570f, .0f, .115f, .080f, .12f);
    const V sky{.030f, .13f, .62f}, light{.13f, .32f, .95f}, night{.003f, .008f, .045f}, coal{.32f, .075f, .040f}, glow{.52f, .13f, .06f};
    Plan::Silk o; const float z = .33f; auto way = [&](std::initializer_list<std::array<float, 2>> all, float at) { std::vector<V> w; for (const auto& a : all) w.push_back({a[0], a[1], at}); return w; };
    o = {.045f, .3f, .7f, .35f, .85f, .5f, .8f, false}; s.silk(way({{-1.60f, -.60f}, {-1.10f, -.74f}, {-.40f, -.68f}, {.30f, -.58f}, {.90f, -.44f}, {1.25f, -.34f}}, z), {.06f, .14f, .16f, .14f, .10f, .05f}, 130, night, night, .8f, o);
    o = {.016f, .3f, .9f, .25f, .7f, .9f, .4f, false}; s.silk(way({{-1.35f, -.44f}, {-.95f, -.33f}, {-.60f, -.22f}, {-.25f, -.12f}, {.10f, -.05f}, {.45f, -.02f}}, z), {.03f, .06f, .08f, .08f, .07f, .03f}, 110, sky, light * .7f, .55f, o); s.silk(way({{-.10f, -.18f}, {.20f, -.16f}, {.55f, -.10f}, {.90f, -.10f}}, z), {.05f, .06f, .05f, .02f}, 50, sky * .6f, sky, .45f, o); s.silk(way({{-.50f, -.20f}, {-.35f, -.17f}, {-.20f, -.17f}}, z + .02f), {.02f}, 14, light, V{.40f, .32f, .50f}, .5f, o);
    o = {.020f, .3f, .7f, .25f, .7f, .8f, .5f, false}; s.silk(way({{-.68f, -.52f}, {-.40f, -.455f}, {-.05f, -.425f}, {.25f, -.385f}, {.55f, -.285f}, {.80f, -.215f}}, z + .02f), {.010f, .022f, .024f, .026f, .040f, .035f}, 80, coal, glow, .75f, o); s.silk(way({{.62f, -.30f}, {.78f, -.34f}, {.92f, -.36f}, {1.10f, -.30f}, {1.25f, -.26f}}, z + .02f), {.05f, .08f, .08f, .05f, .03f}, 60, coal, glow * .9f, .7f, o);
    o = {.030f, .3f, .7f, .35f, .85f, .5f, .3f, false}; s.silk(way({{-.96f, -.10f}, {-.98f, .06f}, {-.93f, .20f}, {-.83f, .24f}, {-.80f, .18f}}, 0), {.03f, .03f, .04f, .03f}, 30, sky * .5f, sky, .4f, o); s.silk(way({{-1.45f, -.16f}, {-1.25f, -.10f}, {-1.05f, -.18f}}, 0), {.07f}, 24, night, sky * .3f, .6f, o);
    // the tree's light along his front
    const V rim{.20f, .42f, 1.02f}; s.rim(way({{-.17f, .985f}, {-.12f, .998f}, {-.06f, .985f}, {-.035f, .955f}, {-.030f, .90f}}, .06f), rim, .60f, .0045f, 4); s.rim(way({{-.18f, .845f}, {-.12f, .870f}, {-.05f, .865f}, {.0f, .840f}}, .08f), rim, .50f, .0055f, 3); s.rim(way({{.005f, .81f}, {.035f, .72f}, {.065f, .64f}, {.105f, .56f}, {.135f, .50f}, {.125f, .465f}}, .09f), rim, .60f, .0050f, 4); s.rim(way({{.065f, .49f}, {.075f, .38f}, {.070f, .27f}, {.045f, .18f}}, .09f), V{.42f, .50f, .95f}, .55f, .0040f, 3);
    s.lo = {-1.70f, -.92f, -.42f}; s.hi = {1.45f, 1.06f, .42f};
    return s;
}
Body::Mesh sheet(int nu, int nv, const std::function<V(float, float)>& f);
Plan gate() // two milky slabs with a rope of cloud on each, an eagle between them, a raft of clouds coming towards us on which somebody sits and watches
{   // measured on the recording's second 169 (a unit is 1250 of its points), its depths from the way everything moves between 166 and 173
    Plan s; s.cx = s.cy = 0; s.unitLong = 1; s.flip = false; s.burns = 1; s.cool = {-.52f, .66f, -.40f}; s.warm = {-.62f, -.12f, .66f};
    s.look = {6.168f, .5728f, .3972f}; // seen from there it all falls into its place; x, y below are places in that picture, z how much nearer
    const V dark{.004f, .012f, .035f}, coal{.022f, .010f, .026f}, brown{.052f, .026f, .044f}, tan{.36f, .21f, .18f}, pale{.52f, .70f, 1.02f}, sky{.012f, .24f, .92f}, cyan{.04f, .58f, 1.0f}, teal{.030f, .27f, .39f}, white{.80f, .88f, 1.05f}, rose{.62f, .42f, .52f}, fire{.92f, .38f, .10f}, up{-.35f, .85f, 0};
    Plan::Silk o; std::function<float(float, float)> deep = [](float, float) { return 0.f; };
    auto way = [&](std::initializer_list<std::array<float, 2>> all) { std::vector<V> w; for (const auto& a : all) w.push_back(s.on(a[0], a[1], deep(a[0], a[1]))); return w; };
    auto near = [&](float x, float y) { return 1 - deep(x, y) / s.look.x; };
    auto slab = [&](std::array<float, 2> tl, std::array<float, 2> tr, std::array<float, 2> br, std::array<float, 2> bl, float bright) {
        // A pane of milk, thin, with a thicker rim that wavers; the side towards the lamp the thickest.
        auto at = [&](float u, float v) { const float x = mix(mix(tl[0], tr[0], u), mix(bl[0], br[0], u), v), y = mix(mix(tl[1], tr[1], u), mix(bl[1], br[1], u), v); return s.on(x, y, deep(x, y)); };
        s.heat = .25f; s.cold = 1; { const float was = s.soft, was2 = s.fray; s.soft = .010f; s.fray = .10f; s.body(sheet(12, 12, [&](float u, float v) { return at(u, v); }), .0060f); s.part.back().glow = .26f; s.part.back().fray = .10f; s.soft = was; s.fray = was2; }
        auto side = [&](V a, V b, float r1, float r2, float frays) { std::vector<V> w; std::vector<float> th; for (int i = 0; i <= 8; ++i) { const float x = float(i) / 8; w.push_back(mix(a, b, x) + V{.006f * std::sin(x * 21 + a.x * 30), .004f * std::sin(x * 17 + a.y * 40), 0}); th.push_back(mix(r1, r2, x) * (.75f + .5f * s.roll())); } s.rope(w, th, frays, 1.2f); };
        s.heat = .8f; side(at(0, 0), at(0, 1), .0125f, .0155f, .6f); s.heat = .4f; side(at(0, 0), at(1, 0), .0085f, .0060f, .5f); s.heat = .1f; side(at(1, 0), at(1, 1), .0055f, .0060f, .45f); s.heat = 1;
        const int n = 15; for (int i = 0; i < n; ++i) { // milk: seen through, a little brighter towards its sides
            const float t = (float(i) + .5f) / n, x1 = mix(tl[0], tr[0], t), y1 = mix(tl[1], tr[1], t), x0 = mix(bl[0], br[0], t), y0 = mix(bl[1], br[1], t), side = std::abs(t * 2 - 1), b = bright * (.24f + .30f * side * side), w = (tr[0] - tl[0]) / n * 1.15f * near(x1, y1); const V c = mix(V{.012f, .34f, 1.05f}, V{.10f, .50f, 1.10f}, side);
            s.stroke(s.on(x0, y0, deep(x0, y0)), s.on(x1, y1, deep(x1, y1)), {}, w, w, b * .8f, b, c, .55f, .55f, 7);
        }
    };
    auto ring = [&](float x, float y, float rx, float ry, std::initializer_list<std::array<float, 4>> pieces, float thin) { // from, to (degrees), how thick, how dark
        auto at = [&](float g, float off) { const float a = g * .0174533f, r = 1 + off + .030f * std::sin(a * 7 + x * 20) + .018f * std::sin(a * 17 + 2); const float X = x + rx * r * std::cos(a), Y = y + ry * r * std::sin(a); return s.on(X, Y, deep(X, Y) + .02f); };
        const float k = near(x, y);
        { std::vector<V> w; for (int i = 0; i <= 40; ++i) w.push_back(at(float(i) * 9, 0)); o = {.030f * k, .2f, .2f, .3f, .6f, .3f, .10f, false, .6f}; s.silk(w, {.012f * k}, 30, sky, cyan * .7f, .50f, o); s.rim(w, white * .8f, .55f, thin * k, 4); }
        { std::vector<V> w; for (int i = 0; i <= 40; ++i) w.push_back(at(float(i) * 9, .03f)); o = {.007f * k, .2f, .4f, .2f, .5f, .4f, .95f, false, .30f, .4f, 26}; o.shade = .4f; s.silk(w, {.0045f * k}, 34, {.006f, .10f, .17f}, {.010f, .16f, .26f}, .55f, o); }
        { std::vector<V> w; for (int i = 0; i <= 40; ++i) w.push_back(at(float(i) * 9, 0) + V{0, 0, .012f}); s.heat = .15f; s.cold = 1; std::vector<float> th; for (int i = 0; i <= 40; ++i) th.push_back(k * (.0105f + .0045f * std::sin(float(i) * 1.7f) + .003f * std::sin(float(i) * 3.9f))); s.rope(w, th, .55f, 1); s.heat = 1; } // the rope of cloud goes all the way round
        for (const auto& p : pieces) {
            std::vector<V> mid, in, out; const int n = std::max(4, int((p[1] - p[0]) / 7)); std::vector<float> w; for (int i = 0; i <= n; ++i) { const float t = float(i) / float(n), g = mix(p[0], p[1], t), e = std::pow(std::sin(3.1416f * mix(.06f, .94f, t)), .5f), lump = 1 + .22f * std::sin(g * .19f) + .12f * std::sin(g * .47f + 1), off = p[2] / rx * e * lump; mid.push_back(at(g, .02f)); in.push_back(at(g, .02f - off * .95f)); out.push_back(at(g, .02f + off * .95f)); w.push_back(p[2] * e * lump * .62f * k); }
            std::vector<float> fat, lit; for (float q : w) { fat.push_back(q * 2.0f); lit.push_back(.42f); } s.band(mid, fat, lit, V{.002f, .016f, .034f}, mix(V{.010f, .15f, .22f}, V{.006f, .075f, .115f}, p[3]), up, .97f, 8 / k, .60f, .8f, .3f + p[0] * .002f);
            for (float& q : lit) q = .75f; for (float& q : fat) q *= .42f; s.band(mid, fat, lit, V{.003f, .03f, .05f}, V{.020f, .24f, .32f}, up, .5f, 11 / k, .9f, .7f, .55f + p[0] * .002f); // light on its lumps
            s.rim(in, mix(white, cyan, .35f), .50f, .0018f * k, 3); s.rim(out, mix(cyan, white, .25f), .42f, .0018f * k, 5);
        }
    };
    auto cloud = [&](float x, float y, float a, float b, int n, V night, V lit, float bright, float hides, float lift = 0, float grain = 13) { (void)n; const float z = deep(x, y) + lift, k = 1 - z / s.look.x; s.fleece(s.on(x, y, z), a * k * 1.12f, b * k * 1.12f, night, lit * 1.5f, up, bright, hides * .97f, grain * .26f / k, .80f, V{1, -.16f, 0}, .9f, .35f + .18f * x); };
    auto ridge = [&](std::initializer_list<std::array<float, 2>> all, float high, int n, V lit, float bright = 1, float lift = .03f) { // a crest of small torn heads, lit from above
        (void)n; std::vector<V> v; for (const auto& q : all) v.push_back(s.on(q[0], q[1], deep(q[0], q[1]) + lift)); const auto& m = *all.begin(); const float k = near(m[0], m[1]); s.band(v, {high * .7f * k, high * 1.45f * k, high * 1.45f * k, high * .6f * k}, {.05f, 1.05f * bright, 1.05f * bright, .05f}, coal, lit * 1.15f, up, .40f, 6 / k, .95f, .8f, .21f + high * 11);
    };
    auto shred = [&](std::initializer_list<std::array<float, 2>> all, float w, int n, V a, V b, float bright, float lift = .05f) { (void)n; std::vector<V> v; for (const auto& q : all) v.push_back(s.on(q[0], q[1], deep(q[0], q[1]) + lift)); const auto& m = *all.begin(); const float k = near(m[0], m[1]); s.band(v, {w * .8f * k, w * 1.8f * k, w * 1.8f * k, w * .7f * k}, {.05f, 1.15f * bright, 1.15f * bright, .05f}, a * .12f, b, up, .30f, 4.6f / k, .95f, .8f, .47f + w * 13); };

    // The slab on the right, a sixth farther off and turned away.
    deep = [](float x, float) { return -1.10f - 2.35f * (x - .18f); };
    o = {.030f, .3f, .4f, .4f, .9f, .4f, 0, false, .5f}; s.silk(way({{.18f, .33f}, {.17f, .20f}, {.16f, .05f}, {.16f, -.06f}}), {.035f}, 24, sky, cyan * .7f, .45f, o);
    slab({.183f, .338f}, {.402f, .292f}, {.385f, -.090f}, {.163f, -.045f}, 1.f);
    o = {.010f, .3f, .7f, .15f, .45f, .5f, .35f, false, .5f, .4f, 20}; s.silk(way({{.205f, .350f}, {.180f, .335f}, {.186f, .285f}, {.172f, .220f}, {.180f, .165f}, {.164f, .130f}, {.174f, .065f}, {.162f, .010f}, {.163f, -.030f}}), {.012f, .009f, .008f, .009f, .012f, .014f, .009f, .010f}, 60, mix(white, rose, .4f), mix(pale, white, .4f), 2.0f, o);
    s.silk(way({{.163f, .015f}, {.165f, -.030f}, {.180f, -.055f}}), {.007f, .010f, .006f}, 16, rose, fire, .70f, o); s.silk(way({{.180f, .335f}, {.205f, .352f}, {.235f, .345f}}), {.008f, .011f, .005f}, 18, white, teal, .75f, o);
    s.rim(way({{.225f, .345f}, {.265f, .325f}, {.320f, .310f}, {.405f, .292f}}), mix(cyan, white, .3f), .62f, .0026f, 6); s.rim(way({{.404f, .290f}, {.398f, .20f}, {.402f, .11f}, {.390f, .01f}, {.383f, -.085f}}), cyan * .8f, .38f, .0028f, 7);
    ring(.285f, .110f, .092f, .088f, {{-8, 116, .0185f, 1.f}, {146, 216, .0165f, .5f}, {220, 270, .0155f, .8f}, {274, 347, .0165f, .7f}}, .0024f);

    // The eagle, seen from behind: its head turned to the left; the left wing raised, the right one spread; below it hangs down in shreds.
    deep = [](float x, float) { return -.60f - .42f * (x + .1f); }; const float ek = 1.1f;
    auto edge = [&](const std::vector<std::array<float, 2>>& line, float t) { t *= float(line.size() - 1); const size_t i = std::min(line.size() - 2, size_t(t)); t -= float(i); return std::array<float, 2>{mix(line[i][0], line[i + 1][0], t), mix(line[i][1], line[i + 1][1], t)}; };
    auto wing = [&](const std::vector<std::array<float, 2>>& lead, const std::vector<std::array<float, 2>>& tail, V root, V mid, V tip, int n) {
        for (int i = 0; i < n; ++i) {
            const float t = (float(i) + s.roll()) / float(n), long1 = .62f + .45f * s.roll(); const auto a = edge(lead, t), b0 = edge(tail, t); const float bx = mix(a[0], b0[0], long1), by = mix(a[1], b0[1], long1) - .010f * s.roll(); const V c = (t < .5f ? mix(root, mid, t * 2) : mix(mid, tip, t * 2 - 1)) * (.55f + .75f * s.roll());
            s.stroke(s.on(a[0], a[1], deep(a[0], a[1])), s.on(bx, by, deep(bx, by)), {.012f * (s.roll() - .5f), .008f * s.roll(), 0}, .0130f * ek, .0055f * ek, .8f, .22f, c, mix(.95f, .45f, t), .70f, 20);
        }
    };
    s.band(way({{-.110f, .425f}, {-.165f, .420f}, {-.225f, .428f}, {-.275f, .458f}, {-.310f, .510f}}), {.030f, .036f, .046f, .044f, .022f}, {.40f, .50f, .95f, 1.25f, 1.2f}, V{.010f, .040f, .085f}, V{.56f, .40f, .42f}, up, .80f, 9, .85f, .8f, .23f);
    s.band(way({{-.090f, .415f}, {-.030f, .398f}, {.030f, .402f}, {.080f, .425f}, {.115f, .452f}}), {.032f, .034f, .036f, .032f, .016f}, {.40f, .62f, .95f, 1.35f, 1.3f}, V{.004f, .040f, .085f}, V{.03f, .60f, 1.0f}, up, .80f, 9, .85f, .8f, .61f);
    s.band(way({{-.150f, .385f}, {-.165f, .335f}, {-.150f, .285f}, {-.128f, .240f}}), {.022f, .022f, .016f, .006f}, {.4f, .75f, .8f, .3f}, V{.008f, .030f, .065f}, V{.30f, .22f, .30f}, up, .55f, 10, 1.f, .8f, .37f); s.band(way({{-.075f, .390f}, {-.070f, .345f}, {-.085f, .300f}}), {.024f, .020f, .008f}, {.5f, .8f, .3f}, dark, sky * .8f, up, .45f, 10, 1.f, .8f, .83f);
    wing({{-.10f, .455f}, {-.155f, .455f}, {-.215f, .465f}, {-.265f, .490f}, {-.300f, .530f}}, {{-.13f, .33f}, {-.17f, .35f}, {-.235f, .385f}, {-.290f, .430f}, {-.325f, .505f}}, {.012f, .035f, .075f}, {.13f, .085f, .13f}, {.42f, .27f, .33f}, 46);
    wing({{-.09f, .445f}, {-.05f, .430f}, {.00f, .428f}, {.06f, .438f}, {.110f, .462f}}, {{-.09f, .33f}, {-.03f, .355f}, {.02f, .355f}, {.07f, .385f}, {.120f, .425f}}, {.004f, .05f, .13f}, {.008f, .20f, .52f}, {.03f, .62f, 1.02f}, 50);
    s.band(way({{-.112f, .480f}, {-.110f, .430f}, {-.105f, .370f}, {-.112f, .305f}, {-.114f, .245f}}), {.015f, .032f, .036f, .024f, .008f}, {.38f, .46f, .50f, .46f, .3f}, V{.003f, .020f, .045f}, V{.010f, .15f, .30f}, up, .95f, 9, .8f, .8f, .11f); s.band(way({{-.124f, .488f}, {-.127f, .462f}, {-.122f, .432f}}), {.010f, .014f, .008f}, {.6f, 1.5f, .5f}, V{.10f, .04f, .02f}, V{1.0f, .56f, .20f}, up, .8f, 10, .6f, .8f, .51f); s.band(way({{-.106f, .497f}, {-.095f, .470f}, {-.080f, .435f}, {-.076f, .400f}}), {.007f, .010f, .010f, .006f}, {.5f, 1.2f, 1.1f, .3f}, dark, V{.16f, .78f, 1.02f}, up, .5f, 10, .6f, .8f, .71f);
    o.fine = .005f; o.hides = .3f; s.silk(way({{-.140f, .36f}, {-.148f, .31f}, {-.140f, .265f}, {-.125f, .235f}}), {.012f, .012f, .006f}, 26, {.20f, .13f, .17f}, {.42f, .30f, .34f}, .55f, o); s.silk(way({{-.10f, .36f}, {-.095f, .30f}, {-.105f, .24f}}), {.014f, .010f, .004f}, 22, sky * .6f, cyan * .8f, .5f, o); s.silk(way({{-.062f, .39f}, {-.055f, .35f}, {-.052f, .32f}}), {.010f, .008f}, 12, brown, tan * .6f, .45f, o);
    s.silk(way({{-.120f, .492f}, {-.124f, .465f}, {-.120f, .435f}}), {.005f, .008f, .005f}, 24, tan, {.98f, .52f, .16f}, 1.f, o); s.silk(way({{-.112f, .498f}, {-.100f, .490f}, {-.094f, .465f}, {-.078f, .435f}, {-.080f, .41f}}), {.004f, .005f, .004f}, 20, cyan, white, .6f, o);
    s.rim(way({{-.13f, .452f}, {-.17f, .457f}, {-.215f, .467f}, {-.262f, .492f}, {-.298f, .532f}, {-.318f, .520f}}), {.95f, .68f, .62f}, .62f, .0020f, 5); s.rim(way({{-.075f, .440f}, {-.04f, .428f}, {.01f, .430f}, {.06f, .440f}, {.110f, .463f}}), {.30f, .90f, 1.05f}, .75f, .0022f, 6);

    // The slab on the left.
    deep = [](float, float) { return 0.f; };
    o = {.034f, .3f, .4f, .4f, .9f, .4f, 0, false, .5f}; s.silk(way({{-.69f, .45f}, {-.70f, .30f}, {-.69f, .15f}, {-.72f, .00f}}), {.035f, .03f, .04f, .05f}, 34, sky, cyan * .7f, .55f, o); s.silk(way({{-.37f, .44f}, {-.375f, .28f}, {-.36f, .10f}}), {.02f}, 14, sky, sky, .40f, o);
    slab({-.680f, .452f}, {-.396f, .444f}, {-.388f, .060f}, {-.668f, .030f}, 1.1f);
    o = {.012f, .3f, .7f, .15f, .45f, .5f, .35f, false, .5f, .4f, 18}; s.silk(way({{-.650f, .468f}, {-.680f, .445f}, {-.676f, .380f}, {-.686f, .315f}, {-.664f, .250f}, {-.674f, .180f}, {-.660f, .110f}, {-.664f, .035f}}), {.012f, .012f, .010f, .010f, .013f, .012f, .012f, .010f}, 76, white, mix(pale, white, .4f), 2.2f, o);
    s.silk(way({{-.690f, .44f}, {-.655f, .468f}, {-.620f, .458f}}), {.010f, .012f, .006f}, 18, white, rose, .8f, o); s.rim(way({{-.630f, .462f}, {-.580f, .448f}, {-.520f, .444f}, {-.450f, .450f}, {-.396f, .444f}}), mix(pale, rose, .3f), .55f, .0024f, 6); s.rim(way({{-.395f, .446f}, {-.390f, .36f}, {-.402f, .27f}, {-.394f, .18f}, {-.386f, .08f}}), cyan * .8f, .42f, .0030f, 7);
    ring(-.533f, .213f, .112f, .102f, {{-6, 126, .0240f, 1.f}, {165, 226, .0225f, .8f}, {230, 300, .0190f, .7f}, {302, 350, .0205f, .7f}}, .0030f);

    // The raft. The left slab stands on its back edge; it runs towards us and to the right, where it lies lower.
    deep = [](float x, float y) { const float a = std::clamp((.02f - y) / (.145f - y / 6.168f), -.1f, 2.7f), b = std::clamp(-1.2f + (-.09f - y) * 14.8f, -1.3f, 2.7f); return mix(a, b, ss(-.05f, .22f, x)); };
    { const float under[][4] = {{-.45f, -.02f, .22f, .07f}, {-.10f, -.05f, .26f, .07f}, {.12f, -.10f, .22f, .08f}, {-.25f, -.14f, .22f, .08f}, {.05f, -.20f, .30f, .10f}, {.38f, -.20f, .26f, .09f}, {-.05f, -.31f, .28f, .09f}, {.28f, -.32f, .34f, .10f}, {.56f, -.34f, .20f, .08f}, {.05f, -.42f, .28f, .08f}, {.38f, -.45f, .34f, .09f}};
      for (const auto& u : under) { const float z = deep(u[0], u[1]) - .1f, k = 1 - z / s.look.x; s.smoke(s.on(u[0], u[1], z), u[2] * k, u[3] * k, 6, coal, brown * .7f, up, 1, .97f, false, 9 / k, .5f); } }
    shred({{-.70f, .06f}, {-.73f, .035f}, {-.705f, -.02f}, {-.695f, -.07f}}, .022f, 60, sky, cyan, .75f); shred({{-.75f, .02f}, {-.70f, .05f}, {-.62f, .06f}}, .014f, 30, cyan, white, .5f);
    cloud(-.420f, .085f, .060f, .040f, 7, {.05f, .16f, .45f}, pale * .85f, .95f, .8f, .02f); shred({{-.375f, .09f}, {-.345f, .055f}, {-.31f, .03f}}, .020f, 30, sky * .7f, cyan * .7f, .55f);
    cloud(-.62f, .010f, .120f, .050f, 9, coal, brown * 1.1f, 1.f, .95f); cloud(-.47f, .030f, .130f, .050f, 9, coal, brown * 1.3f, 1.f, .95f); cloud(-.34f, .000f, .110f, .045f, 8, coal, brown * 1.2f, 1.f, .95f); cloud(-.17f, .005f, .130f, .040f, 9, coal, brown, .95f, .9f); cloud(-.02f, -.005f, .130f, .040f, 9, coal, brown * 1.1f, .95f, .9f); cloud(.10f, -.030f, .100f, .045f, 8, coal, brown, .95f, .9f); cloud(.25f, -.085f, .110f, .040f, 8, dark, brown, .95f, .9f); cloud(.40f, -.120f, .110f, .040f, 8, coal, brown * 1.4f, .95f, .9f);
    shred({{-.12f, .02f}, {-.03f, .015f}, {.06f, .000f}, {.13f, -.010f}}, .010f, 40, brown * 2, tan * .7f, .45f); shred({{-.38f, .00f}, {-.30f, .005f}, {-.24f, -.01f}}, .008f, 26, tan * .7f, tan, .55f); shred({{-.20f, .01f}, {-.17f, -.01f}, {-.13f, -.02f}}, .012f, 26, sky * .8f, teal, .55f); shred({{-.20f, -.02f}, {-.155f, -.04f}, {-.12f, -.055f}}, .016f, 30, tan * .6f, tan, .50f);
    cloud(-.52f, -.060f, .120f, .060f, 9, coal, brown * .8f, 1.f, .95f); cloud(-.24f, -.080f, .160f, .065f, 11, coal, brown * .7f, 1.f, .95f); cloud(-.05f, -.090f, .150f, .065f, 10, coal, brown * .8f, 1.f, .95f); cloud(.12f, -.100f, .130f, .060f, 9, coal, brown, 1.f, .95f); cloud(.52f, -.180f, .120f, .045f, 8, coal, brown * 1.2f, .95f, .9f);
    shred({{.20f, -.085f}, {.25f, -.085f}, {.30f, -.105f}, {.36f, -.12f}}, .010f, 40, sky, teal, .70f); shred({{.18f, -.10f}, {.24f, -.115f}, {.28f, -.135f}}, .012f, 26, sky * .6f, cyan * .7f, .5f); shred({{.30f, -.105f}, {.37f, -.100f}, {.44f, -.125f}, {.50f, -.165f}}, .014f, 50, brown * 2, tan, .55f); shred({{.42f, -.165f}, {.48f, -.180f}, {.54f, -.200f}}, .018f, 40, sky * .7f, teal, .60f);
    ridge({{.19f, -.09f}, {.25f, -.09f}, {.31f, -.11f}}, .014f, 12, teal); ridge({{.31f, -.105f}, {.38f, -.108f}, {.45f, -.135f}, {.51f, -.170f}}, .020f, 18, tan * .9f); ridge({{-.20f, -.03f}, {-.155f, -.045f}, {-.12f, -.065f}}, .018f, 9, tan); ridge({{-.72f, .045f}, {-.70f, .02f}, {-.705f, -.03f}}, .022f, 9, cyan, .8f); ridge({{.44f, -.18f}, {.50f, -.19f}, {.55f, -.21f}}, .016f, 10, teal * .8f);
    // a head like a cauliflower, lit by fire
    { const V glow{.62f, .30f, .17f}; const float at[][3] = {{-.465f, -.035f, .036f}, {-.425f, -.020f, .040f}, {-.375f, -.020f, .042f}, {-.340f, -.035f, .036f}, {-.480f, -.075f, .034f}, {-.440f, -.075f, .040f}, {-.395f, -.065f, .044f}, {-.350f, -.075f, .036f}, {-.470f, -.105f, .026f}, {-.430f, -.105f, .028f}, {-.390f, -.105f, .028f}, {-.31f, -.03f, .026f}};
      for (const auto& c : at) for (int j = 0; j < 2; ++j) { const float x = c[0] + (j ? .030f * (s.roll() - .5f) : 0), y = c[1] + (j ? .020f + .012f * s.roll() : 0) * (j ? 1.f : 0.f), z = 1.02f + .02f * s.roll(), k = 1 - z / s.look.x, r = c[2] * k * (j ? .55f : 1.05f); s.fleece(s.on(x, y, z), r * 1.1f, r, V{.040f, .018f, .026f}, mix(glow, tan * 1.5f, .45f + .4f * s.roll()) * (.65f + .45f * s.roll()), {-.35f, .85f, 0}, 1.f, .95f, 13 / k, .55f, V{1, 0, 0}, .9f, .3f + 1.7f * c[0]); } }
    cloud(-.40f, -.150f, .150f, .050f, 10, coal, brown * .5f, 1.f, .95f); shred({{-.55f, -.155f}, {-.525f, -.135f}, {-.48f, -.130f}, {-.45f, -.135f}}, .018f, 50, sky, cyan, .80f);
    // the great dark middle and what the light picks out on it
    cloud(-.18f, -.170f, .160f, .075f, 12, coal, brown * .55f, 1.f, .95f); cloud(.03f, -.180f, .170f, .075f, 12, coal, brown * .7f, 1.f, .95f); cloud(.25f, -.200f, .160f, .065f, 11, coal, brown * .8f, 1.f, .95f); cloud(.46f, -.240f, .150f, .060f, 10, coal, brown * 1.2f, 1.f, .95f); cloud(.62f, -.290f, .120f, .050f, 9, coal, brown, .95f, .9f);
    shred({{-.065f, -.11f}, {-.045f, -.15f}, {-.035f, -.20f}, {.00f, -.25f}}, .018f, 46, brown * 1.6f, tan * .8f, .42f); shred({{-.26f, -.17f}, {-.235f, -.18f}, {-.21f, -.17f}}, .010f, 24, sky * .7f, teal, .55f); shred({{-.20f, -.13f}, {-.17f, -.16f}, {-.16f, -.21f}, {-.13f, -.27f}}, .022f, 60, dark * 3, teal * .7f, .50f); shred({{-.12f, -.13f}, {-.12f, -.16f}, {-.10f, -.18f}}, .016f, 26, dark * 3, teal * .6f, .4f);
    shred({{.055f, -.145f}, {.085f, -.175f}, {.140f, -.175f}, {.200f, -.165f}, {.27f, -.190f}}, .018f, 90, tan, {.95f, .78f, .70f}, .75f); shred({{.12f, -.150f}, {.20f, -.155f}, {.28f, -.170f}}, .012f, 40, brown * 2, tan, .55f); shred({{.20f, -.20f}, {.26f, -.22f}, {.31f, -.235f}}, .016f, 30, sky * .5f, sky, .45f);
    shred({{.40f, -.165f}, {.415f, -.215f}, {.46f, -.225f}, {.53f, -.245f}, {.60f, -.265f}, {.68f, -.305f}}, .020f, 90, brown * 2, tan * .9f, .60f); shred({{.66f, -.31f}, {.70f, -.30f}, {.73f, -.315f}}, .010f, 24, tan * .7f, tan, .5f); shred({{.45f, -.19f}, {.52f, -.20f}, {.56f, -.225f}}, .014f, 40, sky * .7f, teal * .9f, .60f);
    ridge({{.055f, -.155f}, {.10f, -.178f}, {.17f, -.172f}, {.27f, -.195f}}, .024f, 22, tan * 1.25f); ridge({{.40f, -.175f}, {.43f, -.215f}, {.50f, -.235f}, {.60f, -.270f}, {.69f, -.310f}}, .026f, 26, tan * .85f); ridge({{-.06f, -.125f}, {-.045f, -.165f}, {-.02f, -.21f}}, .022f, 10, tan * .5f); ridge({{-.21f, -.14f}, {-.17f, -.18f}, {-.15f, -.24f}}, .022f, 12, teal * .55f); ridge({{-.55f, -.150f}, {-.51f, -.138f}, {-.45f, -.142f}}, .018f, 12, cyan * .9f);
    cloud(-.17f, -.275f, .150f, .065f, 11, coal, brown * .4f, 1.f, .95f); cloud(.02f, -.310f, .160f, .055f, 11, dark, V{.004f, .035f, .075f}, 1.f, .95f); cloud(.20f, -.300f, .170f, .065f, 11, coal, V{.010f, .025f, .070f}, 1.f, .95f); cloud(.42f, -.330f, .170f, .065f, 11, coal, brown * .7f, 1.f, .95f); cloud(.60f, -.360f, .140f, .055f, 9, coal, brown * .7f, 1.f, .95f);
    shred({{-.255f, -.275f}, {-.20f, -.285f}, {-.15f, -.295f}, {-.11f, -.31f}}, .016f, 50, dark * 3, teal * .8f, .60f); shred({{-.09f, -.29f}, {-.04f, -.278f}, {.02f, -.275f}, {.06f, -.290f}, {.09f, -.31f}}, .014f, 80, sky * .6f, teal, .80f); shred({{-.08f, -.32f}, {-.05f, -.345f}, {-.02f, -.375f}}, .020f, 40, dark * 3, teal * .7f, .50f); shred({{.43f, -.27f}, {.52f, -.30f}, {.62f, -.33f}}, .020f, 50, brown, tan * .6f, .45f); shred({{.60f, -.31f}, {.66f, -.34f}, {.70f, -.37f}}, .018f, 36, sky * .5f, teal * .7f, .50f);
    ridge({{-.09f, -.300f}, {-.03f, -.285f}, {.03f, -.285f}, {.09f, -.310f}}, .022f, 18, teal); ridge({{-.25f, -.285f}, {-.19f, -.295f}, {-.12f, -.315f}}, .018f, 12, teal * .8f); ridge({{.50f, -.30f}, {.60f, -.33f}, {.68f, -.36f}}, .022f, 12, tan * .45f); ridge({{.62f, -.33f}, {.68f, -.36f}}, .02f, 6, teal * .6f);
    cloud(-.10f, -.390f, .160f, .055f, 11, coal, V{.006f, .020f, .050f}, .95f, .9f); cloud(.10f, -.410f, .180f, .060f, 11, dark, V{.004f, .022f, .060f}, .95f, .9f); cloud(.32f, -.420f, .180f, .060f, 11, dark, V{.004f, .022f, .062f}, .95f, .9f); cloud(.55f, -.440f, .170f, .060f, 11, dark, V{.004f, .026f, .058f}, .95f, .9f); cloud(.05f, -.49f, .20f, .05f, 9, dark, brown * .35f, .8f, .8f); cloud(.35f, -.50f, .22f, .05f, 9, dark, dark * 3, .8f, .8f); cloud(.60f, -.52f, .16f, .05f, 8, dark, V{.003f, .018f, .045f}, .8f, .8f);
    shred({{-.09f, -.375f}, {-.04f, -.400f}, {.02f, -.415f}}, .020f, 50, dark * 3, teal * .8f, .50f); shred({{.05f, -.405f}, {.12f, -.400f}, {.20f, -.415f}}, .014f, 46, sky * .5f, teal * .8f, .50f); shred({{.38f, -.365f}, {.45f, -.385f}, {.52f, -.405f}, {.60f, -.425f}}, .022f, 70, sky * .5f, teal, .65f); shred({{.42f, -.42f}, {.50f, -.455f}, {.58f, -.50f}}, .024f, 60, dark * 3, teal * .8f, .50f); shred({{.25f, -.36f}, {.32f, -.375f}, {.38f, -.40f}}, .02f, 40, dark * 3, sky * .8f, .5f);

    ridge({{-.08f, -.345f}, {-.045f, -.375f}, {.00f, -.405f}}, .024f, 12, teal * .6f); ridge({{.05f, -.410f}, {.13f, -.405f}, {.21f, -.425f}}, .018f, 12, teal * .7f); ridge({{.38f, -.375f}, {.46f, -.395f}, {.54f, -.415f}, {.61f, -.435f}}, .024f, 20, teal * .9f); ridge({{.44f, -.435f}, {.52f, -.470f}, {.58f, -.51f}}, .024f, 12, teal * .6f);
    s.behind = s.wisp; s.wisp.clear(); s.lo = {-.02f, -.02f, -.02f}; s.hi = {.02f, .02f, .02f}; // nothing solid here
    return s;
}

Plan sitter() // who sits on the raft before the gate, legs crossed, back to us: a smooth figure, dark within, its outline drawn twice
{   // measured on the recording's second 169 (0, 0 is where he sits; he is as high as 1)
    Plan s; s.cx = s.cy = 0; s.unitLong = 1; s.flip = false; s.cool = {-.55f, .70f, .20f}; s.warm = {-.40f, -.50f, .70f};
    s.puff = 0; s.fray = .02f; s.heat = .35f; s.cold = 1.f; s.soft = .055f;
    s.ball(.05f, .655f, .02f, .105f, .130f, .125f); s.bone({.06f, .56f, 0}, {.06f, .40f, 0}, .062f, .105f); s.bone({-.04f, .34f, 0}, {.17f, .33f, 0}, .115f, .100f); // head, neck, shoulders
    s.ball(.040f, .150f, 0, .235f, .270f, .20f, .10f); s.ball(.080f, -.120f, 0, .210f, .170f, .22f); s.bone({-.14f, .18f, .06f}, {-.30f, -.02f, .14f}, .105f, .095f); // back, hips, the left arm down to the knee
    s.bone({-.06f, -.16f, .08f}, {-.42f, -.060f, .12f}, .150f, .120f); s.bone({.22f, .22f, .04f}, {.24f, -.10f, .10f}, .080f, .070f);
    auto way = [&](std::initializer_list<std::array<float, 2>> all) { std::vector<V> w; for (const auto& a : all) w.push_back({(a[0] - .352f) * 5.9f, (a[1] + .250f) * 5.9f, .0f}); return w; }; const V line{.30f, .80f, .84f};
    s.rim(way({{.250f, -.290f}, {.246f, -.272f}, {.256f, -.250f}, {.272f, -.243f}, {.290f, -.243f}, {.305f, -.225f}, {.318f, -.197f}, {.342f, -.180f}, {.334f, -.156f}, {.340f, -.136f}, {.355f, -.128f}, {.371f, -.135f}, {.377f, -.155f}, {.367f, -.180f}, {.386f, -.195f}, {.395f, -.215f}, {.392f, -.245f}, {.385f, -.280f}, {.390f, -.310f}}), line, .42f, .010f, 5);
    s.rim(way({{.258f, -.288f}, {.262f, -.264f}, {.280f, -.250f}, {.300f, -.246f}, {.316f, -.222f}, {.330f, -.196f}, {.350f, -.183f}, {.343f, -.160f}, {.347f, -.140f}}), line, .26f, .008f, 5); s.rim(way({{.364f, -.136f}, {.369f, -.156f}, {.360f, -.182f}, {.378f, -.200f}, {.385f, -.222f}, {.383f, -.25f}, {.375f, -.28f}}), line, .24f, .008f, 5);
    s.lo = {-.72f, -.42f, -.45f}; s.hi = {.48f, .95f, .45f};
    return s;
}

struct Lock { V a, over, b; float r0, r1; };
Body::Mesh sheet(int nu, int nv, const std::function<V(float, float)>& f);
Plan angel() // she sits in the air and looks down: one knee high before her, an arm laid over it, the other leg hanging; one wing like a hand of clay, the other dark smoke
{   // measured on the recording's second 186 (0, 0 is in the middle of her breast; a unit is 1749 of its points)
    Plan s; s.cx = s.cy = 0; s.unitLong = 1; s.flip = false; s.cool = {-.80f, .50f, .30f}; s.warm = {.80f, .30f, .10f}; s.look = {3.72f, .39f, .348f};
    auto ball = [&](float x, float y, float z, float a, float b, float c, float turn = 0) { s.ball(x, y, z, a, b, c, turn); };
    // A grown figure of stone in a long robe, sitting: head and arms after the resting body of Body.h, all the rest is cloth. One knee is high before it with an arm laid over it.
    { const float k = .0605f; auto seen = [&](Body::Mesh m) { for (V& v : m.at) v = s.on(v.x, v.y, v.z); return m; };
      auto sit = [](Body::Pose& q) { q.turn("root", 4, -40, 0); q.spine(18, -10, -4); q.neck(6, 40, -4); }; const Body grown = Body::longer(true, 1, 1.28f); Body::Pose first(grown, {0, 0, 0}, k); sit(first); const V skull{-.006f, .166f, .015f};
      Body::Pose p(grown, skull - first.place("head", {0, 8.35f, .55f}), k); sit(p);
      const float aside = .078f; p.arm('R', {-.176f + aside, -.085f, .030f}, {-.160f + aside, .000f, -.030f}); p.arm('L', {-.235f + aside, .040f, .125f}, {.004f + aside, .034f, .105f}); p.hand('L', {-1, -.10f, -.10f}, {0, -1, .1f}, 8); p.hand('R', {-.8f, -.5f, .2f}, {.2f, -.6f, -1}, 20);
      Body::Mesh head = p.mesh(), hands = head, trunk = p.mesh(true); const float chin = 6.9f;
      trunk.keep([&](V r, int) { return r.y < chin && (r.y > 4.6f || std::abs(r.x) > 2.2f) && r.y > 1.5f; }); trunk.close(); auto shift = [&](Body::Mesh& m) { for (size_t i = 0; i < m.at.size(); ++i) { const float w = ss(7.0f, 5.7f, m.rest[i].y); m.at[i].x -= aside * w; m.at[i].y -= .074f * w; } }; // it sits aslant under its head
      trunk.swell([](V r, int) { return .20f * ss(6.5f, 5.9f, r.y) * ss(3.0f, 2.2f, std::abs(r.x)) * (1 + .55f * std::sin(r.x * 5.5f + r.y * 2.2f)); }, k); shift(trunk); // its robe
      head.keep([&](V r, int) { return r.y > chin - .4f && std::abs(r.x) < 1.5f; }); head.close(); hands.keep([](V r, int) { return std::abs(r.x) > 4.5f; }); hands.close(); shift(hands);
      s.soft = .010f; s.fray = 0; s.cold = 1; s.heat = .05f; s.body(seen(trunk), .003f); s.heat = .10f; s.body(seen(hands), .003f); s.soft = .006f; s.cold = .20f; s.heat = .05f; s.body(seen(head), .002f);
      // Hair after the skull: parted over the brow, full at the sides, a lock before the ear.
      s.soft = .014f; s.cold = 1; s.heat = .95f; auto on = [&](float x, float y, float z) { return s.on(x, y, z); }; { const V a = on(-.008f, .194f, -.014f), b = on(-.052f, .172f, -.006f), c = on(.044f, .178f, -.010f); s.ball(a.x, a.y, a.z, .084f, .060f, .080f); s.ball(b.x, b.y, b.z, .044f, .052f, .066f, .15f); s.ball(c.x, c.y, c.z, .038f, .044f, .064f, -.2f); }
      s.soft = .007f; for (int i = 0; i < 4; ++i) { const float q = float(i) / 3; s.bend(on(-.015f, mix(.199f, .226f, q), mix(.076f, .062f, q)), on(mix(-.044f, -.056f, q), mix(.190f, .222f, q), mix(.078f, .060f, q)), on(mix(-.070f, -.094f, q), mix(.154f, .176f, q), mix(.052f, .030f, q)), .0055f, .0090f); s.bend(on(-.011f, mix(.199f, .226f, q), mix(.076f, .062f, q)), on(mix(.034f, .042f, q), mix(.198f, .226f, q), mix(.078f, .060f, q)), on(mix(.066f, .080f, q), mix(.166f, .184f, q), mix(.050f, .030f, q)), .0055f, .0085f); }
      s.soft = .008f; s.bend(s.on(-.080f, .165f, .030f), s.on(-.088f, .120f, .034f), s.on(-.066f, .072f, .030f), .015f, .005f); s.bend(s.on(-.072f, .160f, .040f), s.on(-.078f, .128f, .044f), s.on(-.064f, .098f, .036f), .009f, .004f); s.bend(s.on(.004f, .200f, .080f), s.on(.020f, .172f, .088f), s.on(.029f, .142f, .080f), .005f, .0018f);
      s.soft = .007f; for (int i = 0; i < 7; ++i) { const float q = float(i) / 6, x = mix(-.058f, .058f, q), low = .150f - .012f * std::sin(q * 9.f + 1) + .016f * std::abs(q - .45f); s.bend(on(mix(-.022f, .014f, q), .220f, .056f), on(mix(-.050f, .046f, q), .196f, .082f), on(x, low, .078f - .022f * std::abs(q - .5f)), .0100f, .0042f); } }
    { auto lump = [&](float x, float y, float z, float a, float b, float c, float turn) { const V v = s.on(x, y, z); s.ball(v.x, v.y, v.z, a, b, c, turn); }; s.soft = .022f; s.cold = .8f; s.heat = 1.15f; lump(.040f, .046f, .002f, .026f, .024f, .034f, -.5f); s.cold = .03f; s.heat = .02f; s.bone(s.on(.040f, .165f, -.022f), s.on(.046f, .092f, -.014f), .036f, .040f); } // the shoulder in the firelight; the nape is dark
    // The robe, measured on the recording: its folds hang from the shoulders, fall over the lap in the firelight and down both sides of the knees.
    { auto at = [&](float x, float y, float z) { return s.on(x, y, z); }; auto lay = [&](V a, V b, V c, float r0, float r1) { s.bend(at(a.x, a.y, a.z), at(b.x, b.y, b.z), at(c.x, c.y, c.z), r0, r1); }; auto lump = [&](float x, float y, float z, float a, float b, float c, float turn = 0) { const V v = at(x, y, z); s.ball(v.x, v.y, v.z, a, b, c, turn); };
      auto fall = [&](std::initializer_list<std::array<float, 4>> way, float folds, float fine) { std::vector<std::array<float, 5>> w; for (const auto& q : way) { const V v = at(q[0], q[1], q[2]); w.push_back({v.x, v.y, v.z, q[3], 0}); } s.limb(w, folds, fine); };
      s.soft = .020f; s.cold = .9f; s.heat = .30f; lay({-.118f, .070f, .012f}, {-.062f, .004f, .066f}, {.026f, .060f, .016f}, .0100f, .0100f); lay({-.138f, .060f, .010f}, {-.066f, -.022f, .064f}, {.038f, .046f, .012f}, .0100f, .0100f); lay({-.150f, .040f, .006f}, {-.072f, -.052f, .060f}, {.044f, .026f, .008f}, .0090f, .0090f);
      s.soft = .026f; s.cold = .10f; s.heat = .22f; lump(-.055f, -.010f, .000f, .070f, .062f, .050f); lump(-.045f, -.090f, .000f, .054f, .070f, .046f); lump(-.030f, -.190f, .000f, .056f, .070f, .050f); s.soft = .014f; for (int i = 0; i < 4; ++i) { const float q = float(i) / 3; lay({mix(-.070f, .010f, q), -.030f, .045f}, {mix(-.075f, -.005f, q), -.090f, .052f}, {mix(-.060f, .006f, q), -.170f, .050f}, .009f, .010f); }
      s.cold = .03f; s.heat = .26f; fall({{-.010f, -.190f, .030f, .056f}, {-.090f, -.140f, .100f, .056f}, {-.180f, -.085f, .140f, .050f}}, .012f, 14); lump(-.075f, -.225f, .070f, .070f, .060f, .040f, -.4f); // over the lap it lies in the dark, but for its highest folds
      // the skirt itself: laid over the thigh, from which it hangs in folds and closes the space between the knees
      const V knee{-.176f, -.080f, .140f}, hip{.040f, -.200f, .030f}, down = unit(V{-.42f, -.90f, 0});
      auto skirt = [&](float u, float v) {
          const V a = mix(knee, hip, u); const float d = mix(-.058f, mix(.05f, .205f, ss(.0f, .35f, u)), v), w = 6.2832f * (u * 4.3f + .12f * std::sin(v * 5.f + 1) + 1.15f * v), f = std::pow(.5f + .5f * std::sin(w), 1.6f) + .45f * std::pow(.5f + .5f * std::sin(w * 1.7f + 2.f + v * 2), 2.f), over = d < 0 ? .060f * std::sqrt(std::max(0.f, 1 - d * d / .0036f)) : .060f - .30f * d;
          const V q = a + down * d; return s.on(q.x + .010f * std::sin(w) * v, q.y, a.z + over + (.005f + .010f * ss(.10f, .50f, v)) * (f - .5f) - .080f * ss(.55f, 1.f, u) - .020f * ss(.12f, .0f, u)); };
      s.soft = .018f; s.cold = .04f; s.heat = .34f; s.body(sheet(120, 60, skirt), .009f);
      s.soft = .022f; s.heat = .85f; for (int i = 0; i < 10; ++i) { const float a = float(i) / 12, b = float(i + 1) / 12; s.bone(skirt(a, .16f + .05f * std::sin(a * 9)), skirt(b, .16f + .05f * std::sin(b * 9)), .0070f, .0070f); } // a roll of it along the thigh
      s.soft = .018f; s.cold = 1; s.heat = .17f; fall({{-.198f, -.050f, .165f, .046f}, {-.200f, -.110f, .170f, .056f}, {-.190f, -.185f, .160f, .052f}, {-.170f, -.260f, .145f, .040f}, {-.148f, -.330f, .130f, .036f}, {-.115f, -.372f, .125f, .038f}, {-.075f, -.402f, .125f, .026f}}, .007f, 18);
      lump(-.080f, -.285f, .120f, .034f, .036f, .034f, .3f); s.cold = .60f; s.heat = .10f; fall({{.040f, -.240f, .010f, .050f}, {.000f, -.275f, .060f, .052f}, {-.050f, -.310f, .080f, .046f}, {-.045f, -.400f, .055f, .048f}, {-.070f, -.480f, .045f, .054f}, {-.085f, -.560f, .040f, .050f}, {-.100f, -.640f, .040f, .030f}}, .012f, 12);
      s.cold = .95f; s.heat = .10f; for (int i = 0; i < 4; ++i) { const float q = float(i) / 3; lay({mix(.050f, -.020f, q), mix(-.225f, -.265f, q), mix(.050f, .115f, q)}, {mix(.045f, -.030f, q), -.310f, mix(.075f, .115f, q)}, {mix(.005f, -.045f, q), mix(-.405f, -.385f, q), mix(.070f, .095f, q)}, .013f, .010f); }
      s.cold = .10f; s.heat = .6f; lay({.075f, -.245f, .000f}, {.075f, -.310f, .020f}, {.010f, -.420f, .030f}, .024f, .014f); s.cold = .7f; s.heat = .2f; s.soft = .020f; lay({-.020f, -.425f, .090f}, {-.070f, -.455f, .100f}, {-.125f, -.430f, .085f}, .013f, .010f); const float hang[][4] = {{-.118f, -.128f, -.140f, .010f}, {-.088f, -.104f, -.104f, .013f}, {-.062f, -.066f, -.084f, .008f}, {-.030f, -.052f, -.050f, .012f}}; for (const auto& h : hang) lay({h[0], -.445f, .086f}, {h[1], -.530f, .092f}, {h[2], -.640f, .078f}, h[3], h[3] * .7f); }
    s.fray = 0; s.cold = 1; s.heat = .9f;
    // The wing like a hand, soft as clay: a palm, a bridge under a hole through which the sky is seen, a second lump, thumb and fingers of long feathers.
    const float Z = -.075f; s.heat = .10f; s.fray = .035f; s.cold = .55f; s.soft = .030f; ball(.215f, .255f, Z - .010f, .060f, .074f, .024f, -.25f); s.cold = 1; s.soft = .020f;
    ball(.268f, .290f, Z, .078f, .078f, .034f, .3f); ball(.305f, .366f, Z, .058f, .038f, .028f, .6f); ball(.275f, .215f, Z, .058f, .052f, .032f, .3f); ball(.365f, .197f, Z, .085f, .040f, .030f, .08f); ball(.456f, .262f, Z, .050f, .054f, .032f, -.3f); ball(.470f, .196f, Z, .054f, .034f, .026f, .1f); ball(.350f, .157f, Z, .046f, .012f, .012f, -.1f);
    s.soft = .009f; const float f[][7] = {{.300f, .365f, .330f, .420f, .358f, .478f, .013f}, {.358f, .478f, .368f, .505f, .390f, .543f, .010f}, {.345f, .380f, .405f, .440f, .480f, .550f, .016f}, {.360f, .375f, .440f, .415f, .530f, .490f, .015f}, {.410f, .345f, .490f, .395f, .582f, .442f, .014f}, {.440f, .335f, .540f, .385f, .616f, .405f, .016f}, {.490f, .335f, .570f, .360f, .628f, .366f, .018f},
        {.500f, .310f, .540f, .330f, .562f, .325f, .017f}, {.510f, .280f, .540f, .295f, .555f, .285f, .015f}, {.500f, .245f, .530f, .258f, .552f, .245f, .016f}, {.480f, .210f, .510f, .215f, .532f, .200f, .017f}, {.440f, .185f, .470f, .178f, .492f, .165f, .014f},
        {.310f, .160f, .370f, .140f, .400f, .112f, .010f}, {.330f, .140f, .375f, .112f, .415f, .090f, .009f}, {.325f, .085f, .345f, .078f, .368f, .062f, .014f}, {.300f, .060f, .310f, .052f, .322f, .044f, .008f}};
    for (const auto& k : f) s.bend({k[0], k[1], Z}, {k[2], k[3], Z + .010f}, {k[4], k[5], Z - .010f}, k[6], k[6] * .80f);
    // it lies in soft folds that run from the wrist to the fingers
    s.soft = .020f; for (const auto& k : {std::array<float, 7>{.215f, .200f, .200f, .280f, .262f, .345f, .010f}, {.245f, .190f, .235f, .270f, .300f, .350f, .009f}, {.285f, .200f, .270f, .250f, .300f, .310f, .008f}, {.300f, .215f, .370f, .230f, .440f, .215f, .009f}, {.300f, .185f, .380f, .180f, .460f, .180f, .008f}}) s.bend({k[0], k[1], Z + .022f}, {k[2], k[3], Z + .026f}, {k[4], k[5], Z + .020f}, k[6] * .62f, k[6] * .4f);
    // ---- threads: hair, the smoke of the other wing, the fire behind her shoulder ----
    const V aqua{.13f, .62f, .68f}, light{.34f, .88f, .90f}, dusk{.030f, .014f, .026f}, ember{.42f, .14f, .062f}, fire{.70f, .27f, .13f}, blue{.03f, .20f, .55f}, coal{.012f, .008f, .018f}, up{.4f, -.8f, 0};
    Plan::Silk o; auto way = [&](std::initializer_list<std::array<float, 2>> all, float z) { std::vector<V> w; for (const auto& a : all) w.push_back(s.on(a[0], a[1], z)); return w; };
    auto mass = [&](float x, float y, float a, float b, int n, V night, V lit, float bright, float hides, float z = -.10f, float rough = .5f, float grain = 9) { (void)n; (void)rough; s.fleece(s.on(x, y, z), a * 1.02f, b * 1.02f, night, lit * 1.2f, V{.55f, -.75f, 0}, bright, hides, grain * .5f, .55f, V{1, 0, 0}, .9f, .30f + .13f * x); };
    // Painted: broad soft strokes of cloud along a way.
    auto paint = [&](std::initializer_list<std::array<float, 2>> all, float z, std::vector<float> wide, int n, V a, V b, float hides, float fine, float bright = 1, float clump = .5f) { Plan::Silk k; k.fine = fine; k.hides = hides; k.deep = .3f; k.wave = .35f; k.shortest = .35f; k.longest = .95f; k.clump = clump; k.cloud = .55f; k.drawn = .4f; k.grain = 7; if (hides >= .5f && hides < .9f) { float mean = 0; for (float w : wide) mean += w / float(wide.size()); bright *= hides / std::min(1.f, 1.5f / (float(n) * .65f * .62f * fine / std::max(fine, mean))); } // it covers: silk() must not thin its colour
        s.silk(way(all, z), wide, n, a, b, bright, k);
        if (hides > .18f) { const float warm = std::max(a.x + b.x, .001f) / std::max(.001f, a.z + b.z), lum = (b.x + b.y + b.z) / 3; s.heat = warm > 1.2f ? 1.f : .06f; s.cold = warm > 1.2f ? .05f : clamp1(.12f + lum * 1.6f); std::vector<float> thick; for (float w : wide) thick.push_back(std::min(w * 1.02f, .070f)); s.rope(way(all, z), thick, .75f, 1.6f); s.heat = s.cold = 1; } };
    // The dark wing: smooth night with the fire at its foot, its right edge glowing brown.
    const V night{.008f, .007f, .018f}, night2{.016f, .013f, .030f}, haze{.020f, .085f, .26f};
    paint({{-.60f, .30f}, {-.64f, .22f}, {-.60f, .12f}}, -.13f, {.05f, .07f, .05f}, 26, haze * .5f, haze, .10f, .045f, .8f); paint({{-.50f, .52f}, {-.55f, .44f}, {-.52f, .36f}}, -.13f, {.04f, .05f, .04f}, 22, haze * .6f, haze * 1.1f, .10f, .040f, .9f);
    paint({{-.20f, .03f}, {-.27f, .10f}, {-.33f, .20f}, {-.37f, .29f}, {-.415f, .335f}}, -.12f, {.030f, .050f, .050f, .036f, .008f}, 80, night, night2, .93f, .030f); paint({{-.24f, .02f}, {-.34f, .08f}, {-.44f, .14f}, {-.55f, .17f}}, -.12f, {.040f, .065f, .060f, .030f}, 80, night, night2, .92f, .034f); paint({{-.25f, -.02f}, {-.37f, .00f}, {-.47f, .03f}, {-.56f, .07f}}, -.12f, {.030f, .050f, .055f, .030f}, 66, night, night2, .90f, .032f);
    paint({{-.300f, .245f}, {-.272f, .190f}, {-.232f, .135f}, {-.206f, .085f}, {-.178f, .030f}}, -.115f, {.006f, .012f, .016f, .016f, .012f}, 60, V{.10f, .028f, .014f}, V{.26f, .080f, .030f}, .30f, .020f, 1, .2f);
    paint({{-.165f, .010f}, {-.24f, .030f}, {-.33f, .016f}, {-.43f, -.026f}, {-.52f, -.05f}}, -.112f, {.040f, .056f, .056f, .040f, .02f}, 60, V{.10f, .036f, .022f}, V{.26f, .10f, .055f}, .30f, .060f, .80f, .9f); paint({{-.18f, -.015f}, {-.27f, -.010f}, {-.36f, -.035f}}, -.110f, {.018f, .024f, .014f}, 60, V{.20f, .080f, .042f}, V{.31f, .145f, .085f}, .40f, .024f, 1, .3f);
    // five blunt feathers under it
    { const float q[][5] = {{-.355f, -.045f, -.505f, -.086f, .013f}, {-.340f, -.060f, -.470f, -.112f, .013f}, {-.325f, -.070f, -.430f, -.124f, .012f}, {-.300f, -.070f, -.392f, -.124f, .012f}, {-.290f, -.070f, -.352f, -.116f, .010f}}; for (const auto& k : q) paint({{k[0], k[1]}, {mix(k[0], k[2], .5f), mix(k[1], k[3], .5f) - .006f}, {k[2], k[3]}}, -.105f, {k[4] * .3f, k[4] * .5f, k[4] * .4f}, 16, V{.12f, .075f, .055f}, V{.045f, .110f, .125f}, .45f, k[4], 1, .1f); }
    // its far edge is torn and shines
    paint({{-.420f, .345f}, {-.452f, .318f}, {-.492f, .292f}, {-.505f, .258f}, {-.560f, .236f}, {-.590f, .238f}}, -.110f, {.008f, .010f, .012f, .012f, .010f, .008f}, 70, V{.030f, .17f, .26f}, aqua * .85f, .22f, .013f, 1, .5f); paint({{-.455f, .290f}, {-.415f, .288f}, {-.385f, .262f}, {-.388f, .238f}, {-.430f, .226f}, {-.470f, .216f}, {-.500f, .230f}}, -.110f, {.006f, .007f, .008f, .008f, .010f, .012f, .008f}, 60, V{.018f, .085f, .12f}, aqua * .48f, .25f, .012f, 1, .5f);
    paint({{-.530f, .080f}, {-.585f, .086f}, {-.640f, .092f}, {-.710f, .102f}}, -.110f, {.014f, .010f, .007f, .005f}, 36, V{.014f, .055f, .075f}, V{.030f, .13f, .16f}, .3f, .013f); paint({{-.545f, .038f}, {-.556f, .008f}, {-.548f, -.024f}}, -.110f, {.010f}, 26, V{.018f, .10f, .15f}, V{.050f, .24f, .29f}, .25f, .014f); paint({{-.675f, .335f}, {-.650f, .318f}, {-.632f, .308f}}, -.120f, {.012f}, 16, haze, V{.05f, .22f, .42f}, .15f, .016f);
    // and its tip runs out in two bright ribbons
    paint({{-.412f, .330f}, {-.432f, .362f}, {-.462f, .382f}, {-.512f, .386f}, {-.548f, .412f}, {-.570f, .456f}}, -.106f, {.009f, .006f, .005f, .008f, .012f, .006f}, 90, aqua, light, .30f, .0085f, 1.05f, .3f); paint({{-.482f, .392f}, {-.487f, .428f}, {-.512f, .452f}, {-.530f, .500f}, {-.514f, .546f}}, -.106f, {.003f, .005f, .009f, .012f, .008f}, 80, aqua, light, .30f, .0095f, 1.05f, .3f);
    o = {.0013f, .3f, .15f, .6f, 1.f, .2f, .5f, false, .1f, .3f, 26}; s.silk(way({{-.408f, .325f}, {-.432f, .358f}, {-.462f, .379f}, {-.505f, .386f}, {-.540f, .404f}}, -.104f), {.009f, .008f, .006f, .005f, .004f}, 26, V{.02f, .12f, .16f}, light * 1.2f, 1.1f, o);
    // Between her and the other wing: a dark blue veil, under it the last of the fire.
    paint({{.060f, .070f}, {.110f, .110f}, {.160f, .170f}, {.205f, .230f}}, -.105f, {.018f, .036f, .046f, .040f}, 48, V{.008f, .035f, .095f}, V{.022f, .10f, .21f}, .70f, .030f, .75f); paint({{.10f, .06f}, {.16f, .09f}, {.22f, .14f}, {.27f, .17f}}, -.105f, {.030f, .040f, .036f, .020f}, 48, V{.006f, .007f, .022f}, V{.012f, .016f, .045f}, .80f, .032f, .8f);
    paint({{.045f, .045f}, {.100f, .040f}, {.160f, .052f}, {.225f, .088f}, {.285f, .130f}}, -.090f, {.028f, .034f, .034f, .026f, .012f}, 90, V{.060f, .020f, .026f}, V{.17f, .050f, .036f}, .45f, .036f, 1.9f, .6f); paint({{.055f, .052f}, {.105f, .052f}, {.160f, .064f}, {.215f, .094f}}, -.088f, {.010f, .014f, .012f, .008f}, 50, V{.16f, .046f, .024f}, V{.32f, .10f, .045f}, .26f, .022f, 1.4f, .6f);
    s.behind = s.wisp; s.wisp.clear();
    // painted on the hand: light folds, and the arcs of a whirl in its hole
    { const V deep{.010f, .070f, .110f}, clay{.10f, .36f, .38f}, sky{.018f, .095f, .22f}; Plan::Silk k; const float hx = .368f, hy = .272f;
      auto arc = [&](float r, float a0, float a1, float wide, int n, V a, V b, float hides, float fine, float bright) { std::vector<V> w; for (int j = 0; j < 8; ++j) { const float q = mix(a0, a1, float(j) / 7), e = r * (1 + .10f * std::sin(q * 3 + r * 60)); w.push_back(s.on(hx + std::cos(q) * e * 1.25f, hy + std::sin(q) * e, Z + .050f)); } k = {}; k.fine = fine; k.hides = hides; k.deep = .2f; k.wave = .3f; k.shortest = .4f; k.longest = .95f; k.clump = .4f; k.cloud = .4f; k.drawn = .4f; k.grain = 8; s.silk(w, {wide}, n, a, b, bright, k); };
      arc(.018f, 0, 6.2f, .016f, 40, deep, sky, .40f, .014f, 1); // smoke in the hole
      for (int i = 0; i < 7; ++i) { const float q = float(i) / 6, r = mix(.036f, .150f, q) + .008f * s.roll(), a = mix(2.3f, 1.8f, s.roll()), b = mix(3.2f, 4.6f, s.roll()); arc(r, a, b, .006f, 8, deep, deep * 1.7f, .16f, mix(.004f, .010f, s.roll()), .8f); arc(r + .010f, a + .3f, b - .2f, .006f, 8, clay * .7f, clay * 1.1f, .14f, mix(.005f, .012f, s.roll()), .8f); }
      for (int i = 0; i < 4; ++i) { const float r = .020f + .010f * float(i); std::vector<V> w; for (int j = 0; j < 7; ++j) { const float a = -2.2f + .55f * float(j); w.push_back(s.on(.462f + std::cos(a) * r * 1.1f, .262f + std::sin(a) * r, Z + .050f)); } k = {}; k.fine = .0042f; k.hides = .26f; k.deep = .2f; k.wave = .3f; k.clump = .4f; k.cloud = .4f; s.silk(w, {.0025f}, 9, deep, deep * 1.5f, .9f, k); } }
    // The stars that keep to its outline.
    { const float dots[][2] = {{-.700f, .345f}, {-.655f, .355f}, {-.640f, .361f}, {-.622f, .366f}, {-.600f, .375f}, {-.635f, .386f}, {-.612f, .385f}, {-.595f, .501f}, {-.587f, .494f}, {-.485f, .520f}, {-.497f, .530f}, {-.626f, .500f}, {-.635f, .531f}, {-.510f, .336f}, {-.502f, .330f}, {-.494f, .321f}, {-.466f, .272f}, {-.472f, .264f}, {-.449f, .268f}, {-.647f, .195f}, {-.641f, .184f}, {-.635f, .180f}, {-.682f, .296f}, {-.671f, .282f}, {-.650f, .065f}, {-.571f, -.045f}, {-.554f, -.045f}, {-.560f, -.058f}, {-.601f, -.053f}, {-.606f, -.100f}, {-.611f, -.106f}, {-.692f, -.020f}, {-.710f, -.008f}, {-.192f, .063f}, {-.181f, .057f},
          {.128f, .025f}, {.133f, .020f}, {.062f, -.085f}, {.080f, -.147f}, {.089f, -.143f}, {.084f, -.161f}, {-.160f, -.125f}, {-.170f, -.139f}, {.622f, .394f}, {.661f, .391f}, {.659f, .381f}, {.630f, .347f}, {.626f, .336f}, {.449f, .133f}, {.471f, .134f}, {.595f, .134f}, {.355f, .104f}, {.400f, .520f}, {.485f, .554f}, {.020f, -.450f}, {.012f, -.520f}, {-.020f, -.600f}, {-.170f, -.480f}, {-.155f, -.560f}, {-.285f, -.180f}, {-.270f, -.260f}};
      for (const auto& d : dots) for (int i = 0; i < 2; ++i) { const float a = s.roll(), x = d[0] + (i ? .012f * (s.roll() - .5f) + .006f : 0), y = d[1] + (i ? .012f * (s.roll() - .5f) - .004f : 0), r = (i ? .0013f : .0022f) * (.7f + .6f * a); const V v = s.on(x, y, .02f), w{r, 0, 0}; for (int k = 0; k < 2; ++k) { const float e = k ? r : r * 3.2f, l = k ? 1.5f : .14f; const V o1 = w * (e / r * 1.5f), c = k ? V{1.f, .92f, .84f} : V{.75f, .62f, .60f}; s.chain({v - o1, v - o1 * .5f, v, v + o1 * .5f, v + o1}, {e, e, e, e, e}, {0, l * .45f, l, l * .45f, 0}, [c](float) { return c; }, 0); } } }
    s.lo = {-.36f, -.72f, -.15f}; s.hi = {.68f, .60f, .31f};
    return s;
}

// A cloth or any other skin without an inside: a net of points, given its thickness when it is cast.
Body::Mesh sheet(int nu, int nv, const std::function<V(float, float)>& f)
{
    Body::Mesh m;
    for (int v = 0; v <= nv; ++v) for (int u = 0; u <= nu; ++u) { m.at.push_back(f(float(u) / float(nu), float(v) / float(nv))); m.rest.push_back({float(u) / float(nu), float(v) / float(nv), 0}); m.kind.push_back(Body::Suit); m.bone.push_back(0); }
    for (int v = 0; v < nv; ++v) for (int u = 0; u < nu; ++u) { const uint32_t a = uint32_t(v * (nu + 1) + u), b = a + 1, c = a + uint32_t(nu) + 1, d = c + 1; m.tri.insert(m.tri.end(), {a, b, d, a, d, c}); }
    m.faces(); return m;
}
V along(const std::vector<V>& way, float t) // a smooth line through points
{
    const int n = int(way.size()); const float x = clamp1(t) * float(n - 1); const int i = std::min(n - 2, int(x)); const float f = x - float(i);
    auto g = [&](int k) { return way[size_t(std::clamp(k, 0, n - 1))]; }; const V a = g(i - 1), b = g(i), c = g(i + 1), d = g(i + 2);
    return b + ((c - a) + ((a * 2 - b * 5 + c * 4 - d) + ((b - c) * 3 + d - a) * f) * f) * (.5f * f);
}

void Plan::limb(const std::vector<std::array<float, 5>>& way, float folds, float fine)
{
    std::vector<V> at, more; for (const auto& w : way) at.push_back({w[0], w[1], w[2]}), more.push_back({w[3], w[4], 0});
    std::vector<Knot> k; const int n = int(way.size() - 1) * 4; for (int i = 0; i <= n; ++i) { const float t = float(i) / float(n); const V m = along(more, t); k.push_back({along(at, t), m.x, m.y}); }
    Part p{Part::Limb, {}, {}, {}, fine, lumps, folds, soft, fray, 0, 0, 0, 0}; p.cast = int(limbs.size()); limbs.push_back(k); add(p);
}

Plan hood() // a man's hooded head, one side lit by fire, the other blue; chest and shoulders are dark cloud; a phoenix of light leaves his temple
{   // measured on the recording's second 197.5 (0, 0 is under his chin; a unit is 1600 of its points)
    Plan s; s.cx = s.cy = 0; s.unitLong = 1; s.flip = false; s.burns = .5f; s.soft = .010f; s.fray = .02f; s.cool = {.90f, .38f, .10f}; s.warm = {-.93f, .30f, -.22f}; s.look = {4.935f, .5512f, .3770f};
    auto bow = [](Body::Pose& q) { q.turn("root", 6, 9, -7); q.neck(8, 9, -3); };
    const float k = .296f; const V eyes{.070f, .302f, .175f}; Body::Pose first(true, {0, 0, 0}, k); bow(first); Body::Pose p(true, eyes - first.place("head", {0, 8.22f, 1.30f}), k); bow(p); // his eyes come to stand there
    auto flat = [&](V v) { const float h = v.y - eyes.y; return V{v.x, eyes.y + (h > .10f ? .10f + (h - .10f) * .60f : h), eyes.z + (v.z - eyes.z) * .66f}; }; auto on = [&](float x, float y, float z) { return flat(p.place("head", {x, y, z})); }; // less deep than a head is: a relief
    auto seenAt = [&](V v) { return s.on(v.x, v.y, v.z); };
    auto seen = [&](Body::Mesh m) { for (V& v : m.at) v = s.on(v.x, v.y, v.z); return m; }; // measured in the picture: nearer things look larger
    { Body::Mesh head = p.mesh(); head.keep([](V r, int) { return r.y > 6.3f && std::abs(r.x) < mix(.62f, 1.3f, ss(6.9f, 7.5f, r.y)); }); head.close(); for (V& v : head.at) v = flat(v); s.heat = .05f; s.cold = .62f; s.body(seen(head), .006f); }
    for (float side : {-1.f, 1.f}) { V e = on(.31f * side, 8.22f, 1.52f); e = s.on(e.x, e.y, e.z); s.soft = .025f; s.cutBall(e.x, e.y, e.z, .062f, .034f, .034f); } // the eyes lie deep in the dark
    { s.soft = .030f; const V a = s.on(.128f, .050f, .150f), b = s.on(.150f, .120f, .120f); s.ball(a.x, a.y, a.z, .050f, .058f, .050f); s.ball(b.x, b.y, b.z, .042f, .060f, .050f); } // a broad jaw
    s.soft = .008f; s.fray = .03f; std::vector<Lock> hair; // combed across the brow, from his right to his left
    for (int i = 0; i < 26; ++i) { const float t = (float(i) + .5f) / 26, w = std::sin(float(i) * 2.7f), v = std::sin(float(i) * 5.1f + 1); hair.push_back({{mix(-.72f, -.05f, t), mix(8.90f, 9.22f, t), mix(1.02f, .95f, t)}, {mix(-.14f, .36f, t), mix(8.80f, 9.32f, t) + .06f * w, mix(1.98f, 1.66f, t)}, {mix(.05f, .40f, t) + .06f * v, mix(8.62f, 8.62f, t) + .08f * w, mix(1.70f, 1.40f, t)}, .085f, .030f}); }
    for (int i = 0; i < 14; ++i) { const float t = float(i) / 13; hair.push_back({{-.60f, 9.10f, .75f}, {-.84f, 8.9f - .3f * t, 1.3f - .9f * t}, {-.74f, 7.9f - .35f * t, 1.15f - .95f * t}, .14f, .07f}); }
    auto near = [&](V v) { v = on(v.x, v.y, v.z); return s.on(v.x, v.y, v.z); }; for (const Lock& l : hair) s.bend(near(l.a), near(l.over), near(l.b), l.r0 * k, l.r1 * k);
    // The hood: a cloth whose hem frames the face; it falls behind it to the shoulders, wide on his right side.
    const std::vector<V> hem = {{-.115f, -.12f, .27f}, {-.135f, -.05f, .27f}, {-.160f, .05f, .26f}, {-.190f, .18f, .24f}, {-.215f, .30f, .20f}, {-.218f, .41f, .16f}, {-.190f, .495f, .11f}, {-.130f, .548f, .07f}, {-.040f, .575f, .05f}, {.060f, .567f, .05f}, {.140f, .53f, .06f}, {.190f, .47f, .08f}, {.205f, .36f, .08f}, {.225f, .25f, .08f}, {.250f, .15f, .08f}, {.275f, .05f, .07f}, {.300f, -.08f, .05f}};
    const std::vector<V> rear = {{-.290f, -.12f, -.06f}, {-.418f, -.025f, -.17f}, {-.365f, .08f, -.15f}, {-.325f, .20f, -.16f}, {-.275f, .32f, -.17f}, {-.220f, .42f, -.18f}, {-.155f, .490f, -.19f}, {-.080f, .530f, -.19f}, {.000f, .545f, -.18f}, {.075f, .535f, -.17f}, {.130f, .50f, -.15f}, {.165f, .43f, -.13f}, {.185f, .34f, -.11f}, {.210f, .25f, -.09f}, {.250f, .15f, -.06f}, {.285f, .06f, -.04f}, {.315f, -.06f, -.02f}}; // seen from its side, as he passes, it is deep
    s.heat = .85f; s.cold = .26f; s.soft = .016f; s.fray = .05f;
    // How the cloth lies, read off the recording's seconds 199 and 199.8 (along the hem from below, and from the hem to the rear): a wide hollow in its middle under a fold's lip, a groove along the rolled hem.
    auto fold = [](float u, float v, std::initializer_list<std::array<float, 2>> way, float wide) { float best = 9; const V p{u * 1.45f, v * .45f, 0}; for (auto q = way.begin(); q + 1 != way.end(); ++q) best = std::min(best, boneAt(p, {(*q)[0] * 1.45f, (*q)[1] * .45f, 0}, {q[1][0] * 1.45f, q[1][1] * .45f, 0}, 0, 0)); return std::exp(-best * best / (wide * wide)); };
    auto cloth = [&](float u, float v, float off = 0) {
        const V a = along(hem, u), b = along(rear, u), c{0, .19f, -.03f}, q = mix(a, b, v), away = unit(q - c), l = away * std::sin(v * 3.1416f);
        const float low = 1 - ss(.18f, .45f, u), low2 = ss(.55f, .85f, u), his = 1 - ss(.36f, .50f, u); // more folds where it hangs
        float h = his * (.030f * fold(u, v, {{.28f, .16f}, {.27f, .49f}, {.24f, .74f}, {.20f, .84f}}, .040f) - .085f * fold(u, v, {{.19f, .36f}, {.16f, .52f}, {.12f, .42f}}, .085f) - .035f * fold(u, v, {{.36f, 1.04f}, {.34f, .72f}, {.33f, .55f}}, .013f) - .014f * fold(u, v, {{.33f, .40f}, {.30f, .61f}, {.26f, .80f}}, .020f)
            - .050f * fold(u, v, {{.30f, .17f}, {.21f, .20f}, {.16f, .17f}, {.10f, .17f}, {.00f, .21f}}, .026f) + .008f * std::sin(u * 95 + 7 * v) * ss(.80f, .95f, v) * ss(.16f, .08f, u)) + .012f * (wave3(q * 6.f + V{3, 7, 1}) - .5f) * low;
        h += low2 * ss(.04f, .30f, v) * (.014f * std::sin(v * 11.f + u * 9.f) + .010f * std::sin(v * 21.f - u * 17.f + 1.f)); // the far side hangs in narrow folds
        return q + l * (.036f + .024f * low) + away * (h + off);
    };
    s.fray = .015f; s.body(seen(sheet(190, 80, [&](float u, float v) { return cloth(u, v); })), .012f);
    s.heat = .62f; s.fray = .02f; for (int i = 0; i < 20; ++i) { const float u = .46f * float(i) / 20, w = .46f * float(i + 1) / 20; const V a = seenAt(cloth(u, .02f)), b = seenAt(cloth(w, .02f)); s.bone(a, b, mix(.021f, .012f, u / .46f), mix(.021f, .012f, w / .46f)); } // its hem is rolled
    s.soft = .015f; // the dark cloud under it, before which a curl of light rises
    auto deepAt = [](float x) { return mix(.27f, -.13f, clamp1((-.115f - x) / .29f)); }; auto puff = [&](float x, float y, float deep, float a, float b, float c) { const V v = s.on(x, y, deep); s.ball(v.x, v.y, v.z, a, b, c); };
    s.soft = .045f; s.fray = .30f; s.puff = .014f; s.puffs = .06f; s.heat = 1.f; s.cold = .02f; puff(-.385f, -.205f, -.20f, .056f, .030f, .04f); puff(-.435f, -.217f, -.20f, .038f, .026f, .035f); puff(-.340f, -.205f, -.19f, .040f, .026f, .035f); s.heat = .55f; puff(-.395f, -.242f, -.20f, .054f, .024f, .035f);
    s.soft = .040f; s.heat = .03f; s.cold = .45f; s.fray = .07f; s.puff = .010f; s.puffs = .09f; puff(-.292f, -.085f, deepAt(-.292f) + .01f, .036f, .040f, .03f); puff(-.245f, -.140f, .05f, .046f, .032f, .04f); puff(-.185f, -.160f, .12f, .046f, .030f, .04f);
    s.puff = 0;
    s.lo = {-.51f, -.35f, -.29f}; s.hi = {.40f, .62f, .36f};
    // ---- clouds and threads ----
    const V plum{.009f, .009f, .036f}, wine{.015f, .013f, .054f}, night{.007f, .012f, .050f}, dusk{.022f, .040f, .15f}, blue{.045f, .22f, .68f}, sky{.11f, .46f, .92f}, aqua{.16f, .74f, .95f}, white{.62f, .90f, 1.02f}, rose{1.0f, .66f, .66f}, ember{.42f, .12f, .04f}, fire{.95f, .37f, .11f}, up{.2f, .9f, 0};
    Plan::Silk o; auto way = [&](std::initializer_list<std::array<float, 2>> all, float z) { std::vector<V> w; for (const auto& a : all) w.push_back(s.on(a[0], a[1], z)); return w; };
    auto mass = [&](float x, float y, float a, float b, int n, V dark, V lit, float bright, float hides, float z = .16f, float rough = .7f, float grain = 11) { (void)n; (void)rough; s.fleece(s.on(x, y, z), a * 1.05f, b * 1.05f, dark, lit * 1.15f, up, bright, hides, grain * .6f, .62f, V{1, 0, 0}, .9f, .31f + .11f * x); };
    auto shred = [&](std::initializer_list<std::array<float, 2>> all, float w, int n, V a, V b, float bright, float z = .22f, float fine = .007f) { o = {fine, .4f, 1.f, .25f, .75f, .85f, .30f, false, .9f, .4f, 16}; s.silk(way(all, z), {w * .3f, w, w * .9f, w * .25f}, n, a, b, bright, o); const bool warm = b.x > b.z; s.heat = warm ? 1.f : .05f; s.cold = warm ? .1f : 1.f; s.rope(way(all, z), {w * .25f, w * .55f, w * .5f, w * .2f}, .5f); s.heat = s.cold = 1; };
    auto veil = [&](std::initializer_list<std::array<float, 2>> all, float w, int n, V a, V b, float hides, float z = .23f, float fine = .024f) { o = {fine, .3f, .5f, .35f, .9f, .4f, hides, false, .35f, .3f, 9}; s.silk(way(all, z), {w * .5f, w, w, w * .5f}, n, a, b, 1, o); }; // soft and dark, or a soft light
    auto lace = [&](std::initializer_list<std::array<float, 2>> all, float w, int n, V a, V b, float bright, float z = .15f, float fine = .0028f) { o = {fine, .5f, 1.4f, .45f, .95f, .8f, .20f, false, .25f, .6f, 20}; s.silk(way(all, z), {w * .4f, w, w, w * .3f}, n, a, b, bright * 1.7f, o); { const std::vector<V> v = way(all, z); const int many = std::max(2, int(w / .0055f)); for (int k = 0; k < many; ++k) { const float u = many > 1 ? float(k) / float(many - 1) * 2 - 1 : 0, r1 = .0022f * (.7f + .8f * s.roll()); std::vector<V> q; for (size_t m = 0; m < v.size(); ++m) { const V d = unit(v[std::min(v.size() - 1, m + 1)] - v[m ? m - 1 : 0]); q.push_back(v[m] + V{-d.y, d.x, 0} * (u * w * (.55f + .5f * s.roll())) + V{0, 0, .006f * (s.roll() - .5f)}); } s.heat = .05f; s.cold = 1; s.rope(q, {r1 * .5f, r1 * 1.3f, r1 * 1.2f, r1 * .4f}, .25f); s.heat = 1; } } };
    // behind him: the glow of the hood's edges, the shoulders and all that is dark below
    o = {.030f, .3f, .4f, .4f, .9f, .3f, 0, false, .4f}; s.silk(way({{-.19f, .54f}, {-.30f, .38f}, {-.37f, .20f}, {-.45f, .00f}}, -.05f), {.03f, .04f}, 26, ember, ember, .5f, o); s.silk(way({{.10f, .60f}, {.22f, .50f}, {.28f, .33f}, {.35f, .13f}, {.40f, -.05f}}, -.05f), {.03f, .04f}, 26, blue * .7f, blue, .75f, o);
    for (const auto& d : {std::array<float, 4>{-.02f, -.12f, .22f, .14f}, {.16f, -.12f, .20f, .16f}, {-.02f, -.26f, .26f, .13f}, {.20f, -.26f, .20f, .14f}, {-.16f, -.26f, .15f, .10f}, {-.20f, -.31f, .16f, .09f}, {.10f, -.38f, .30f, .10f}, {-.12f, -.39f, .24f, .09f}}) mass(d[0], d[1], d[2], d[3], 6, plum, night * 1.4f, 1, .97f, -.02f, .35f, 6);
    mass(-.30f, -.30f, .13f, .07f, 9, night, dusk, .9f, .85f, 0); mass(.38f, -.14f, .06f, .08f, 7, night, dusk, .8f, .8f, 0); mass(.36f, -.30f, .08f, .10f, 8, night, dusk, .8f, .8f, 0); mass(-.10f, -.42f, .24f, .05f, 9, plum, dusk, .6f, .6f, 0); mass(.15f, -.44f, .24f, .05f, 9, plum, dusk, .6f, .6f, 0);
    veil({{.20f, .14f}, {.24f, .05f}, {.27f, -.04f}}, .050f, 20, plum, wine, .85f, -.03f, .045f); s.behind = s.wisp; s.wisp.clear();
    // the cloth on his right in the firelight, folds hanging from the crown
    auto lay = [&](std::initializer_list<std::array<float, 2>> all, float w, int n, V a, V b, float hides, float fine) { std::vector<V> k; for (const auto& q : all) k.push_back(seenAt(cloth(q[0], q[1], .020f))); o = {fine, .2f, .6f, .35f, .9f, .4f, hides, false, .20f, .3f, 6}; s.silk(k, {w * .4f, w, w, w * .3f}, n, a, b, 1, o); }; // folds run down to its corner
    lay({{.36f, .62f}, {.28f, .74f}, {.20f, .86f}, {.12f, .92f}, {.075f, .97f}}, .014f, 30, V{.42f, .135f, .052f}, V{.56f, .20f, .075f}, .35f, .018f); lay({{.40f, .50f}, {.32f, .66f}, {.25f, .82f}, {.17f, .92f}, {.10f, .96f}}, .013f, 26, V{.80f, .37f, .12f}, V{.98f, .54f, .17f}, .30f, .017f); lay({{.24f, .78f}, {.16f, .80f}, {.10f, .84f}, {.055f, .93f}}, .011f, 24, V{.82f, .38f, .12f}, V{.98f, .55f, .18f}, .30f, .014f); lay({{.20f, .72f}, {.14f, .74f}, {.08f, .80f}, {.045f, .90f}}, .010f, 24, V{.30f, .092f, .046f}, V{.44f, .145f, .062f}, .4f, .014f);
    lay({{.41f, .30f}, {.36f, .36f}, {.30f, .44f}}, .010f, 18, V{.40f, .13f, .05f}, V{.55f, .20f, .075f}, .4f, .014f); lay({{.31f, .22f}, {.29f, .46f}, {.255f, .70f}, {.215f, .82f}}, .010f, 26, V{.80f, .38f, .12f}, V{.98f, .55f, .18f}, .35f, .013f); lay({{.10f, .30f}, {.13f, .46f}, {.12f, .64f}}, .020f, 26, V{.22f, .070f, .050f}, V{.34f, .115f, .070f}, .45f, .022f); lay({{.03f, .90f}, {.06f, .955f}, {.085f, .985f}}, .005f, 20, V{.40f, .13f, .05f}, V{1.f, .55f, .26f}, .5f, .006f);
    auto shade = [&](std::initializer_list<std::array<float, 2>> all, float w, int n, V a, V b, float hides, float fine) { std::vector<V> k; for (const auto& q : all) k.push_back(seenAt(cloth(q[0], q[1], .034f))); o = {fine, .2f, .5f, .35f, .9f, .4f, hides, false, .30f, .3f, 6}; s.silk(k, {w * .5f, w, w, w * .5f}, n, a, b, 1, o); };
    shade({{.20f, .40f}, {.17f, .50f}, {.13f, .50f}, {.09f, .42f}}, .060f, 60, V{.060f, .024f, .036f}, V{.11f, .042f, .050f}, .75f, .050f); shade({{.23f, .44f}, {.21f, .62f}, {.17f, .70f}}, .016f, 30, V{.070f, .026f, .030f}, V{.12f, .045f, .045f}, .7f, .022f); shade({{.27f, .17f}, {.21f, .20f}, {.15f, .17f}, {.08f, .17f}, {.03f, .20f}}, .010f, 40, V{.010f, .016f, .055f}, V{.018f, .030f, .090f}, .8f, .016f); veil({{-.20f, .16f}, {-.195f, .08f}, {-.180f, .00f}, {-.170f, -.07f}}, .012f, 12, plum, wine, .8f, .18f, .014f);
    // the eyes and everything under the hood's shade
    veil({{-.105f, .325f}, {-.03f, .318f}, {.045f, .305f}}, .032f, 34, night * .8f, night, .85f); veil({{.128f, .305f}, {.165f, .290f}, {.200f, .285f}}, .024f, 26, night * .8f, night, .85f, .23f, .017f); veil({{.070f, .200f}, {.10f, .170f}, {.125f, .150f}}, .020f, 24, night * .8f, night, .8f, .23f, .016f); veil({{.05f, .14f}, {.06f, .09f}, {.07f, .03f}}, .022f, 16, night * .8f, night, .6f, .23f, .018f); veil({{.105f, .098f}, {.135f, .096f}, {.165f, .100f}}, .004f, 8, night, night, .8f, .24f, .006f); veil({{-.14f, .45f}, {-.13f, .30f}, {-.11f, .12f}, {-.10f, -.02f}}, .030f, 30, V{.008f, .030f, .060f}, V{.012f, .050f, .085f}, .75f); veil({{-.08f, .42f}, {.00f, .415f}, {.08f, .40f}}, .040f, 40, V{.014f, .070f, .20f}, V{.020f, .105f, .30f}, .7f, .225f, .034f); veil({{-.07f, .26f}, {-.05f, .20f}, {-.03f, .12f}, {.01f, .06f}}, .055f, 44, V{.012f, .050f, .17f}, V{.018f, .085f, .27f}, .7f, .225f, .038f);
    veil({{-.05f, .245f}, {-.02f, .215f}, {-.01f, .17f}}, .034f, 26, blue * .16f, blue * .24f, .10f, .23f, .03f); veil({{.080f, .250f}, {.110f, .232f}, {.128f, .222f}}, .012f, 14, blue * .8f, sky * .7f, .3f, .24f, .012f); veil({{.09f, .035f}, {.115f, .01f}, {.140f, -.01f}}, .018f, 16, blue * .6f, blue, .3f, .24f, .014f);
     veil({{.02f, .38f}, {.09f, .375f}, {.18f, .40f}}, .026f, 34, blue * .22f, sky * .24f, .15f, .235f);
    veil({{.10f, .24f}, {.15f, .20f}, {.165f, .12f}, {.15f, .04f}}, .038f, 40, V{.035f, .17f, .55f}, V{.05f, .22f, .66f}, .34f, .235f, .030f); veil({{.02f, .02f}, {.07f, -.015f}, {.13f, -.03f}}, .026f, 20, plum, night, .8f, .235f, .026f);
    // the hem, a pale thread; inside it the fire comes through
    { std::vector<V> on1, in; for (int i = 0; i <= 14; ++i) { const float u = .005f + .44f * float(i) / 14; on1.push_back(seenAt(cloth(u, .015f, .030f))); in.push_back(seenAt(cloth(u, -.035f, .012f))); } s.rim(on1, {1.f, .60f, .46f}, .26f, .0110f, 0); s.rim(in, {.30f, .62f, .92f}, .34f, .0042f, 3); } s.rim(way({{-.205f, .46f}, {-.185f, .505f}, {-.150f, .538f}, {-.090f, .562f}, {-.030f, .578f}, {.030f, .568f}, {.070f, .545f}}, .16f), {.55f, .85f, .98f}, .40f, .0036f, 4); s.rim(way({{-.20f, .53f}, {-.14f, .570f}, {-.07f, .592f}, {.00f, .598f}, {.05f, .592f}}, .08f), rose, .40f, .0050f, 3);
    shred({{-.195f, .47f}, {-.180f, .42f}, {-.165f, .36f}, {-.150f, .29f}}, .014f, 60, ember, fire, .70f); shred({{-.150f, .37f}, {-.135f, .34f}, {-.125f, .30f}}, .008f, 24, ember, fire * .7f, .4f); shred({{-.155f, .53f}, {-.130f, .505f}, {-.125f, .47f}, {-.150f, .43f}}, .012f, 60, blue, aqua, .65f); shred({{-.14f, .515f}, {-.11f, .51f}, {-.09f, .49f}}, .010f, 34, aqua, white * .8f, .55f);
    // hair and brow: strands lit from the right
    lace({{-.09f, .515f}, {-.02f, .525f}, {.06f, .510f}, {.15f, .490f}}, .024f, 60, blue, sky, .50f, .24f, .0050f); lace({{-.05f, .480f}, {.03f, .470f}, {.10f, .475f}, {.17f, .455f}}, .022f, 54, blue * .8f, sky, .50f, .26f, .0050f); lace({{.00f, .440f}, {.06f, .432f}, {.12f, .450f}, {.17f, .440f}}, .014f, 34, blue * .8f, sky * .9f, .45f, .27f, .0044f); lace({{.03f, .405f}, {.08f, .415f}, {.14f, .425f}}, .010f, 18, blue * .7f, sky * .7f, .4f, .28f, .0044f);
    // the hood's other edge: threads of light like lace
    lace({{.115f, .588f}, {.150f, .562f}, {.182f, .528f}, {.192f, .490f}, {.186f, .455f}}, .007f, 34, sky, aqua, 1.1f, .18f, .0036f); lace({{.186f, .465f}, {.178f, .425f}, {.186f, .385f}, {.204f, .355f}, {.196f, .334f}, {.172f, .345f}}, .003f, 22, aqua, white, 1.1f, .22f, .0024f); lace({{.235f, .425f}, {.242f, .38f}, {.252f, .335f}, {.245f, .30f}}, .005f, 14, aqua, white, .9f, .14f);
    lace({{.205f, .335f}, {.235f, .295f}, {.225f, .245f}, {.250f, .205f}, {.285f, .195f}, {.315f, .150f}, {.335f, .090f}, {.362f, .035f}}, .010f, 44, sky, aqua, 1.1f, .14f, .0034f); lace({{.225f, .30f}, {.262f, .27f}, {.252f, .235f}, {.28f, .21f}}, .006f, 18, aqua, white, .9f, .15f); lace({{.225f, .165f}, {.250f, .125f}, {.275f, .085f}, {.300f, .062f}}, .005f, 18, sky, aqua, 1.f, .14f); lace({{.27f, .345f}, {.29f, .35f}, {.32f, .365f}}, .003f, 8, sky, aqua, .6f, .12f, .002f); lace({{.215f, .23f}, {.240f, .18f}, {.262f, .165f}, {.300f, .13f}}, .010f, 18, blue, sky, .8f, .14f); lace({{.20f, .29f}, {.215f, .24f}, {.21f, .20f}, {.235f, .15f}}, .010f, 18, blue, sky, .7f, .14f);
    veil({{.23f, .31f}, {.26f, .24f}, {.30f, .14f}, {.34f, .04f}}, .024f, 24, blue * .7f, blue, .15f, .10f); veil({{.22f, .10f}, {.27f, .02f}, {.30f, -.05f}}, .040f, 20, plum, wine, .8f, .11f);
    // the phoenix of light: from the temple it opens like a fan
    { const V root{.192f, .450f, .21f}; const float tip[][4] = {{.300f, .600f, .418f, .600f}, {.300f, .568f, .372f, .590f}, {.330f, .520f, .402f, .536f}, {.315f, .500f, .372f, .507f}, {.330f, .486f, .390f, .496f}, {.320f, .466f, .366f, .474f}, {.340f, .446f, .424f, .457f}, {.310f, .428f, .372f, .444f}, {.270f, .422f, .318f, .428f}};
      const size_t before = s.wisp.size(); auto keep = [&] { s.glints.insert(s.glints.end(), s.wisp.begin() + long(before), s.wisp.end()); s.wisp.resize(before); };
      for (int i = 0; i < 9; ++i) for (int j = 0; j < 3; ++j) { const auto& t = tip[i]; const float up1 = 1 - float(i) / 8, f = (float(j) - 1.f) * .55f; const V to{t[2] - .040f * s.roll(), t[3] + .005f * f, .16f}, over{t[0], t[1] + .005f * f, .18f}, first1{mix(.238f, .222f, up1), mix(.440f, .545f, up1) + .008f * f, .20f}; std::vector<V> w; for (int n = 0; n <= 12; ++n) { const float u = float(n) / 12, q = 1 - u; const V b = root * (q * q * q) + first1 * (3 * q * q * u) + over * (3 * q * u * u) + to * (u * u * u); w.push_back(s.on(b.x, b.y, b.z)); }
          auto light = [](float n) { return .05f + .60f * ss(0, 7, n) * (1 - ss(6.5f, 12.5f, n)); }; for (int n = 0; n < 12; n += 2) s.stroke(w[size_t(n)], w[size_t(n + 2)], w[size_t(n + 1)] - mix(w[size_t(n)], w[size_t(n + 2)], .5f), mix(.0042f, .0014f, float(n) / 12), mix(.0042f, .0014f, float(n + 2) / 12), light(float(n)), light(float(n + 2)), mix(aqua, white, .18f * s.roll()), .10f); }
      keep(); veil({{.20f, .455f}, {.25f, .50f}, {.31f, .53f}, {.38f, .56f}}, .045f, 24, blue * .5f, blue * .8f, .05f, .15f, .030f); }
    // the dark of throat and chest
    veil({{-.09f, -.02f}, {.02f, -.06f}, {.14f, -.05f}, {.22f, -.02f}}, .045f, 40, plum, wine, .9f, .21f, .04f); veil({{-.10f, -.12f}, {.00f, -.16f}, {.10f, -.16f}}, .065f, 34, night * .8f, plum, .92f, .21f, .05f); veil({{.14f, -.10f}, {.22f, -.10f}, {.29f, -.10f}}, .055f, 40, plum, wine * 1.5f, .95f, .22f, .045f); veil({{.10f, -.18f}, {.20f, -.19f}, {.30f, -.17f}}, .045f, 24, plum, wine * 1.4f, .9f, .22f, .045f); veil({{-.08f, -.24f}, {.05f, -.24f}, {.18f, -.24f}, {.31f, -.22f}}, .040f, 40, plum, wine * 1.3f, .9f, .21f, .04f); veil({{-.17f, -.13f}, {-.17f, -.20f}, {-.15f, -.28f}}, .055f, 34, night, dusk * .8f, .85f, .20f, .04f); veil({{-.29f, -.10f}, {-.24f, -.11f}, {-.18f, -.09f}}, .030f, 24, plum, wine, .85f, .20f, .03f);
    // his right shoulder: fire above, a whirl of pale smoke in front
    auto paint = [&](std::initializer_list<std::array<float, 2>> all, float w, int n, V a, V b, float hides, float fine, float up2 = .060f) { std::vector<V> k; for (const auto& q : all) k.push_back(s.on(q[0], q[1], deepAt(q[0]) + up2)); o = {fine, .3f, .8f, .30f, .8f, .5f, hides, false, .45f, .3f, 7}; s.silk(k, {w * .5f, w, w, w * .4f}, n, a, b, 1, o); }; // soft strokes, one over the other
    veil({{-.47f, -.225f}, {-.42f, -.205f}, {-.36f, -.200f}, {-.31f, -.220f}}, .044f, 110, V{.24f, .070f, .030f}, V{.44f, .140f, .050f}, .70f, -.16f, .034f); veil({{-.46f, -.255f}, {-.38f, -.262f}, {-.30f, -.262f}}, .030f, 60, V{.030f, .020f, .060f}, V{.075f, .030f, .060f}, .70f, -.17f, .034f); // a puff in the firelight, farther off
    veil({{-.47f, -.225f}, {-.42f, -.185f}, {-.36f, -.172f}, {-.31f, -.185f}}, .026f, 44, V{.50f, .155f, .045f}, V{.80f, .30f, .100f}, .45f, -.14f, .024f); veil({{-.46f, -.245f}, {-.39f, -.235f}, {-.31f, -.245f}}, .022f, 30, V{.16f, .045f, .040f}, V{.40f, .13f, .070f}, .45f, -.13f, .024f); veil({{-.41f, -.215f}, {-.37f, -.225f}, {-.34f, -.215f}}, .012f, 16, V{.07f, .025f, .050f}, V{.12f, .040f, .055f}, .5f, -.12f, .020f);
    // the dark of it has no edge
    paint({{-.350f, -.135f}, {-.330f, -.185f}, {-.300f, -.235f}, {-.260f, -.290f}}, .030f, 60, V{.008f, .020f, .075f}, V{.016f, .050f, .16f}, .55f, .036f); paint({{-.290f, -.270f}, {-.220f, -.310f}, {-.140f, -.300f}, {-.070f, -.270f}}, .034f, 60, V{.008f, .020f, .075f}, V{.018f, .055f, .17f}, .55f, .040f); paint({{-.130f, -.160f}, {-.095f, -.200f}, {-.060f, -.250f}}, .030f, 40, V{.008f, .020f, .075f}, V{.016f, .050f, .16f}, .55f, .036f);
    paint({{-.245f, -.120f}, {-.210f, -.150f}, {-.165f, -.165f}, {-.110f, -.175f}}, .024f, 40, V{.016f, .060f, .20f}, V{.035f, .14f, .38f}, .5f, .026f); paint({{-.325f, -.125f}, {-.290f, -.165f}, {-.24f, -.200f}, {-.17f, -.215f}}, .028f, 40, V{.010f, .030f, .11f}, V{.020f, .070f, .22f}, .5f, .030f);
    paint({{-.322f, -.070f}, {-.305f, -.095f}, {-.285f, -.120f}}, .026f, 80, V{.010f, .030f, .100f}, V{.020f, .075f, .20f}, .85f, .022f);
    paint({{-.292f, -.028f}, {-.262f, -.045f}, {-.252f, -.078f}, {-.262f, -.108f}, {-.240f, -.138f}}, .021f, 90, V{.030f, .20f, .32f}, V{.10f, .46f, .55f}, .55f, .015f); paint({{-.275f, -.055f}, {-.285f, -.080f}, {-.268f, -.098f}}, .016f, 30, V{.05f, .30f, .40f}, V{.12f, .46f, .54f}, .35f, .013f);
    paint({{-.352f, -.120f}, {-.350f, -.080f}, {-.335f, -.048f}, {-.310f, -.030f}}, .012f, 50, V{.50f, .18f, .070f}, V{.92f, .46f, .26f}, .55f, .013f); paint({{-.335f, -.042f}, {-.305f, -.018f}, {-.275f, -.020f}, {-.250f, -.036f}}, .012f, 60, V{.52f, .36f, .34f}, V{.95f, .76f, .70f}, .5f, .011f);
    paint({{-.215f, -.050f}, {-.200f, -.085f}, {-.185f, -.115f}}, .014f, 20, V{.018f, .080f, .19f}, V{.040f, .20f, .36f}, .45f, .016f, .03f); paint({{-.205f, -.105f}, {-.185f, -.140f}}, .012f, 16, V{.10f, .030f, .030f}, V{.20f, .060f, .040f}, .6f, .016f);
    // light on the clouds below: wide and dim first, then the crests, which break into fine smoke
    auto crest = [&](std::initializer_list<std::array<float, 2>> all, float w, int n, V a, V b, float bright, float z = .23f) { // a cloud's lit edge: soft light spilling down from a finer, brighter line
        (void)n; s.band(way(all, z), {w * .5f, w * 1.1f, w * 1.1f, w * .4f}, {.05f, 1.15f * bright, 1.15f * bright, .05f}, mix(night, a, .12f), b * .95f, up, .55f, 10, .95f, .6f, .27f + w * 9); };
    veil({{-.13f, -.31f}, {-.02f, -.36f}, {.10f, -.33f}, {.18f, -.38f}}, .040f, 40, blue * .55f, blue, .25f, .22f, .045f); veil({{-.24f, -.40f}, {-.14f, -.41f}, {.00f, -.42f}, {.16f, -.42f}}, .024f, 34, blue * .45f, blue * .8f, .15f, .22f, .036f); veil({{.14f, -.265f}, {.22f, -.265f}, {.32f, -.27f}}, .020f, 24, dusk, blue * .55f, .15f, .22f, .034f); veil({{.325f, -.04f}, {.340f, -.12f}, {.330f, -.20f}, {.340f, -.28f}}, .014f, 24, dusk, blue * .9f, .15f, .15f, .026f);
    crest({{-.125f, -.290f}, {-.095f, -.315f}, {-.060f, -.335f}, {-.025f, -.330f}, {.015f, -.338f}, {.050f, -.355f}}, .034f, 100, blue, aqua, 1.f); crest({{-.050f, -.352f}, {-.02f, -.370f}, {.02f, -.378f}, {.048f, -.355f}}, .018f, 70, sky, white, .8f, .24f); crest({{.005f, -.300f}, {.035f, -.270f}, {.065f, -.265f}, {.095f, -.285f}, {.115f, -.315f}}, .030f, 70, blue * .8f, sky, .75f); crest({{.045f, -.335f}, {.09f, -.325f}, {.135f, -.340f}, {.165f, -.375f}, {.185f, -.42f}}, .030f, 70, blue * .8f, sky, .75f); crest({{-.225f, -.405f}, {-.175f, -.385f}, {-.12f, -.395f}, {-.075f, -.415f}}, .024f, 70, blue, aqua, .8f); crest({{.00f, -.405f}, {.06f, -.410f}, {.13f, -.425f}}, .024f, 40, blue * .8f, sky, .6f);
    crest({{.315f, -.325f}, {.340f, -.300f}, {.370f, -.305f}, {.390f, -.335f}, {.402f, -.380f}}, .028f, 90, sky * .7f, aqua, .95f, .15f); crest({{.35f, -.33f}, {.370f, -.35f}, {.385f, -.385f}}, .018f, 50, sky, white, .6f, .16f); crest({{.360f, -.045f}, {.380f, -.060f}, {.400f, -.085f}, {.415f, -.115f}}, .024f, 70, sky, white, .85f, .11f); crest({{.345f, -.115f}, {.36f, -.135f}, {.37f, -.155f}}, .014f, 30, blue, aqua, .6f, .11f); crest({{.16f, -.258f}, {.22f, -.252f}, {.29f, -.250f}}, .016f, 40, dusk, blue, .5f);
    shred({{.185f, -.02f}, {.180f, .02f}, {.195f, .055f}}, .005f, 34, sky * .8f, aqua, .55f); shred({{.15f, -.11f}, {.14f, -.135f}, {.15f, -.155f}}, .006f, 26, blue, aqua * .8f, .45f);
    return s;
}
Plan relief() // the phoenix of a temple wall made of dark, clear cloud: a ring of cloud over its back, a crested head bowed in it, long feathers, bands that end in curls; light comes from behind and shows only at the edges
{   // traced on the recording's second 207.5 (a unit is 805 of its points); blue light at its left and above, rose at its right
    Plan s; s.cx = s.cy = 0; s.unitLong = 1; s.flip = false; s.cool = {-.80f, .56f, .20f}; s.warm = {.86f, -.32f, .30f}; s.look = {9.627f, .4508f, .3736f};
    struct At { float x, y, r; }; const V night{.010f, .013f, .052f}, plum{.026f, .010f, .050f}, wine{.058f, .012f, .048f}, dusk{.030f, .050f, .16f}, steel{.035f, .13f, .30f}, blue{.03f, .30f, .95f}, cyan{.035f, .62f, 1.30f}, white{.55f, .90f, 1.05f}, rose{.95f, .44f, .27f}, pale{1.0f, .70f, .56f}, umber0{.055f, .020f, .050f};
    Plan::Silk o; auto way = [&](std::initializer_list<std::array<float, 2>> all, float z) { std::vector<V> w; for (const auto& a : all) w.push_back(s.on(a[0], a[1], z)); return w; };
    float fat = 1, rough = 1, glow = 1;
    // A limb: a dark, clear body of cloud between two edges; where an edge looks towards a light it shines. `cold`, `warm`: how much of each light it gets. `inner`: lines that run along in it.
    auto limb = [&](std::initializer_list<At> all, float z, V a, V b, float cold, float warm, float hides = .86f, int inner = 3, float ends = .35f) {
        std::vector<V> p; std::vector<float> r; for (const At& q : all) { p.push_back({q.x, q.y, 0}); r.push_back(q.r * fat); }
        const int n = std::max(8, int(p.size() - 1) * 3); std::vector<V> mid, side; std::vector<float> wide; auto rad = [&](float t) { const float at = clamp1(t) * float(r.size() - 1); const size_t k = std::min(r.size() - 2, size_t(at)); return mix(r[k], r[k + 1], ss(0, 1, at - float(k))) * mix(ends, 1.f, std::sqrt(std::min(1.f, 7 * std::min(t, 1 - t)))); };
        for (int i = 0; i <= n; ++i) { const float t = float(i) / float(n); mid.push_back(along(p, t)); wide.push_back(rad(t)); }
        for (int i = 0; i <= n; ++i) { const V d = unit(mid[size_t(std::min(n, i + 1))] - mid[size_t(std::max(0, i - 1))]); side.push_back({-d.y, d.x, 0}); }
        { std::vector<V> line; std::vector<float> thick; for (int i = 0; i <= n; ++i) { const V& q = mid[size_t(i)]; line.push_back(s.on(q.x, q.y, z)); thick.push_back(wide[size_t(i)] * .92f * (1 - z / s.look.x)); } s.heat = clamp1(.15f + warm); s.cold = clamp1(.25f + cold); s.rope(line, thick, rough > .9f ? .55f : .30f, 1.1f); }
        const float turn = s.roll() * 6, chance = s.roll(); auto at = [&](int i, float u) { // its edges billow, each by itself
            const float x = float(i) * .9f, e = u > 0 ? 2.1f : 0.f, w = wide[size_t(i)], big = (.10f * std::sin(x + turn + e) + .09f * std::sin(x * 2.3f + turn * 2 + e * 3) + .06f * std::sin(x * 4.1f + turn * 3 + e)) * rough; const V q = mid[size_t(i)] + side[size_t(i)] * (u * w * (1 + big) + .05f * w * std::sin(x * .7f + turn * 5)); return s.on(q.x, q.y, z); };
        std::vector<V> line(mid.size()); std::vector<float> thick(mid.size()), light(mid.size());
        for (int k = 0; k < 5; ++k) { const float u = (float(k) - 2) * .36f, c = .5f + .5f * std::sin(float(k) * 1.9f + turn); for (int i = 0; i <= n; ++i) { line[size_t(i)] = at(i, u); thick[size_t(i)] = wide[size_t(i)] * .46f; light[size_t(i)] = std::min(1.f, .35f + 5 * std::min(float(i), float(n - i)) / float(n)); } s.chain(line, thick, light, [&](float t) { const size_t i = size_t(clamp1(t) * float(n)); const V m = side[i]; const float round = u * 1.1f, face = round * (-m.x * .82f + m.y * .57f), away = round * (m.x * .90f - m.y * .25f); return mix(a, b, clamp1(c + .4f * std::sin(t * 9 + turn + float(k)))) * 1.15f + blue * (.24f * cold * ss(.15f, .80f, face)) + V{.50f, .19f, .13f} * (.80f * warm * ss(.05f, .75f, away)); }, std::min(.99f, hides), .62f, 10, u * .05f, chance); }
        for (int k = 0; k < inner; ++k) { const float u0 = mix(-.66f, .66f, (float(k) + .2f + .6f * s.roll()) / float(inner)), from = .30f * s.roll(), to = 1 - .30f * s.roll(), drift = .3f * (s.roll() - .5f); for (int i = 0; i <= n; ++i) { const float t = float(i) / float(n); line[size_t(i)] = at(i, u0 + drift * std::sin(t * 5 + turn)); thick[size_t(i)] = std::max(.0018f, wide[size_t(i)] * .17f); light[size_t(i)] = .60f * ss(from, from + .3f, t) * (1 - ss(to - .3f, to, t)); } const V c = mix(steel, wine * 1.9f, clamp1(.5f + warm * .5f - cold * .5f + .4f * u0)); s.chain(line, thick, light, [&](float) { return c; }, .20f, .7f, 14); }
        for (float e : {-1.f, 1.f}) {
            std::vector<float> c(mid.size()), w(mid.size()), all(mid.size()); float most = 0;
            for (int i = 0; i <= n; ++i) { const V m = side[size_t(i)] * e; const float facing = -m.x * .82f + m.y * .57f, t = float(i) / float(n), k = (.72f + .30f * std::sin(t * 17 + turn * 3) * std::sin(t * 7 + turn)) * std::min(1.f, 5 * std::min(t + .03f, 1.03f - t)); c[size_t(i)] = k * cold * ss(-.05f, .75f, facing); w[size_t(i)] = k * warm * ss(.0f, .8f, -facing * .9f + .12f); all[size_t(i)] = c[size_t(i)] + w[size_t(i)]; most = std::max(most, all[size_t(i)]); }
            if (most < .06f) continue; auto tone = [&](float t) { const size_t i = size_t(std::min(float(n), t * float(n) + .5f)); return (cyan * c[i] + rose * w[i]) * (1 / std::max(.02f, all[i])); }; auto draw = [&](float u, float r, float b, float hide, float cloud, const std::function<V(float)>& col, float grain) { for (int i = 0; i <= n; ++i) { line[size_t(i)] = at(i, e * u); thick[size_t(i)] = r * (.75f + .5f * std::min(1.f, wide[size_t(i)] / .03f)); light[size_t(i)] = all[size_t(i)] * b; } s.chain(line, thick, light, col, hide, cloud, grain); };
            draw(.95f, .0068f, 1.10f * glow, .10f, .75f, tone, 16); draw(.76f, .0130f, .42f * glow, 0, .8f, tone, 11); draw(1.06f, .026f, .34f * glow, 0, 0, [&](float t) { return mix(tone(t), blue, .4f); }, 8); draw(.98f, .0026f, .42f * glow, 0, .4f, [&](float t) { const size_t i = size_t(std::min(float(n), t * float(n) + .5f)); return (white * c[i] + pale * w[i]) * (1 / std::max(.02f, all[i])); }, 30);
        }
    };
    auto shine = [&](std::initializer_list<std::array<float, 2>> all, float z, V c, float bright, float fine = .0034f) { s.rim(way(all, z), c, bright, fine, 6); };
    auto lump = [&](float x, float y, float a, float b, int n, V dark, V lit, float hides = .8f, float z = .03f, float grain = 14) { s.smoke(s.on(x, y, z), a, b, n, dark, lit, {-.8f, .55f, 0}, 1, hides, false, grain, .85f); };
    // the ring: thick, cloudy at its back, thin and bright where it closes behind the head
    limb({{.05f, .715f, .016f}, {.12f, .695f, .020f}, {.18f, .650f, .022f}, {.225f, .590f, .022f}, {.260f, .525f, .018f}, {.275f, .465f, .012f}, {.270f, .425f, .006f}}, -.03f, dusk, steel * 1.3f, 1.05f, .10f, .55f, 3); shine({{.14f, .70f}, {.20f, .655f}, {.25f, .59f}, {.28f, .52f}, {.28f, .46f}}, -.02f, cyan, .8f);
    limb({{-.245f, -.07f, .030f}, {-.265f, .03f, .052f}, {-.300f, .13f, .068f}, {-.345f, .23f, .080f}, {-.370f, .33f, .076f}, {-.372f, .43f, .066f}, {-.330f, .54f, .056f}, {-.250f, .625f, .046f}, {-.150f, .675f, .034f}, {-.040f, .705f, .024f}, {.070f, .708f, .018f}}, -.02f, night, plum, 1.15f, .02f, .92f, 2, .6f);
    for (int i = 0; i < 26; ++i) { const float t = (float(i) + s.roll()) / 26; const V q = along({{-.29f, -.03f}, {-.32f, .10f}, {-.38f, .20f}, {-.425f, .32f}, {-.425f, .43f}, {-.375f, .54f}, {-.29f, .63f}, {-.17f, .69f}, {-.03f, .725f}}, t); lump(q.x + .018f, q.y - .010f, .030f + .014f * s.roll(), .024f + .010f * s.roll(), 4, night * 1.3f, steel * 1.1f, .55f, -.01f, 18); if (i % 2 == 0) s.stroke(s.on(q.x - .004f, q.y - .02f, 0), s.on(q.x + .004f + .012f * t, q.y + .02f, 0), V{-.008f, .004f, 0}, .0048f, .0030f, .8f, .5f, cyan, .1f, .8f, 20); }
    // strands inside it
    limb({{-.255f, .550f, .018f}, {-.262f, .470f, .026f}, {-.245f, .390f, .028f}, {-.200f, .335f, .024f}, {-.140f, .300f, .014f}}, .0f, night, plum, .45f, .0f, .88f, 2); shine({{-.235f, .515f}, {-.232f, .455f}, {-.220f, .400f}, {-.200f, .365f}}, .01f, cyan, .42f); shine({{-.310f, .470f}, {-.298f, .420f}, {-.285f, .370f}, {-.262f, .335f}}, .01f, cyan, .32f, .0028f);
    limb({{-.340f, .300f, .030f}, {-.290f, .220f, .042f}, {-.235f, .140f, .044f}, {-.190f, .060f, .040f}, {-.160f, -.010f, .030f}}, .005f, plum, dusk * .8f, .25f, .0f, .88f, 1); limb({{-.260f, .330f, .018f}, {-.220f, .250f, .030f}, {-.190f, .180f, .030f}, {-.160f, .110f, .022f}}, .01f, night, plum, .22f, .0f, .85f, 1);
    // what the bands lie on: dark, and clear in places
    for (const auto& d : {std::array<float, 5>{-.13f, .13f, .17f, .15f, .93f}, {.02f, .02f, .14f, .10f, .90f}, {-.13f, -.04f, .13f, .11f, .95f}, {-.02f, -.05f, .10f, .07f, .85f}, {.17f, .05f, .10f, .13f, .45f}, {.16f, -.09f, .10f, .07f, .35f}}) s.smoke(s.on(d[0], d[1], .0f), d[2], d[3], 7, plum, dusk * .7f, {-.8f, .55f, 0}, 1, d[4], false, 8, .4f);
    for (int i = 0; i < 22; ++i) { const float u = s.roll(), w = s.roll(); const V q = along({{-.24f, .00f}, {-.27f, .10f}, {-.31f, .20f}, {-.345f, .32f}, {-.345f, .44f}, {-.30f, .55f}, {-.21f, .64f}}, u); lump(q.x + .10f * (w - .35f) * (1 - .6f * u), q.y, .030f + .022f * s.roll(), .020f + .014f * s.roll(), 3, night, mix(steel * .8f, steel * 1.7f, s.roll()), .60f, .012f, 14); }
    for (int i = 0; i < 9; ++i) lump(-.20f + .13f * s.roll(), .02f + .24f * s.roll(), .034f + .018f * s.roll(), .022f + .012f * s.roll(), 3, plum, steel * (.6f + .8f * s.roll()), .55f, .03f, 14);
    // between breast and tail the sky shows through a thin blue veil
    { o = {.030f, .4f, .8f, .4f, .9f, .5f, .35f, false, .6f, .5f, 9}; s.silk(way({{.06f, -.06f}, {.06f, -.15f}, {.03f, -.24f}, {-.02f, -.32f}}, .02f), {.06f, .07f, .05f, .03f}, 40, dusk * 1.2f, V{.06f, .16f, .55f}, .8f, o); }
    limb({{.010f, -.050f, .020f}, {.030f, -.100f, .030f}, {.070f, -.120f, .026f}, {.120f, -.115f, .018f}, {.170f, -.090f, .010f}}, .03f, dusk, umber0, .35f, .45f, .85f, 1); limb({{-.030f, -.260f, .012f}, {-.045f, -.300f, .024f}, {-.040f, -.340f, .030f}, {-.010f, -.375f, .020f}}, .02f, plum, dusk, .35f, .15f, .9f, 1);
    // neck and head: the beak to the left, the crest trailing right to the ring
    limb({{.075f, .480f, .050f}, {.058f, .410f, .058f}, {.060f, .340f, .060f}, {.080f, .270f, .058f}, {.115f, .205f, .052f}, {.160f, .145f, .044f}, {.195f, .085f, .030f}}, .02f, night, steel * .45f, 1.f, .42f, .95f, 2, .8f); shine({{.010f, .465f}, {-.002f, .400f}, {.002f, .335f}, {.022f, .275f}, {.050f, .235f}}, .03f, cyan, .65f, .0044f);
    limb({{-.120f, .532f, .010f}, {-.080f, .532f, .034f}, {-.020f, .528f, .048f}, {.050f, .512f, .052f}, {.120f, .492f, .046f}, {.190f, .468f, .036f}, {.245f, .448f, .022f}, {.285f, .432f, .008f}}, .03f, night, plum, .75f, .20f, .96f, 3, .8f);
    limb({{.110f, .420f, .014f}, {.170f, .412f, .018f}, {.230f, .405f, .014f}, {.275f, .400f, .006f}}, .03f, plum, wine, .12f, .55f, .85f, 1); limb({{.165f, .325f, .006f}, {.200f, .345f, .012f}, {.240f, .380f, .010f}, {.262f, .400f, .005f}}, .03f, wine, dusk, .15f, .55f, .55f, 1);
    shine({{-.128f, .540f}, {-.098f, .562f}, {-.070f, .580f}, {-.040f, .578f}, {-.010f, .574f}, {.030f, .572f}, {.060f, .558f}, {.110f, .562f}, {.170f, .552f}}, .04f, cyan, .95f, .0040f); shine({{-.128f, .530f}, {-.095f, .508f}, {-.060f, .480f}, {-.030f, .468f}, {.000f, .480f}}, .04f, cyan, .60f, .0034f); lump(-.085f, .555f, .024f, .014f, 4, night, steel * 1.4f, .8f, .04f); lump(-.045f, .567f, .026f, .014f, 4, night, steel * 1.2f, .8f, .04f); lump(.005f, .565f, .028f, .012f, 4, night, steel, .8f, .04f); lump(.240f, .447f, .020f, .014f, 5, steel, steel * 2.2f, .6f, .05f);
    // the long feathers of its shoulder
    limb({{-.115f, .300f, .012f}, {-.095f, .240f, .040f}, {-.060f, .170f, .048f}, {-.005f, .100f, .042f}, {.050f, .045f, .026f}}, .035f, night * 1.4f, steel * .55f, .75f, .10f, .90f, 2); shine({{-.185f, .165f}, {-.178f, .205f}, {-.145f, .240f}, {-.130f, .275f}, {-.120f, .305f}, {-.090f, .312f}, {-.060f, .298f}}, .045f, cyan, .70f, .0036f);
    limb({{-.055f, .285f, .010f}, {-.015f, .235f, .032f}, {.035f, .165f, .038f}, {.090f, .100f, .030f}, {.130f, .045f, .016f}}, .04f, night, dusk * .8f, .60f, .15f, .90f, 2); limb({{-.170f, .185f, .012f}, {-.155f, .120f, .034f}, {-.105f, .060f, .038f}, {-.040f, .015f, .028f}, {.010f, -.015f, .012f}}, .04f, plum, steel * .4f, .55f, .08f, .90f, 2); limb({{.040f, .215f, .008f}, {.085f, .165f, .022f}, {.130f, .110f, .024f}, {.165f, .050f, .016f}}, .045f, plum, wine * .8f, .25f, .45f, .88f, 2);
    lump(-.040f, .112f, .018f, .010f, 5, steel, V{.10f, .45f, .60f}, .7f, .06f); lump(.095f, .110f, .022f, .012f, 4, plum, wine * 3, .7f, .06f); lump(.020f, .210f, .022f, .030f, 4, night, steel * 1.1f, .7f, .05f); lump(.000f, .040f, .034f, .012f, 5, dusk, V{.08f, .38f, .66f}, .6f, .06f); lump(-.110f, .030f, .040f, .022f, 6, dusk, steel * 1.7f, .7f, .06f);
    fat = 1.35f; // the bands of its breast, one over the other, each ending in a curl
    const V umber{.055f, .020f, .050f};
    limb({{.150f, .185f, .010f}, {.195f, .150f, .020f}, {.225f, .095f, .022f}, {.220f, .035f, .020f}, {.180f, -.010f, .018f}, {.125f, -.030f, .012f}}, .05f, plum, umber, .18f, .60f, .90f, 2); limb({{.060f, .090f, .008f}, {.085f, .045f, .018f}, {.070f, .005f, .016f}, {.050f, -.010f, .008f}}, .05f, wine, umber * 1.5f, .10f, .55f, .85f, 1); limb({{.175f, .110f, .008f}, {.190f, .060f, .014f}, {.175f, .010f, .012f}, {.195f, -.030f, .010f}}, .055f, plum, umber, .12f, .60f, .85f, 1);
    limb({{.235f, .200f, .016f}, {.268f, .165f, .022f}, {.300f, .105f, .023f}, {.302f, .040f, .022f}, {.282f, -.020f, .022f}, {.240f, -.065f, .021f}, {.175f, -.090f, .018f}, {.110f, -.100f, .014f}, {.050f, -.105f, .008f}}, .055f, plum, umber, .22f, .65f, .92f, 3); limb({{.270f, .080f, .010f}, {.262f, .025f, .016f}, {.250f, -.035f, .016f}, {.262f, -.085f, .012f}}, .06f, dusk, umber, .20f, .60f, .85f, 2);
    limb({{.218f, .195f, .012f}, {.240f, .228f, .020f}, {.280f, .236f, .022f}, {.312f, .205f, .020f}, {.330f, .150f, .020f}, {.365f, .090f, .020f}, {.388f, .020f, .020f}, {.372f, -.040f, .020f}, {.330f, -.085f, .018f}, {.270f, -.120f, .014f}}, .06f, night * 1.4f, umber, .60f, .70f, .92f, 3); limb({{.318f, .188f, .010f}, {.350f, .182f, .014f}, {.362f, .150f, .014f}, {.342f, .128f, .010f}}, .065f, plum, umber, .25f, .60f, .88f, 1); limb({{.355f, .150f, .008f}, {.385f, .142f, .010f}, {.388f, .118f, .008f}}, .065f, umber, umber, .1f, .7f, .8f, 1);
    limb({{.115f, .075f, .010f}, {.150f, .040f, .016f}, {.150f, -.010f, .016f}, {.110f, -.055f, .014f}, {.055f, -.070f, .010f}}, .062f, plum, umber, .15f, .55f, .9f, 1); limb({{.205f, .000f, .010f}, {.225f, -.050f, .015f}, {.210f, -.100f, .015f}, {.165f, -.170f, .014f}, {.120f, -.185f, .010f}}, .066f, plum, umber, .12f, .65f, .9f, 1); limb({{.330f, .020f, .010f}, {.335f, -.040f, .015f}, {.300f, -.095f, .016f}, {.240f, -.150f, .015f}, {.190f, -.185f, .010f}}, .066f, plum, umber, .15f, .65f, .9f, 1);
    shine({{.230f, .232f}, {.255f, .250f}, {.285f, .252f}, {.310f, .238f}}, .07f, white * .8f, .55f, .0050f);
    limb({{.100f, -.045f, .008f}, {.130f, -.110f, .016f}, {.160f, -.130f, .016f}, {.205f, -.110f, .014f}, {.250f, -.095f, .010f}}, .06f, plum, umber, .10f, .65f, .88f, 2); limb({{.100f, -.140f, .008f}, {.150f, -.155f, .014f}, {.200f, -.135f, .014f}, {.230f, -.100f, .010f}}, .065f, plum, umber, .10f, .70f, .85f, 1);
    limb({{.402f, -.050f, .010f}, {.392f, -.100f, .018f}, {.350f, -.150f, .021f}, {.290f, -.190f, .021f}, {.225f, -.225f, .019f}, {.160f, -.262f, .016f}, {.100f, -.290f, .013f}, {.052f, -.305f, .010f}, {.045f, -.335f, .010f}, {.062f, -.370f, .010f}}, .07f, umber, wine * 1.4f, .25f, 1.f, .92f, 3);
    limb({{.055f, -.322f, .008f}, {.095f, -.322f, .016f}, {.130f, -.350f, .017f}, {.128f, -.392f, .015f}, {.095f, -.405f, .012f}, {.072f, -.380f, .009f}, {.088f, -.358f, .006f}}, .075f, wine, umber, .10f, .95f, .90f, 1);
    limb({{.300f, -.170f, .010f}, {.262f, -.225f, .020f}, {.246f, -.285f, .023f}, {.248f, -.340f, .024f}, {.272f, -.378f, .022f}, {.304f, -.375f, .017f}, {.312f, -.345f, .010f}}, .075f, umber, wine * 1.3f, .20f, 1.f, .90f, 3); shine({{.225f, -.375f}, {.250f, -.402f}, {.285f, -.402f}, {.312f, -.385f}}, .08f, pale, .55f, .0046f); shine({{.405f, -.060f}, {.398f, -.115f}, {.360f, -.165f}, {.300f, -.205f}, {.270f, -.245f}}, .08f, pale, .40f, .0050f); shine({{.385f, .110f}, {.402f, .060f}, {.408f, .010f}, {.400f, -.025f}}, .07f, pale, .45f, .0044f);
    fat = 1.05f; rough = .4f; // the wing below: nine broad feathers, clouds where they start
    const float tip[][3] = {{-.075f, -.250f, .020f}, {-.140f, -.305f, .024f}, {-.200f, -.340f, .025f}, {-.260f, -.355f, .025f}, {-.300f, -.345f, .024f}, {-.338f, -.325f, .023f}, {-.360f, -.290f, .022f}, {-.372f, -.255f, .021f}, {-.400f, -.205f, .019f}};
    for (int i = 0; i < 9; ++i) { const float t = float(i) / 8, x0 = mix(-.015f, -.195f, t), y0 = mix(-.060f, -.085f, t), x1 = tip[i][0], y1 = tip[i][1], r = tip[i][2], b = mix(-.012f, .016f, t); const At a{x0, y0, r * .8f}, c{mix(x0, x1, .35f) + b, mix(y0, y1, .35f) + b * .6f, r * 1.1f}, d{mix(x0, x1, .72f) + b * .8f, mix(y0, y1, .72f) + b * .5f, r}, e{x1, y1, r * .45f}; limb({a, c, d, e}, .05f + .002f * float(i), mix(wine, plum, t), mix(umber, night, t), mix(.05f, .95f, t * t), mix(.09f, .02f, t), .96f, 2, .5f); }
    shine({{-.262f, -.088f}, {-.300f, -.130f}, {-.345f, -.175f}, {-.402f, -.208f}}, .075f, cyan, .95f, .0052f); shine({{-.345f, -.262f}, {-.372f, -.272f}, {-.350f, -.292f}}, .075f, cyan, .5f, .0036f); shine({{-.325f, -.325f}, {-.345f, -.335f}, {-.315f, -.342f}}, .075f, cyan, .6f, .0040f);
    for (int i = 0; i < 12; ++i) { const float g = 6.2832f * s.roll(), q = std::sqrt(s.roll()); lump(-.165f + .075f * q * std::cos(g), -.015f + .080f * q * std::sin(g), .034f + .020f * s.roll(), .022f + .012f * s.roll(), 3, night * 1.6f, mix(steel * .9f, V{.07f, .28f, .38f}, s.roll()), .7f, .075f, 13); }
    o = {.006f, .8f, 1.8f, .10f, .30f, .7f, .35f, false, .9f, .4f, 20}; s.silk(way({{-.22f, .05f}, {-.18f, .00f}, {-.15f, -.06f}, {-.15f, -.13f}}, .08f), {.04f, .06f, .05f, .02f}, 46, steel, V{.24f, .64f, .76f}, .65f, o); s.silk(way({{-.12f, .06f}, {-.13f, .00f}, {-.17f, -.07f}}, .08f), {.03f, .05f, .03f}, 24, steel, V{.16f, .52f, .66f}, .5f, o);
    fat = 1; rough = .7f; // the tail: a heavy curl, a thinner one in it
    limb({{-.040f, -.300f, .014f}, {-.066f, -.350f, .036f}, {-.074f, -.420f, .050f}, {-.060f, -.495f, .056f}, {-.012f, -.555f, .054f}, {.055f, -.600f, .050f}, {.120f, -.645f, .048f}, {.170f, -.685f, .040f}, {.196f, -.722f, .018f}}, .02f, wine, wine * 1.5f, .85f, .05f, .94f, 5, .5f); shine({{-.080f, -.312f}, {-.104f, -.360f}, {-.124f, -.420f}, {-.120f, -.480f}, {-.094f, -.535f}}, .03f, mix(cyan, white, .4f), .80f, .0058f);
    limb({{.012f, -.330f, .012f}, {.018f, -.390f, .024f}, {.040f, -.445f, .023f}, {.085f, -.485f, .017f}, {.135f, -.505f, .007f}}, .04f, plum, dusk * .8f, .55f, .20f, .88f, 2); limb({{.030f, -.495f, .010f}, {.090f, -.535f, .018f}, {.150f, -.580f, .021f}, {.200f, -.632f, .022f}, {.222f, -.690f, .018f}, {.208f, -.738f, .008f}}, .035f, dusk, steel * .6f, .30f, .0f, .60f, 2); shine({{.040f, -.488f}, {.100f, -.525f}, {.165f, -.568f}, {.215f, -.620f}, {.238f, -.680f}, {.225f, -.730f}, {.200f, -.742f}}, .045f, V{.22f, .48f, 1.05f}, .75f, .0056f); limb({{.040f, -.655f, .008f}, {.070f, -.645f, .013f}, {.105f, -.655f, .013f}, {.130f, -.682f, .008f}}, .045f, dusk, steel, .55f, .10f, .7f, 1);
    lump(-.080f, -.310f, .016f, .014f, 5, steel, V{.14f, .60f, .85f}, .7f, .05f);
    s.behind = s.wisp; s.wisp.clear(); s.lo = {-.02f, -.02f, -.02f}; s.hi = {.02f, .02f, .02f}; // nothing solid here
    return s;
}
Plan pair() // the two of the beginning, seen from behind and close together: a pale one and a dark one, a wing each, a cloth blown round their hips
{   // measured on the recording's second 224.3 (a unit is 1228 of its points); how deep things are from the way they move while the two tip back, until 226
    Plan s; s.cx = s.cy = 0; s.unitLong = 1; s.flip = false; s.burns = .5f; s.cool = {-.72f, .46f, .52f}; s.warm = {.84f, -.10f, .53f}; s.look = {5.40f, .4775f, .3280f};
    auto ball = [&](float x, float y, float z, float a, float b, float c, float turn = 0) { s.ball(x, y, z, a, b, c, turn); };
    auto kindle = [&](size_t from, float g) { for (size_t i = from; i < s.part.size(); ++i) s.part[i].glow = g; }; auto have = [&] { return s.part.size(); }; // how much of the fire below gets to a part
    typedef std::initializer_list<std::array<float, 5>> Limb; auto limb = [&](Limb all, float folds = 0, float fine = 20) { s.limb({all.begin(), all.end()}, folds, fine); };
    s.fray = 0; size_t from = have();
    // Head, turned away from us to the right; the hair combed back tightly into a tail at the left
    s.soft = .012f; s.cold = 1; s.heat = 1.25f; ball(-.012f, .179f, .025f, .042f, .049f, .047f, .1f); ball(.007f, .149f, .031f, .027f, .029f, .034f); s.soft = .006f; ball(-.018f, .160f, .066f, .006f, .012f, .006f, .25f); s.soft = .012f; ball(-.040f, .192f, .012f, .038f, .034f, .036f, -.3f);
    s.heat = .5f; s.blade({-.052f, .190f, .012f}, {-.128f, .180f, .010f}, {0, 0, 1}, .021f, .012f, .010f); s.soft = .018f; s.bone({-.066f, .165f, .010f}, {-.112f, .152f, .012f}, .010f, .006f);
    s.heat = 1; s.soft = .014f; s.bone({-.022f, .150f, .018f}, {-.045f, .100f, .018f}, .027f, .034f); s.heat = .4f; s.soft = .010f; s.bend({-.052f, .185f, .034f}, {-.064f, .140f, .042f}, {-.122f, .096f, .030f}, .010f, .012f); s.bend({-.040f, .155f, .046f}, {-.050f, .125f, .048f}, {-.094f, .098f, .044f}, .008f, .010f); s.heat = 1; s.bend({-.022f, .135f, .046f}, {-.014f, .122f, .046f}, {-.004f, .118f, .036f}, .009f, .007f);
    // the pale one's shoulder, its blade towards us, and the arm hanging down to the cloth
    s.soft = .016f; s.cold = 1.05f; s.heat = .8f; ball(-.072f, .082f, .044f, .050f, .034f, .040f, -.25f); s.cold = .30f; s.heat = 1.6f; ball(-.044f, .036f, .046f, .040f, .046f, .032f, .15f);
    s.cold = 1; s.heat = 1; s.soft = .014f; limb({{-.094f, .066f, .054f, .037f, .2f}, {-.120f, .020f, .060f, .033f, .3f}, {-.136f, -.030f, .064f, .027f, .3f}, {-.136f, -.075f, .068f, .027f, .25f}, {-.133f, -.120f, .075f, .0225f, .2f}, {-.131f, -.160f, .083f, .0165f, .2f}}); s.soft = .007f; ball(-.131f, -.181f, .089f, .018f, .022f, .012f); s.bone({-.118f, -.172f, .096f}, {-.113f, -.196f, .102f}, .0060f, .0042f); for (int k = 0; k < 4; ++k) { const float x = -.146f + .0095f * float(k); s.bone({x, -.190f, .092f}, {x - .003f, -.214f + .003f * float(k), .094f}, .0054f, .0036f); }
    // the dark one: a back in a close vest, long folds in it, in the shade under the other's arm; an arm that catches both lights
    s.soft = .024f; s.cold = .60f; s.heat = .05f; ball(.004f, .040f, -.014f, .086f, .080f, .052f); ball(-.022f, -.050f, -.010f, .080f, .070f, .048f); s.soft = .010f; s.cold = .75f; s.bend({.020f, .108f, .030f}, {.044f, .060f, .048f}, {.070f, -.020f, .036f}, .011f, .014f); s.bend({-.002f, .096f, .034f}, {.018f, .040f, .050f}, {.040f, -.030f, .044f}, .010f, .012f); s.cold = .62f; s.bend({-.020f, .000f, .036f}, {-.050f, -.040f, .046f}, {-.080f, -.100f, .040f}, .012f, .014f); s.bend({.000f, .010f, .040f}, {.000f, -.030f, .050f}, {-.010f, -.060f, .048f}, .010f, .012f);
    s.soft = .014f; s.cold = 1; s.heat = 1.3f; s.bend({.006f, .110f, .016f}, {.040f, .108f, .030f}, {.074f, .068f, .036f}, .020f, .029f); limb({{.074f, .066f, .036f, .029f, .1f}, {.100f, .024f, .042f, .0315f, .15f}, {.124f, -.022f, .046f, .0275f, .15f}, {.133f, -.064f, .049f, .0255f, .1f}, {.141f, -.108f, .054f, .0200f, .1f}, {.147f, -.142f, .058f, .0140f, .1f}}); s.soft = .006f; ball(.149f, -.156f, .060f, .0135f, .018f, .0105f, .2f); s.bone({.144f, -.166f, .062f}, {.142f, -.194f, .062f}, .0066f, .0038f); s.bone({.153f, -.162f, .060f}, {.152f, -.184f, .060f}, .0056f, .0036f); s.bone({.139f, -.150f, .066f}, {.134f, -.170f, .070f}, .0052f, .0034f);
    // legs in wide soft cloth with a few large folds, open at the foot; the fire under the skirt lights their tops
    s.lumps = .0060f; s.cold = .95f; s.heat = 1; s.soft = .022f; limb({{-.060f, -.225f, -.034f, .036f, .9f}, {-.074f, -.300f, -.024f, .034f, .7f}, {-.084f, -.350f, -.010f, .034f, .25f}, {-.082f, -.400f, .002f, .037f, .15f}, {-.074f, -.435f, .010f, .037f, .15f}, {-.080f, -.480f, .012f, .035f, .25f}}, .0095f, 16);
    s.cold = .60f; s.heat = .72f; s.soft = .020f; limb({{-.082f, -.470f, .010f, .034f, .2f}, {-.096f, -.560f, .010f, .033f, .3f}, {-.108f, -.655f, .010f, .028f, .3f}}, .0085f, 15); limb({{-.078f, -.480f, .012f, .032f, .2f}, {-.072f, -.560f, .010f, .033f, .3f}, {-.054f, -.650f, .006f, .028f, .3f}}, .0085f, 17); s.soft = .010f; s.cutBall(-.080f, -.728f, .008f, .130f, .056f, .100f, .10f);
    s.heat = 1.1f; s.cold = .4f; s.soft = .012f; limb({{-.052f, -.366f, -.034f, .014f, .3f}, {-.026f, -.386f, -.030f, .021f, .3f}, {-.006f, -.374f, -.026f, .012f, .3f}});
    s.cold = .30f; s.heat = 1; s.soft = .026f; limb({{.030f, -.170f, -.084f, .046f, .8f}, {.054f, -.236f, -.066f, .050f, .5f}, {.078f, -.292f, -.046f, .048f, .30f}, {.086f, -.345f, -.026f, .041f, .25f}, {.080f, -.395f, -.010f, .040f, .25f}, {.072f, -.445f, .000f, .035f, .40f}, {.074f, -.490f, .004f, .033f, .3f}, {.082f, -.540f, .004f, .037f, .2f}, {.096f, -.596f, .006f, .034f, .2f}}, .0125f, 18); s.soft = .008f; limb({{.098f, -.590f, .006f, .022f, .2f}, {.112f, -.632f, .008f, .021f, .2f}, {.142f, -.664f, .012f, .019f, .2f}, {.184f, -.702f, .014f, .009f, .2f}}); s.cold = .6f; s.heat = .2f; s.soft = .016f; limb({{.052f, -.470f, -.012f, .020f, .2f}, {.030f, -.486f, -.020f, .017f, .2f}, {.018f, -.474f, -.022f, .010f, .2f}});
    s.lumps = 0;
    // what is seen under the skirt: its lining in two swells with a fold between, all in the light of the fire
    from = have(); s.cold = 0; s.heat = .15f; s.soft = .008f; ball(.004f, -.180f, .012f, .118f, .040f, .054f, .58f); ball(.054f, -.142f, -.060f, .080f, .044f, .052f, .64f); s.soft = .030f; ball(-.056f, -.240f, .000f, .046f, .034f, .048f, .75f); kindle(from, 1.35f);
    // the skirt: blown to the left across both, wide and round where it leaves the hips, flying out like a trumpet at its end
    from = have(); s.cold = 1.0f; s.heat = .95f; s.soft = .012f;
    { typedef std::vector<V> Row; const std::array<Row, 6> net{Row{{.090f, -.040f, .006f}, {.048f, -.026f, .025f}, {-.012f, -.032f, .031f}, {-.060f, -.082f, .035f}, {-.112f, -.162f, .037f}, {-.172f, -.252f, .032f}, {-.240f, -.298f, .025f}},
        Row{{.102f, -.070f, .035f}, {.062f, -.060f, .051f}, {.004f, -.072f, .056f}, {-.052f, -.130f, .058f}, {-.106f, -.204f, .057f}, {-.166f, -.282f, .051f}, {-.238f, -.322f, .042f}}, Row{{.110f, -.098f, .042f}, {.072f, -.108f, .060f}, {.010f, -.130f, .066f}, {-.044f, -.180f, .067f}, {-.100f, -.244f, .065f}, {-.156f, -.312f, .057f}, {-.222f, -.352f, .049f}},
        Row{{.106f, -.132f, .036f}, {.064f, -.160f, .051f}, {.004f, -.200f, .057f}, {-.044f, -.242f, .058f}, {-.096f, -.292f, .056f}, {-.146f, -.346f, .051f}, {-.190f, -.382f, .045f}}, Row{{.098f, -.132f, .025f}, {.054f, -.162f, .037f}, {-.004f, -.200f, .044f}, {-.050f, -.240f, .046f}, {-.100f, -.288f, .045f}, {-.146f, -.338f, .041f}, {-.186f, -.370f, .037f}}, Row{{.084f, -.118f, .013f}, {.040f, -.144f, .024f}, {-.014f, -.182f, .029f}, {-.060f, -.226f, .031f}, {-.108f, -.272f, .031f}, {-.150f, -.318f, .030f}, {-.184f, -.350f, .030f}}};
      s.body(sheet(90, 72, [&](float u, float v) { std::vector<V> c; for (const Row& r : net) c.push_back(along(r, u)); const float x = v * 1.25f + .10f * std::sin(u * 5.1f + .6f) + .05f * std::sin(u * 11 + 2), deep = .0042f * ss(0, .12f, v) * ss(.78f, .60f, v) * mix(1.f, .35f, ss(.65f, 1.f, u)), fold = std::sin(x * 13.5f + 1) + .35f * std::sin(x * 29 + 4 * u); return along(c, v) + V{-.30f, .35f, .88f} * (deep * fold); }), .0100f); }
    s.soft = .024f; ball(.026f, -.066f, .026f, .054f, .036f, .034f, .3f); kindle(from, .12f);
    // its folds: two pale lips at the right, long soft ridges running out to the left, and the tongues behind the hand
    from = have(); s.soft = .012f; s.heat = 1.4f; s.bend({.094f, -.036f, .044f}, {.066f, -.070f, .062f}, {-.002f, -.110f, .063f}, .0120f, .0190f); s.bend({.114f, -.064f, .041f}, {.090f, -.108f, .063f}, {.030f, -.150f, .063f}, .0140f, .0260f); s.soft = .016f; s.heat = 1.5f; { std::vector<std::array<float, 5>> lip; for (const auto& a : {std::array<float, 4>{.102f, -.118f, .034f, .012f}, {.060f, -.156f, .050f, .015f}, {.000f, -.194f, .058f, .016f}, {-.046f, -.236f, .060f, .016f}, {-.098f, -.286f, .056f, .017f}, {-.146f, -.340f, .050f, .019f}, {-.180f, -.372f, .044f, .016f}}) lip.push_back({a[0], a[1], a[2], a[3], .10f}); s.limb(lip); }
    s.heat = .4f; s.soft = .010f; s.blade({-.104f, -.190f, .030f}, {-.206f, -.184f, .024f}, {0, .2f, 1}, .022f, .010f, .007f); s.blade({-.110f, -.226f, .036f}, {-.204f, -.236f, .030f}, {0, .2f, 1}, .022f, .010f, .008f); s.blade({-.130f, -.254f, .038f}, {-.216f, -.268f, .032f}, {0, .2f, 1}, .014f, .010f, .008f); kindle(from, .08f);
    for (auto& l : s.limbs) for (auto& k : l) k.r *= 1 - k.at.z / s.look.x, k.at = s.on(k.at.x, k.at.y, k.at.z);
    for (auto& q : s.part) { const float k = 1 - q.a.z / s.look.x; if (q.kind == Part::Limb) continue; if (q.kind == Part::Cast) { for (V& p : s.mesh[size_t(q.cast)].first.at) p = s.on(p.x, p.y, p.z); continue; } if (q.kind == Part::Ball) q.b = q.b * k; else { q.r0 *= k; q.r1 *= k; q.b = s.on(q.b.x, q.b.y, q.b.z); if (q.kind == Part::Bend) q.c = s.on(q.c.x, q.c.y, q.c.z); } q.a = s.on(q.a.x, q.a.y, q.a.z); }
    s.lo = {-.290f, -.73f, -.13f}; s.hi = {.225f, .26f, .17f};
    // ---- the wings: smoke that keeps the shape of feathers. They lie a little behind the two ----
    const V navy{.004f, .016f, .060f}, night{.006f, .010f, .034f}, plum{.022f, .010f, .034f}, brown{.10f, .055f, .065f}, teal{.045f, .36f, .44f}, aqua{.14f, .72f, .80f}, pale{.42f, .92f, .95f}, sea{.020f, .13f, .24f}, rose{.62f, .40f, .38f}, cream{.95f, .74f, .66f}, fire{.80f, .22f, .06f}, up{-.55f, .80f, 0};
    auto deep = [](float x) { const float k = std::max(0.f, std::abs(x) - .14f) / 1.14f; return -.10f * ss(0, .15f, k) - .10f * k; };
    auto on = [&](float x, float y, float more = 0) { return s.on(x, y, deep(x) + more); };
    typedef std::initializer_list<std::array<float, 2>> Way; Plan::Silk o;
    auto way = [&](const std::vector<V>& all, float more) { std::vector<V> w; for (const V& a : all) w.push_back(on(a.x, a.y, more)); return w; }; auto flat = [](Way all) { std::vector<V> w; for (const auto& a : all) w.push_back({a[0], a[1], 0}); return w; };
    auto veil = [&](Way all, float w, int n, V a, V b, float hides, float more = 0, float fine = .040f) { o = {fine, .3f, .6f, .35f, .9f, .5f, hides, false, .55f, .4f, 8, up}; s.silk(way(flat(all), more), {w * .6f, w, w, w * .5f}, n, a, b, 1, o); if (hides > .8f) { s.heat = a.x > a.z ? .5f : .06f; s.cold = clamp1(.10f + 1.2f * (b.y + b.z)); s.rope(way(flat(all), more), {std::min(w, .11f) * .66f, std::min(w, .11f) * 1.04f, std::min(w, .11f) * 1.0f, std::min(w, .11f) * .45f}, .8f, 2.6f); s.heat = s.cold = 1; } };
    auto streak = [&](Way all, float w, int n, V a, V b, float bright, float more = .02f, float fine = .012f, float hides = .55f) { o = {fine, .5f, 1.0f, .25f, .75f, .8f, hides, false, .80f, .30f, 11, up}; s.silk(way(flat(all), more), {w * .5f, w, w, w * .4f}, n, a, b, bright, o); const bool warm = b.x > b.z; s.heat = warm ? 1.f : .10f; s.cold = warm ? .35f : clamp1(.25f + b.y); s.rope(way(flat(all), more), {w * .34f, w * .66f, w * .62f, w * .25f}, .85f, 2.0f); s.heat = s.cold = 1; };
    auto edge = [&](Way all, V c, float bright, float fine, float more = .035f) { s.rim(way(flat(all), more), c * .60f, bright, fine, 4); };
    // a feather: dark smoke, its upper edge lit, narrowing to its tip
    auto quill = [&](Way all, float r, V a, V b, V lit, float bright, float hides, float more = .02f, float tip = .25f, V under = {}, float glow = 0) {
        const std::vector<V> p = flat(all); const int n = std::max(6, int(p.size() - 1) * 3); std::vector<V> line(size_t(n + 1)); std::vector<float> thick(size_t(n + 1)), light(size_t(n + 1)); const float chance = s.roll(), turn = chance * 9; std::vector<V> side; for (int i = 0; i <= n; ++i) { const V d = unit(along(p, std::min(1.f, float(i + 1) / float(n))) - along(p, std::max(0.f, float(i - 1) / float(n)))); V m{-d.y, d.x, 0}; if (m.y < 0) m = m * -1; side.push_back(m); }
        auto wide = [&](float t) { return r * mix(.55f, 1.f, ss(0, .35f, t)) * mix(1.f, tip, ss(.55f, 1.f, t)); };
        auto draw = [&](float u, float w, float b0, float hide, float cloud, float grain, const std::function<V(float)>& c, float from) { for (int i = 0; i <= n; ++i) { const float t = float(i) / float(n), q = wide(t); const V m = along(p, t) + side[size_t(i)] * (q * (u + .10f * std::sin(t * 7 + turn))); line[size_t(i)] = on(m.x, m.y, more); thick[size_t(i)] = std::max(.0022f, q * w); light[size_t(i)] = b0 * ss(0.f, from, t) * (1 - .85f * ss(.6f, 1.f, t)); } s.chain(line, thick, light, c, hide, cloud, grain, u * .06f, chance); };
        { std::vector<V> l; std::vector<float> w; for (int i = 0; i <= n; ++i) { const float t = float(i) / float(n); const V m = along(p, t); l.push_back(on(m.x, m.y, more)); w.push_back(std::max(.0035f, wide(t) * .98f)); } const bool warm = lit.x > lit.z; s.heat = glow > .1f || warm ? .9f : .10f; s.cold = warm ? .45f : clamp1(.30f + lit.y); s.rope(l, w, .55f, 2.0f); s.heat = s.cold = 1; }
        for (int k = 0; k < 3; ++k) draw(float(k - 1) * .55f, .66f, 1, hides, .85f, 8, [&](float t) { return mix(a, b, clamp1(t + .25f * float(k - 1))); }, .25f);
        draw(.50f, .46f, bright * .34f, .1f, .8f, 12, [&](float) { return lit; }, .5f); draw(.88f, .22f, bright * .42f, .1f, .75f, 14, [&](float) { return lit; }, .5f); draw(-.25f, .26f, bright * .16f, 0, .8f, 16, [&](float) { return lit; }, .6f); if (glow > 0) { draw(-.92f, .12f, glow, .1f, .4f, 18, [&](float) { return under; }, .5f); draw(-.70f, .34f, glow * .3f, 0, .7f, 12, [&](float) { return under; }, .5f); }
    };
    veil({{-.272f, .305f}, {-.276f, .240f}, {-.272f, .170f}, {-.290f, .080f}, {-.320f, .000f}}, .034f, 46, sea * .7f, navy, .95f, -.01f, .034f); veil({{-.262f, .160f}, {-.222f, .116f}, {-.170f, .088f}, {-.112f, .074f}}, .015f, 30, sea * .9f, sea * .5f, .95f, .06f, .016f); veil({{.186f, .270f}, {.206f, .215f}, {.212f, .155f}, {.204f, .090f}, {.226f, .020f}}, .034f, 46, brown * 1.2f, night, .95f, -.01f, .032f); veil({{.194f, .140f}, {.164f, .100f}, {.124f, .078f}, {.076f, .064f}}, .014f, 28, brown, plum, .95f, .06f, .015f);
    for (const auto& c : {std::array<float, 6>{-.36f, .290f, .075f, .034f, 1.0f, 0}, {-.49f, .290f, .080f, .036f, .8f, 0}, {-.62f, .270f, .080f, .034f, .7f, 0}, {-.44f, .225f, .060f, .030f, .5f, 0}, {-.30f, .230f, .040f, .050f, .5f, 0}, {.30f, .255f, .060f, .026f, .5f, 0}, {.45f, .290f, .080f, .026f, .7f, 0}, {.62f, .245f, .080f, .026f, .5f, 0}}) s.smoke(on(c[0], c[1], .01f), c[2], c[3], 9, sea * .7f, teal * .8f, up, c[4] * .55f, .7f, false, 8, .45f);
    // left: dark at the bottom, teal where the light falls on it, its far feathers brown and pale and half gone
    veil({{-.22f, .22f}, {-.34f, .16f}, {-.48f, .14f}, {-.62f, .16f}, {-.74f, .17f}}, .13f, 60, navy, plum, .92f, -.03f, .055f); veil({{-.25f, .05f}, {-.36f, .04f}, {-.48f, .02f}, {-.62f, .06f}}, .055f, 40, night, sea * .5f, .60f, -.03f); veil({{-.26f, .29f}, {-.40f, .30f}, {-.55f, .29f}, {-.70f, .27f}}, .045f, 40, sea, teal * .6f, .92f, -.02f, .035f); veil({{-.70f, .19f}, {-.80f, .16f}, {-.90f, .12f}, {-1.02f, .08f}}, .075f, 36, plum, plum * 1.4f, .60f, -.02f, .045f); veil({{-.30f, -.02f}, {-.42f, -.03f}, {-.56f, -.03f}}, .05f, 24, night, navy, .30f, -.03f, .05f); veil({{-.60f, .02f}, {-.75f, .03f}, {-.90f, .02f}}, .06f, 24, plum, plum, .30f, -.03f, .05f);
    streak({{-.255f, .300f}, {-.33f, .335f}, {-.42f, .325f}, {-.52f, .330f}, {-.62f, .315f}, {-.72f, .285f}}, .034f, 130, teal, aqua, 1.05f, .04f, .013f, .8f); streak({{-.30f, .29f}, {-.36f, .31f}, {-.42f, .30f}}, .026f, 50, aqua, pale, .75f, .045f); streak({{-.50f, .31f}, {-.58f, .30f}, {-.66f, .29f}}, .026f, 60, aqua, pale * .9f, .75f, .045f); streak({{-.38f, .305f}, {-.46f, .285f}, {-.54f, .270f}, {-.64f, .270f}}, .034f, 70, teal, aqua, .60f); streak({{-.50f, .235f}, {-.56f, .200f}, {-.62f, .180f}, {-.70f, .150f}}, .040f, 80, teal * .8f, aqua * .8f, .62f); streak({{-.36f, .245f}, {-.43f, .220f}, {-.50f, .205f}}, .026f, 40, brown, brown * 1.6f, .60f); streak({{-.58f, .265f}, {-.64f, .245f}, {-.70f, .225f}}, .024f, 40, brown, rose * .7f, .60f);
    streak({{-.255f, .24f}, {-.29f, .17f}, {-.33f, .10f}, {-.36f, .03f}}, .030f, 50, sea, sea * 1.4f, .55f); streak({{-.36f, .16f}, {-.44f, .10f}, {-.50f, .03f}, {-.54f, -.02f}}, .040f, 50, sea * .7f, sea * 1.3f, .55f); streak({{-.52f, .15f}, {-.60f, .10f}, {-.68f, .04f}, {-.72f, .00f}}, .036f, 50, sea * .8f, teal * .6f, .50f);
    quill({{-.62f, .285f}, {-.72f, .260f}, {-.80f, .215f}, {-.86f, .165f}, {-.90f, .110f}}, .034f, sea * .8f, plum, aqua, .55f, .75f); quill({{-.60f, .235f}, {-.70f, .195f}, {-.78f, .140f}, {-.84f, .085f}}, .032f, sea * .6f, navy, teal * 1.6f, .55f, .75f); quill({{-.54f, .190f}, {-.62f, .150f}, {-.70f, .095f}, {-.75f, .040f}}, .032f, sea * .6f, navy, teal * 1.4f, .50f, .70f); quill({{-.45f, .160f}, {-.52f, .110f}, {-.58f, .050f}, {-.61f, .000f}}, .032f, navy, navy, teal * 1.2f, .42f, .65f); quill({{-.36f, .130f}, {-.42f, .075f}, {-.46f, .020f}, {-.47f, -.040f}}, .030f, navy, night, teal, .36f, .6f);
    quill({{-.70f, .290f}, {-.78f, .262f}, {-.86f, .258f}, {-.92f, .225f}, {-.94f, .180f}}, .022f, sea, brown * .6f, aqua * .8f, .50f, .55f); quill({{-.78f, .235f}, {-.90f, .205f}, {-1.02f, .195f}, {-1.12f, .160f}, {-1.20f, .110f}, {-1.29f, .045f}}, .022f, plum, brown * .7f, mix(rose, teal, .35f), .55f, .60f); quill({{-.82f, .180f}, {-.95f, .150f}, {-1.07f, .100f}, {-1.15f, .055f}, {-1.21f, .015f}}, .024f, plum, brown * .8f, rose, .50f, .60f); quill({{-.80f, .130f}, {-.90f, .115f}, {-.98f, .070f}, {-1.05f, .025f}, {-1.10f, -.005f}}, .028f, plum, brown, rose, .50f, .60f);
    streak({{-.905f, .120f}, {-.95f, .075f}, {-1.01f, .035f}, {-1.09f, .000f}}, .022f, 70, rose, cream, .75f, .04f, .011f); streak({{-1.13f, .100f}, {-1.18f, .080f}, {-1.23f, .055f}, {-1.28f, .040f}}, .012f, 34, rose, cream, .65f, .04f, .009f); streak({{-1.10f, .060f}, {-1.15f, .040f}, {-1.20f, .015f}}, .010f, 26, rose * .8f, cream, .55f, .04f, .008f); streak({{-.80f, .245f}, {-.86f, .238f}, {-.90f, .215f}}, .012f, 30, teal, pale * .8f, .60f, .04f, .009f);
    edge({{-.115f, .090f}, {-.165f, .108f}, {-.205f, .140f}, {-.232f, .190f}, {-.242f, .240f}, {-.246f, .285f}}, aqua, .8f, .0070f, .02f); streak({{-.115f, .080f}, {-.165f, .098f}, {-.215f, .135f}, {-.240f, .190f}, {-.250f, .250f}, {-.265f, .300f}}, .012f, 60, teal, aqua, .85f, .01f, .009f, .85f); edge({{-.246f, .285f}, {-.285f, .330f}, {-.350f, .352f}, {-.400f, .334f}, {-.470f, .346f}, {-.570f, .338f}, {-.650f, .322f}, {-.730f, .290f}}, pale, .55f, .0050f);
    // right: dark and dense, a thin bright edge above, long teal feathers at its end, fire under the lowest
    veil({{.18f, .22f}, {.32f, .20f}, {.48f, .20f}, {.64f, .18f}, {.80f, .15f}}, .125f, 76, night, navy, .95f, -.03f, .055f); veil({{.22f, .06f}, {.38f, .06f}, {.55f, .05f}, {.72f, .06f}, {.88f, .05f}}, .060f, 50, night, navy, .85f, -.03f, .050f); veil({{.78f, .19f}, {.90f, .13f}, {1.02f, .07f}, {1.12f, .04f}}, .060f, 40, navy, sea * .6f, .85f, -.02f, .040f); veil({{.26f, -.01f}, {.42f, -.03f}, {.60f, -.04f}, {.80f, -.03f}, {.95f, -.02f}}, .040f, 30, night, plum, .45f, -.03f, .050f);
    streak({{.160f, .255f}, {.180f, .225f}, {.195f, .175f}, {.215f, .120f}}, .026f, 60, brown, brown * 1.7f, .75f, .02f, .013f, .8f); streak({{.170f, .270f}, {.230f, .285f}, {.300f, .285f}}, .018f, 50, brown, teal, .65f, .02f, .011f, .7f);
    quill({{.42f, .300f}, {.56f, .275f}, {.70f, .225f}, {.82f, .155f}, {.92f, .080f}}, .036f, navy, navy * 1.6f, sea * 2.4f, .55f, .8f); quill({{.36f, .260f}, {.50f, .235f}, {.62f, .185f}, {.72f, .115f}, {.80f, .045f}}, .038f, night, navy * 1.6f, sea * 2.0f, .50f, .8f); quill({{.32f, .215f}, {.44f, .185f}, {.54f, .130f}, {.62f, .060f}, {.66f, .000f}}, .038f, night, navy * 1.6f, sea * 1.8f, .45f, .75f); quill({{.27f, .165f}, {.36f, .130f}, {.44f, .075f}, {.50f, .010f}, {.52f, -.030f}}, .036f, night, navy, sea * 1.6f, .40f, .7f); quill({{.23f, .120f}, {.29f, .080f}, {.34f, .030f}, {.37f, -.025f}}, .032f, night, navy, sea * 1.5f, .40f, .65f);
    streak({{.50f, .125f}, {.54f, .080f}, {.60f, .060f}, {.66f, .085f}}, .020f, 40, sea, teal * .8f, .50f, .03f, .010f); streak({{.66f, .135f}, {.72f, .125f}, {.78f, .140f}, {.84f, .120f}}, .020f, 40, sea, teal * .7f, .50f, .03f, .010f); streak({{.33f, .030f}, {.38f, .020f}, {.44f, .030f}}, .024f, 40, sea, teal * .7f, .45f, .02f); streak({{.50f, .010f}, {.56f, -.010f}, {.64f, -.010f}}, .020f, 34, sea, teal * .6f, .42f, .02f); streak({{.225f, .150f}, {.240f, .120f}, {.250f, .090f}}, .014f, 24, sea, teal, .50f, .03f);
    quill({{.86f, .130f}, {.94f, .060f}, {1.02f, -.005f}, {1.095f, -.055f}}, .020f, navy, plum, teal * .8f, .45f, .75f, .02f, .3f, fire, .55f); quill({{.84f, .175f}, {.95f, .110f}, {1.05f, .045f}, {1.12f, .010f}, {1.19f, -.012f}}, .024f, sea * .7f, sea, aqua * .8f, .55f, .85f, .03f, .3f, fire * .8f, .45f); quill({{.74f, .250f}, {.88f, .185f}, {1.00f, .110f}, {1.12f, .070f}, {1.22f, .045f}, {1.31f, .030f}}, .034f, sea, teal * .7f, aqua, .75f, .92f, .04f, .22f, rose, .20f); quill({{.70f, .275f}, {.82f, .245f}, {.94f, .185f}, {1.05f, .130f}, {1.14f, .095f}}, .022f, sea * .7f, sea, aqua, .60f, .85f, .045f);
    streak({{1.03f, .105f}, {1.10f, .080f}, {1.18f, .062f}, {1.27f, .040f}}, .018f, 60, teal, aqua, .70f, .05f, .010f); streak({{.90f, .205f}, {.98f, .160f}, {1.06f, .122f}, {1.12f, .105f}}, .012f, 44, teal, aqua, .65f, .05f, .009f);
    edge({{.105f, .076f}, {.142f, .092f}, {.163f, .125f}, {.176f, .165f}, {.178f, .200f}, {.160f, .238f}, {.148f, .262f}}, aqua, .85f, .0060f, .02f); streak({{.100f, .064f}, {.145f, .080f}, {.172f, .120f}, {.186f, .170f}, {.180f, .220f}}, .011f, 44, brown, rose, .70f, .01f, .009f, .85f);
    edge({{.146f, .262f}, {.175f, .285f}, {.230f, .298f}, {.300f, .306f}, {.370f, .330f}, {.450f, .341f}, {.540f, .324f}, {.630f, .287f}, {.710f, .287f}}, aqua, .95f, .0058f); edge({{.690f, .288f}, {.780f, .270f}, {.880f, .222f}, {.980f, .172f}, {1.07f, .128f}, {1.13f, .112f}}, aqua, .75f, .0050f); streak({{.18f, .285f}, {.30f, .300f}, {.45f, .332f}, {.60f, .295f}, {.74f, .278f}}, .012f, 90, teal, aqua, .60f, .025f, .009f);
    s.behind = s.wisp; s.wisp.clear();
    return s;
}
}

const char* Sculpt::name(int which)
{
    static const char* const names[] = {"tree", "gate", "angel", "hood", "relief", "pair", "walker", "sitter"};
    return which >= 0 && which < Many ? names[which] : "";
}

static Plan planOf(int which)
{
    return which == Sculpt::Tree ? tree() : which == Sculpt::Gate ? gate() : which == Sculpt::Angel ? angel() : which == Sculpt::Hood ? hood() : which == Sculpt::Relief ? relief() : which == Sculpt::Pair ? pair() : which == Sculpt::Walker ? walker() : sitter();
}

const float* Sculpt::lights(int which)
{
    static const auto all = [] { std::array<std::array<float, 6>, Many> o{}; for (int i = 0; i < Many; ++i) { const Plan s = planOf(i); o[size_t(i)] = {s.cool.x, s.cool.y, s.cool.z, s.warm.x, s.warm.y, s.warm.z}; } return o; }();
    return all[size_t(which)].data();
}

// Many strokes are laid over each other, and the first of them often end up covered altogether. Those are left out: nothing of them would be seen, and each costs as much
// to draw as the last. `over`: how much light still gets through to each place from what comes later. What hides is counted low, as the cloud in a stroke has holes.
typedef std::vector<float> Veil;
Veil uncover(std::vector<Sculpt::Wisp>& all, Veil over)
{
    constexpr int N = 420, S = 20, W = 3; constexpr float from = -1.35f, cell = 2.7f / N;
    if (over.empty()) over.assign(size_t(N) * N, 1.f);
    std::vector<Sculpt::Wisp> kept; kept.reserve(all.size()); std::vector<std::pair<size_t, float>> put;
    for (size_t n = all.size(); n-- > 0;) {
        const Sculpt::Wisp& w = all[n]; const float hides = std::floor(w.e[3] * 100) / 100; float area = 0, seen = 0; put.clear();
        for (int j = 0; j < S; ++j) {
            const float t = (float(j) + .5f) / S, q = 1 - t; auto at = [&](int m) { return w.a[m] * q * q * q + 3 * w.c[m] * q * q * t + 3 * w.d[m] * q * t * t + w.b[m] * t * t * t; };
            auto way = [&](int m) { return 3 * ((w.c[m] - w.a[m]) * q * q + 2 * (w.d[m] - w.c[m]) * q * t + (w.b[m] - w.d[m]) * t * t); };
            const float x = at(0), y = at(1), dx = way(0), dy = way(1), l = std::sqrt(dx * dx + dy * dy) + 1e-9f, r = mix(w.a[3], w.b[3], t) * 1.55f, much = std::min(1.f, mix(w.c[3], w.d[3], t)) * hides, piece = l / S * r * 2 / (2 * W + 1);
            for (int u = -W; u <= W; ++u) {
                const float f = float(u) / (W + .5f), X = x - dy / l * r * f, Y = y + dx / l * r * f; const int a = int((X - from) / cell), b = int((Y - from) / cell); area += piece;
                if (a < 0 || b < 0 || a >= N || b >= N) { seen += piece; continue; }
                const size_t k = size_t(b) * N + size_t(a); seen += piece * over[k]; put.push_back({k, piece / (cell * cell) * much * .75f * std::max(0.f, std::exp(-f * f * 3.6f) - .03f)});
            }
        }
        if (seen < area * (std::max({w.e[0], w.e[1], w.e[2]}) < .12f && hides > .6f ? .26f : .07f)) continue; // of the dark ones under others as dark, more can go
        for (const auto& p : put) over[p.first] *= 1 - std::min(.9f, p.second); kept.push_back(w);
    }
    all.assign(kept.rbegin(), kept.rend()); return over;
}
Sculpt Sculpt::make(int which, float points)
{
    Plan s = planOf(which);
    const float U = s.unitLong;
    Sculpt o;
    // What the wind draws out of it is cloud like the rest: melted into the block, so that the lamps light it and it throws its shade.
    // Only sparks and leaves of light are drawn by themselves.
    struct Strand { std::vector<V> p; std::vector<float> r; float fray, flat, milk, heat, cold; V lo, hi; }; std::vector<Strand> strand; o.wisp = s.glints;
    for (const auto* from : {&s.behind, &s.wisp}) for (const auto& w : *from) {
        const int kind = int(w.h[3] + .02f); if (kind == 2) { o.wisp.push_back(w); continue; }
        if (kind == 0) continue;
        Strand t; const V A{w.a[0], w.a[1], w.a[2]}, B{w.b[0], w.b[1], w.b[2]}, C{w.c[0], w.c[1], w.c[2]}, D{w.d[0], w.d[1], w.d[2]};
        const float lum = (w.e[0] + w.e[1] + w.e[2]) / 3 * (kind == 1 ? 1.f : 1.4f), warm = w.e[0] > w.e[2] * 1.1f ? 1.f : 0.f; t.milk = 0; t.flat = 1.25f; t.fray = .95f;
        t.heat = warm > 0 ? clamp1(.10f + lum * 2.4f) : .06f; t.cold = warm > 0 ? .10f : clamp1(.05f + lum * 1.9f);
        for (int i = 0; i < 5; ++i) { const float x = float(i) / 4, q = 1 - x, round = kind < 4 ? std::sqrt(std::max(.05f, 1 - (x * 2 - 1) * (x * 2 - 1))) : 1; t.p.push_back(A * (q * q * q) + C * (3 * q * q * x) + D * (3 * q * x * x) + B * (x * x * x)); t.r.push_back(std::max(.0015f, mix(w.a[3], w.b[3], x) * (kind < 4 ? .84f : .70f) * round)); }
        strand.push_back(std::move(t));
    }
    for (const auto& q : s.ropes) { Strand t; const int n = std::max(3, int(q.at.size() - 1) * 4); auto of = [&](float x) { x = clamp1(x) * float(q.r.size() - 1); const size_t i = std::min(q.r.size() - 1, size_t(x)), j = std::min(q.r.size() - 1, i + 1); return mix(q.r[i], q.r[j], ss(0, 1, x - float(i))); };
        for (int i = 0; i <= n; ++i) { const float x = float(i) / float(n); t.p.push_back(q.at.size() > 2 ? along(q.at, x) : mix(q.at[0], q.at[1], x)); t.r.push_back(std::max(.0015f, of(x))); } t.fray = q.fray; t.flat = q.flat; t.milk = q.milk; t.heat = q.heat; t.cold = q.cold; strand.push_back(std::move(t)); }
    for (Strand& t : strand) {
        t.lo = {1e9f, 1e9f, 1e9f}; t.hi = t.lo * -1.f;
        for (size_t i = 0; i < t.p.size(); ++i) { const V& P = t.p[i]; const float r = t.r[i]; t.lo = {std::min(t.lo.x, P.x - r), std::min(t.lo.y, P.y - r), std::min(t.lo.z, P.z - r)}; t.hi = {std::max(t.hi.x, P.x + r), std::max(t.hi.y, P.y + r), std::max(t.hi.z, P.z + r)}; }
        const float m = .055f; s.lo = {std::min(s.lo.x, t.lo.x - m), std::min(s.lo.y, t.lo.y - m), std::min(s.lo.z, t.lo.z - m)}; s.hi = {std::max(s.hi.x, t.hi.x + m), std::max(s.hi.y, t.hi.y + m), std::max(s.hi.z, t.hi.z + m)};
    }
    o.behind = 0;
    const V size = s.hi - s.lo;
    const float step = std::cbrt(size.x * size.y * size.z / points), coarse = step * 2.6f; // about as many points for each
    const float side[3] = {size.x, size.y, size.z}, lo[3] = {s.lo.x, s.lo.y, s.lo.z}, hi[3] = {s.hi.x, s.hi.y, s.hi.z};
    for (int i = 0; i < 3; ++i) { o.n[i] = std::max(16, int(side[i] / step)); o.m[i] = std::max(8, int(side[i] / coarse)); o.lo[i] = lo[i]; o.hi[i] = hi[i]; }
    for (auto& m : s.mesh) { for (V& p : m.first.at) p = s.own(p); s.cast.push_back(fieldOf(m.first.at, m.first.tri, step, s.lo, s.hi)); m = {}; }
    // From the block to the drawing. There y goes down and z is measured in the drawing's lengths too.
    auto plan = [&](float x, float y, float z) { return s.flip ? V{s.cx + x * U, s.cy - y * U, z * U} : V{s.cx + x * U, s.cy + y * U, z * U}; };
    auto place = [&](const int* n, int i, int j, int k) { return V{mix(lo[0], hi[0], (float(i) + .5f) / float(n[0])), mix(lo[1], hi[1], (float(j) + .5f) / float(n[1])), mix(lo[2], hi[2], (float(k) + .5f) / float(n[2]))}; };
    const size_t all = size_t(o.n[0]) * size_t(o.n[1]) * size_t(o.n[2]);
    std::vector<float> d(all);
    // Cubes of six points: where the middle is far from any surface the rest is not looked at closely.
    const int B = 6;
    const int bx = (o.n[0] + B - 1) / B, by = (o.n[1] + B - 1) / B, bz = (o.n[2] + B - 1) / B;
    spread(bz, [&](int b) {
        Those those; std::vector<float> e;
        for (int c = 0; c < by; ++c) for (int a = 0; a < bx; ++a) {
            const int i0 = a * B, j0 = c * B, k0 = b * B, i1 = std::min(o.n[0], i0 + B), j1 = std::min(o.n[1], j0 + B), k1 = std::min(o.n[2], k0 + B);
            const V mid = place(o.n, (i0 + i1) / 2, (j0 + j1) / 2, (k0 + k1) / 2), at = plan(mid.x, mid.y, mid.z);
            const float reach = step * B * .95f; float rough = nearOf(s, at, reach * U, those, e) / U;
            const bool close = std::abs(rough) < reach + .05f;
            if (!close) rough = farAt(s, those, at, nullptr, nullptr) / U;
            for (int k = k0; k < k1; ++k) for (int j = j0; j < j1; ++j) for (int i = i0; i < i1; ++i) {
                float v = rough;
                if (close) { const V p = place(o.n, i, j, k); v = farAt(s, those, plan(p.x, p.y, p.z), nullptr, nullptr) / U; }
                d[size_t(k) * size_t(o.n[1]) * size_t(o.n[0]) + size_t(j) * size_t(o.n[0]) + size_t(i)] = v;
            }
        }
    });
    struct Own1 { uint8_t fray = 0, milk = 0, heat = 255, cold = 255; }; std::vector<Own1> owns(all); // what the strands bring along
    { const float melt = .008f, reach = std::max(.030f, step * 4); const int slab = 6;
      for (float& e : d) e = std::min(e, .30f);
      spread((o.n[2] + slab - 1) / slab, [&](int b) {
        const int k0 = b * slab, k1 = std::min(o.n[2], k0 + slab); const float z0 = place(o.n, 0, 0, k0).z, z1 = place(o.n, 0, 0, k1 - 1).z;
        std::vector<float> nearest(size_t(k1 - k0) * size_t(o.n[1]) * size_t(o.n[0]), .022f);
        for (const Strand& t : strand) {
            if (t.hi.z + reach < z0 || t.lo.z - reach > z1) continue;
            for (size_t m = 0; m + 1 < t.p.size(); ++m) {
                const V &A = t.p[m], &B = t.p[m + 1]; const float ra = t.r[m], rb = t.r[m + 1], big = std::max(ra, rb) + reach;
                if (std::max(A.z, B.z) + big < z0 || std::min(A.z, B.z) - big > z1) continue;
                const int i0 = std::max(0, int((std::min(A.x, B.x) - big - lo[0]) / side[0] * float(o.n[0]))), i1 = std::min(o.n[0] - 1, int((std::max(A.x, B.x) + big - lo[0]) / side[0] * float(o.n[0])) + 1), j0 = std::max(0, int((std::min(A.y, B.y) - big - lo[1]) / side[1] * float(o.n[1]))), j1 = std::min(o.n[1] - 1, int((std::max(A.y, B.y) + big - lo[1]) / side[1] * float(o.n[1])) + 1);
                for (int k = k0; k < k1; ++k) for (int j = j0; j <= j1; ++j) for (int i = i0; i <= i1; ++i) {
                    V p = place(o.n, i, j, k); const float mid = mix(A.z, B.z, .5f); p.z = mid + (p.z - mid) * t.flat; const float e = boneAt(p, A, B, ra, rb); if (e > reach) continue;
                    const size_t row = size_t(j) * size_t(o.n[0]) + size_t(i), at = size_t(k) * size_t(o.n[1]) * size_t(o.n[0]) + row, own = size_t(k - k0) * size_t(o.n[1]) * size_t(o.n[0]) + row; float& v = d[at];
                    if (e < nearest[own] && e < v + .012f) { nearest[own] = e; owns[at] = {uint8_t(255 * clamp1(t.fray)), uint8_t(255 * clamp1(t.milk)), uint8_t(255 * clamp1(t.heat)), uint8_t(255 * clamp1(t.cold))}; }
                    const float h = std::max(0.f, melt - std::abs(v - e)) / melt; v = std::min(v, e) - h * h * melt * .25f;
                }
            }
        }
      }); }
    // Where only strands are, the way to them is not known farther off than they reach: roughly is enough, but never too far (the ray would step over them).
    { const int nx = o.n[0], ny = o.n[1], nz = o.n[2]; const float one = step * .93f, two = step * 1.33f, three = step * 1.62f;
      for (int pass = 0; pass < 2; ++pass) { const int g = pass ? -1 : 1;
        for (int z = pass ? nz - 1 : 0; z >= 0 && z < nz; z += g) for (int y = pass ? ny - 1 : 0; y >= 0 && y < ny; y += g) {
            float* row = &d[(size_t(z) * size_t(ny) + size_t(y)) * size_t(nx)]; const bool up = z - g >= 0 && z - g < nz, back = y - g >= 0 && y - g < ny, fore = y + g >= 0 && y + g < ny;
            const float *u = up ? row - int64_t(g) * nx * ny : nullptr, *b = back ? row - int64_t(g) * nx : nullptr, *ub = up && back ? u - int64_t(g) * nx : nullptr, *uf = up && fore ? u + int64_t(g) * nx : nullptr;
            for (int x = pass ? nx - 1 : 0; x >= 0 && x < nx; x += g) {
                float e = row[x]; if (e < .02f) continue; const int l = x - g, h = x + g; const bool L = l >= 0 && l < nx, H = h >= 0 && h < nx;
                if (L) e = std::min(e, row[l] + one); if (b) { e = std::min(e, b[x] + one); if (L) e = std::min(e, b[l] + two); if (H) e = std::min(e, b[h] + two); }
                if (u) { e = std::min(e, u[x] + one); if (L) e = std::min(e, u[l] + two); if (H) e = std::min(e, u[h] + two); if (ub) { e = std::min(e, ub[x] + two); if (L) e = std::min(e, ub[l] + three); if (H) e = std::min(e, ub[h] + three); } if (uf) { e = std::min(e, uf[x] + two); if (L) e = std::min(e, uf[l] + three); if (H) e = std::min(e, uf[h] + three); } }
                row[x] = e;
            } } } }
    auto look = [&](V p) { // between the points
        float f[3]; int i[3]; const float q[3] = {p.x, p.y, p.z};
        for (int a = 0; a < 3; ++a) { const float x = std::clamp((q[a] - lo[a]) / side[a] * float(o.n[a]) - .5f, 0.f, float(o.n[a]) - 1.001f); i[a] = int(x); f[a] = x - float(i[a]); }
        auto at = [&](int x, int y, int z) { return d[size_t(i[2] + z) * size_t(o.n[1]) * size_t(o.n[0]) + size_t(i[1] + y) * size_t(o.n[0]) + size_t(i[0] + x)]; };
        return mix(mix(mix(at(0, 0, 0), at(1, 0, 0), f[0]), mix(at(0, 1, 0), at(1, 1, 0), f[0]), f[1]), mix(mix(at(0, 0, 1), at(1, 0, 1), f[0]), mix(at(0, 1, 1), at(1, 1, 1), f[0]), f[1]), f[2]);
    };
    o.away.resize(all);
    for (size_t i = 0; i < all; ++i) o.away[i] = half(d[i]);
    o.light.resize(size_t(o.m[0]) * size_t(o.m[1]) * size_t(o.m[2]) * 4);
    const V cool = unit(s.cool), warm = unit(s.warm);
    spread((o.m[2] + 3) / 4, [&](int b) {
        Those those; std::vector<float> e;
        for (int j0 = 0; j0 < o.m[1]; j0 += 4) for (int i0 = 0; i0 < o.m[0]; i0 += 4) {
            const int k0 = b * 4; const V mid = place(o.m, i0 + 2, j0 + 2, k0 + 2);
            const float rough = nearOf(s, plan(mid.x, mid.y, mid.z), step * 2.6f * 4 * U, those, e) / U;
            for (int k = k0; k < std::min(o.m[2], k0 + 4); ++k) for (int j = j0; j < std::min(o.m[1], j0 + 4); ++j) for (int i = i0; i < std::min(o.m[0], i0 + 4); ++i) {
                V p = place(o.m, i, j, k); const float here = look(p); const V seat = p;
                if (here < .012f && here > -.04f) { const float g = .006f; V m{look(p + V{g, 0, 0}) - look(p - V{g, 0, 0}), look(p + V{0, g, 0}) - look(p - V{0, g, 0}), look(p + V{0, 0, g}) - look(p - V{0, 0, g})}; const float l = len(m); if (l > 1e-5f) p = p + m * ((.012f - here) / l); } // from just outside its skin: else the grid's own steps throw a shade
                auto reach = [&](V to) { // how much of a light gets here: it goes through a little cloud, not through much
                    float in = 0; float t = .012f;
                    for (int n = 0; n < 22; ++n) { const float e = look(p + to * t); in += std::max(0.f, .006f - e) * 1.f; t += .010f + .0035f * float(n); const V q = p + to * t; if (q.x < lo[0] || q.x > hi[0] || q.y < lo[1] || q.y > hi[1] || q.z < lo[2] || q.z > hi[2]) break; }
                    return std::exp(-in * 34.f);
                };
                const float cools = here < -.05f || here > .25f ? 0 : reach(cool), warms = here < -.05f || here > .25f ? 0 : reach(warm);
                float fray = 0, glow = 0, heat = 1, cold = 1;
                p = seat; farAt(s, those, plan(p.x, p.y, p.z), &fray, &glow, &heat, &cold);
                { int g[3]; const float at[3] = {p.x, p.y, p.z}; for (int a = 0; a < 3; ++a) g[a] = std::clamp(int((at[a] - lo[a]) / side[a] * float(o.n[a])), 0, o.n[a] - 1); const Own1& w = owns[size_t(g[2]) * size_t(o.n[1]) * size_t(o.n[0]) + size_t(g[1]) * size_t(o.n[0]) + size_t(g[0])]; if (w.fray) { fray = std::max(fray, w.fray / 255.f * 1.1f); glow = w.milk / 255.f; heat = std::min(heat, w.heat / 255.f); cold = std::min(cold, w.cold / 255.f); } }
                const bool deep = here < -.05f || here > .25f; // nobody sees in there, nor light out there
                uint8_t* t = &o.light[(size_t(k) * size_t(o.m[1]) * size_t(o.m[0]) + size_t(j) * size_t(o.m[0]) + size_t(i)) * 4];
                t[0] = uint8_t(deep ? (here < 0 ? 0 : 255 * clamp1(cold)) : 255 * clamp1(cools * cold)); t[1] = uint8_t(deep ? (here < 0 ? 0 : 255 * clamp1(heat)) : 255 * clamp1(warms * heat)); t[2] = uint8_t(255 * clamp1(glow)); t[3] = uint8_t(255 * clamp1(fray / 1.2f));
            }
        }
    });
    const auto raw = o.light; const int mx = o.m[0], my = o.m[1], mz = o.m[2]; // the shade a little softer than its grid, which would show in it
    spread(mz, [&](int k) { for (int j = 0; j < my; ++j) for (int i = 0; i < mx; ++i) for (int c = 0; c < 2; ++c) {
        int sum = 0; for (int d = 0; d < 27; ++d) { const int x = std::clamp(i + d % 3 - 1, 0, mx - 1), y = std::clamp(j + d / 3 % 3 - 1, 0, my - 1), z = std::clamp(k + d / 9 - 1, 0, mz - 1), w = (d % 3 == 1 ? 2 : 1) * (d / 3 % 3 == 1 ? 2 : 1) * (d / 9 == 1 ? 2 : 1); sum += w * raw[((size_t(z) * size_t(my) + size_t(y)) * size_t(mx) + size_t(x)) * 4 + size_t(c)]; }
        o.light[((size_t(k) * size_t(my) + size_t(j)) * size_t(mx) + size_t(i)) * 4 + size_t(c)] = uint8_t(sum / 64); } });
    return o;
}
