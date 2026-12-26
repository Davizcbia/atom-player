#include "Figures.h"
#include "Body.h"
#include <array>
#include <random>
#include <string>
#include <unordered_map>

namespace {
using Form = Body::Mesh;
float hash(int x, int y, int z) { uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + uint32_t(z) * 2147483647u; h = (h ^ (h >> 13)) * 1274126177u; return float((h ^ (h >> 16)) & 0xffffff) / 16777215.f; }
float noise(V p)
{
    const float fx = std::floor(p.x), fy = std::floor(p.y), fz = std::floor(p.z); const int x = int(fx), y = int(fy), z = int(fz); auto s = [](float t) { return t * t * (3 - 2 * t); }; const float u = s(p.x - fx), v = s(p.y - fy), w = s(p.z - fz);
    auto l = [&](int k) { return mix(mix(hash(x, y, z + k), hash(x + 1, y, z + k), u), mix(hash(x, y + 1, z + k), hash(x + 1, y + 1, z + k), u), v); };
    return mix(l(0), l(1), w);
}
float within(float x, float a, float b, float soft) { return ss(a - soft, a + soft, x) * (1 - ss(b - soft, b + soft, x)); }

// Every face into four, the way Loop does it: rounder each time.
Form finer(const Form& m)
{
    struct Edge { uint32_t a, b, over[2]; int n; }; std::unordered_map<uint64_t, uint32_t> find; std::vector<Edge> edge; std::vector<std::array<uint32_t, 3>> of(m.tri.size() / 3);
    find.reserve(m.tri.size());
    for (size_t f = 0; f < of.size(); ++f) for (size_t k = 0; k < 3; ++k) {
        const uint32_t a = m.tri[f * 3 + k], b = m.tri[f * 3 + (k + 1) % 3], c = m.tri[f * 3 + (k + 2) % 3]; const uint64_t key = uint64_t(std::min(a, b)) << 32 | std::max(a, b);
        const auto i = find.emplace(key, uint32_t(edge.size())); if (i.second) edge.push_back({a, b, {c, c}, 1}); else { Edge& e = edge[i.first->second]; if (e.n < 2) e.over[1] = c; ++e.n; }
        of[f][k] = i.first->second;
    }
    const uint32_t n = uint32_t(m.at.size()); std::vector<int> many(n), rims(n); for (const Edge& e : edge) { ++many[e.a]; ++many[e.b]; if (e.n == 1) { ++rims[e.a]; ++rims[e.b]; } }
    Form o; o.kind = m.kind; o.bone = m.bone;
    auto even = [&](const std::vector<V>& was, std::vector<V>& now) { // the places on the resting body go with it, or seams would run in zigzag
        now.reserve(n + edge.size()); std::vector<V> round(n), rim(n); for (const Edge& e : edge) { round[e.a] = round[e.a] + was[e.b]; round[e.b] = round[e.b] + was[e.a]; if (e.n == 1) { rim[e.a] = rim[e.a] + was[e.b]; rim[e.b] = rim[e.b] + was[e.a]; } }
        for (uint32_t i = 0; i < n; ++i) { if (rims[i] == 2) now.push_back(was[i] * .75f + rim[i] * .125f); else if (many[i] < 3 || rims[i]) now.push_back(was[i]); else { const float w = many[i] == 3 ? .5625f : .375f; now.push_back(was[i] * (1 - w) + round[i] * (w / float(many[i]))); } }
        for (const Edge& e : edge) { const V mid = (was[e.a] + was[e.b]) * .5f; now.push_back(e.n == 2 ? mid * .75f + (was[e.over[0]] + was[e.over[1]]) * .125f : mid); }
    };
    even(m.at, o.at); even(m.rest, o.rest);
    for (const Edge& e : edge) { o.kind.push_back(m.kind[e.a]); o.bone.push_back(m.bone[e.a]); }
    for (size_t f = 0; f < of.size(); ++f) { const uint32_t a = m.tri[f * 3], b = m.tri[f * 3 + 1], c = m.tri[f * 3 + 2], ab = n + of[f][0], bc = n + of[f][1], ca = n + of[f][2]; o.tri.insert(o.tri.end(), {a, ab, ca, ab, b, bc, ca, bc, c, ab, bc, ca}); }
    o.faces(); return o;
}
void calm(Form& m, int times, const std::function<float(V, int)>& much) // evens out
{
    std::vector<V> sum(m.at.size()); std::vector<float> many(m.at.size()), w(m.at.size()); for (size_t i = 0; i < w.size(); ++i) w[i] = much(m.rest[i], m.bone[i]);
    while (times--) {
        std::fill(sum.begin(), sum.end(), V{}); std::fill(many.begin(), many.end(), 0.f);
        for (size_t i = 0; i + 2 < m.tri.size(); i += 3) for (size_t k = 0; k < 3; ++k) { const uint32_t a = m.tri[i + k], b = m.tri[i + (k + 1) % 3]; sum[a] = sum[a] + m.at[b]; many[a] += 1; }
        for (size_t i = 0; i < w.size(); ++i) if (many[i] > 0) m.at[i] = mix(m.at[i], sum[i] * (1 / many[i]), w[i]);
    }
    m.faces();
}

// Lays an edge along the line where f is nought; what lies below may go.
void split(Form& m, const std::function<float(V, int)>& f, bool keepBelow = true)
{
    std::vector<float> v(m.at.size()); for (size_t i = 0; i < v.size(); ++i) { v[i] = f(m.rest[i], m.bone[i]); if (std::abs(v[i]) < 1e-5f) v[i] = 1e-5f; }
    std::unordered_map<uint64_t, uint32_t> there; std::vector<uint32_t> tri; tri.reserve(m.tri.size() * 5 / 4);
    auto on = [&](uint32_t a, uint32_t b) {
        const auto i = there.emplace(uint64_t(std::min(a, b)) << 32 | std::max(a, b), uint32_t(m.at.size())); if (!i.second) return i.first->second;
        const float t = v[a] / (v[a] - v[b]); m.at.push_back(mix(m.at[a], m.at[b], t)); m.rest.push_back(mix(m.rest[a], m.rest[b], t)); m.out.push_back(unit(mix(m.out[a], m.out[b], t))); m.kind.push_back(m.kind[a]); m.bone.push_back(m.bone[a]); return i.first->second;
    };
    for (size_t i = 0; i + 2 < m.tri.size(); i += 3) {
        uint32_t c[3] = {m.tri[i], m.tri[i + 1], m.tri[i + 2]}; const int up = (v[c[0]] > 0) + (v[c[1]] > 0) + (v[c[2]] > 0);
        if (up == 3 || (up == 0 && keepBelow)) { tri.insert(tri.end(), c, c + 3); continue; }
        if (up == 0) continue;
        while ((v[c[0]] > 0) != (up == 1) || (v[c[1]] > 0) == (up == 1) || (v[c[2]] > 0) == (up == 1)) { const uint32_t f0 = c[0]; c[0] = c[1]; c[1] = c[2]; c[2] = f0; } // the one that is alone comes first
        const uint32_t p = on(c[0], c[1]), q = on(c[0], c[2]);
        if (up == 1 || keepBelow) tri.insert(tri.end(), {c[0], p, q});
        if (up == 2 || keepBelow) tri.insert(tri.end(), {p, c[1], c[2], p, c[2], q});
    }
    m.tri = std::move(tri); m.faces();
}

// What one of them wears and is, put together: a part keeps its stuff.
struct Build {
    std::vector<Figures::Corner> corner; std::vector<uint32_t> index;
    void add(const Form& m, const std::function<float(V, int)>& stuff)
    {
        std::vector<uint32_t> now(m.at.size(), ~0u);
        for (uint32_t i : m.tri) {
            if (now[i] == ~0u) { now[i] = uint32_t(corner.size()); const V p = m.at[i], n = m.out[i], r = m.rest[i]; corner.push_back({{p.x, p.y, p.z}, 1, {n.x, n.y, n.z}, stuff(r, m.bone[i]), {r.x, r.y, r.z}, 0}); }
            index.push_back(now[i]);
        }
    }
    // A cord through points; rest: how far round, how far along (decimetres), and which one it is.
    void cord(const std::vector<V>& way, const std::function<float(float)>& thick, float stuff, float unit1, float which = 0, int sides = 7, int steps = 0, float flat = 1, V up = {0, 0, 1})
    {
        const int n = int(way.size()); if (!steps) steps = (n - 1) * 8; const uint32_t from = uint32_t(corner.size()); float along = 0; V last = way[0];
        auto on = [&](float t) { const float x = clamp1(t) * float(n - 1); const int i = std::min(n - 2, int(x)); const float f = x - float(i); auto g = [&](int j) { return way[size_t(std::clamp(j, 0, n - 1))]; }; const V a = g(i - 1), b = g(i), c = g(i + 1), d = g(i + 2);
            return b + ((c - a) + (a * 2 - b * 5 + c * 4 - d + ((b - c) * 3 + d - a) * f) * f) * (.5f * f); };
        for (int i = 0; i <= steps; ++i) {
            const float t = float(i) / float(steps); const V p = on(t), dir = unit(on(t + .01f) - on(t - .01f)), side = unit(cross(up, dir)), top = cross(dir, side); along += len(p - last); last = p; const float r = thick(t);
            for (int k = 0; k <= sides; ++k) { const float a = 6.2831853f * float(k) / float(sides); const V d = side * std::cos(a) + top * (std::sin(a) * flat), nn = unit(side * (std::cos(a) * flat) + top * std::sin(a)), q = p + d * r; corner.push_back({{q.x, q.y, q.z}, 1, {nn.x, nn.y, nn.z}, stuff, {float(k) / float(sides), along / unit1, which + 2}, 0}); }
        }
        const uint32_t s = uint32_t(sides) + 1; for (uint32_t i = 0; i < uint32_t(steps); ++i) for (uint32_t k = 0; k < uint32_t(sides); ++k) { const uint32_t a = from + i * s + k; index.insert(index.end(), {a, a + 1, a + s, a + 1, a + s + 1, a + s}); }
    }
    // How much light finds its way to every corner: rays through a coarse block of what is there.
    void open(float cell, float reach)
    {
        V lo{9, 9, 9}, hi{-9, -9, -9}; for (const auto& c : corner) { lo = {std::min(lo.x, c.at[0]), std::min(lo.y, c.at[1]), std::min(lo.z, c.at[2])}; hi = {std::max(hi.x, c.at[0]), std::max(hi.y, c.at[1]), std::max(hi.z, c.at[2])}; }
        const int nx = int((hi.x - lo.x) / cell) + 3, ny = int((hi.y - lo.y) / cell) + 3, nz = int((hi.z - lo.z) / cell) + 3; std::vector<uint8_t> full(size_t(nx) * size_t(ny) * size_t(nz));
        auto slot = [&](V p) { const int x = int((p.x - lo.x) / cell + 1), y = int((p.y - lo.y) / cell + 1), z = int((p.z - lo.z) / cell + 1); return x < 0 || y < 0 || z < 0 || x >= nx || y >= ny || z >= nz ? size_t(-1) : (size_t(z) * size_t(ny) + size_t(y)) * size_t(nx) + size_t(x); };
        auto at = [&](uint32_t i) { return V{corner[i].at[0], corner[i].at[1], corner[i].at[2]}; };
        for (size_t i = 0; i + 2 < index.size(); i += 3) { const V a = at(index[i]), b = at(index[i + 1]), c = at(index[i + 2]); full[slot(a)] = 1; full[slot((a + b + c) * (1 / 3.f))] = 1; full[slot((a + b) * .5f)] = 1; full[slot((b + c) * .5f)] = 1; full[slot((a + c) * .5f)] = 1; }
        std::vector<V> ray; for (int i = 0; i < 40; ++i) { const float y = 1 - (float(i) + .5f) / 20, r = std::sqrt(1 - y * y), a = float(i) * 2.399963f; ray.push_back({r * std::cos(a), y, r * std::sin(a)}); }
        for (auto& c : corner) {
            const V p{c.at[0], c.at[1], c.at[2]}, n{c.out[0], c.out[1], c.out[2]}; float got = 0, all = 0;
            for (V d : ray) { const float w = dot(d, n); if (w < .12f) continue; all += w; float free = 1; for (float s = cell * 2.3f; s < reach; s += cell) { const size_t k = slot(p + n * (cell * .8f) + d * s); if (k == size_t(-1)) break; if (full[k]) { free = s / reach * .5f; break; } } got += w * free; }
            c.open = all > 0 ? got / all : 1;
            float through = 0; for (V d : {V{.80f, .34f, -.15f}, V{.78f, .22f, .05f}, V{.74f, .48f, -.30f}, V{.88f, .10f, -.20f}, V{.70f, .40f, .12f}}) { d = unit(d); bool free = true; for (float s = cell * 2.6f; s < .5f && free; s += cell) { const size_t k = slot(p + n * cell + d * s); if (k == size_t(-1)) break; free = !full[k]; } through += free * .2f; }
            c.own = through;
        }
    }
    Figures::Mesh done() { return {std::move(corner), {}, std::move(index)}; }
};
}

// ---- The two who hold each other. Measured in the recording 56 s before the bird: 855 of its points to a figure's height ----
Figures::Mesh Figures::couple()
{
    constexpr float U = 1 / 855.f, k = 50 * U; auto at = [](float x, float y, float z) { return V{(x - 300) * U, (452 - y) * U, z * U}; };
    Build all; const V in{0, 0, .17f}; // between the hips
    auto armBone = [](int b) { static const std::vector<uint8_t> is = [] { std::vector<uint8_t> v(256); for (const char* s : {".L", ".R"}) { for (const char* n : {"upperarm01", "upperarm02", "lowerarm01", "lowerarm02", "wrist"}) v[size_t(Body::bone((std::string(n) + s).c_str()))] = 1; for (int f = 1; f <= 5; ++f) { if (f > 1) v[size_t(Body::bone(("metacarpal" + std::to_string(f - 1) + s).c_str()))] = 1; for (int j = 1; j <= 3; ++j) v[size_t(Body::bone(("finger" + std::to_string(f) + "-" + std::to_string(j) + s).c_str()))] = 1; } } v[0] = 0; return v; }(); return is[size_t(b)] != 0; };
    auto edges = [](Form& m, std::initializer_list<float> at1, const std::function<float(float)>& y0, int side = 0) { for (float y : at1) for (float d : {-.022f, .022f}) split(m, [&](V r, int) { return side * r.x < 0 ? 1.f : y0(r.y) - y - d; }); };
    // A boot as the recording shows them: a full rounded toe, a flat sole that stands out a little, hardly any heel, no waist.
    auto sole = [](Form& m, const Body::Pose& p, const std::function<float(float)>& y0, float from, float to, float heel) {
        struct Foot { float z0 = 9, z1 = -9, heelX = 0, toeX = 0, heelN = 0, toeN = 0; } both[2];
        for (const V& r : m.rest) if (y0(r.y) < -7.9f) { Foot& f = both[r.x > 0]; f.z0 = std::min(f.z0, r.z); f.z1 = std::max(f.z1, r.z); }
        for (const V& r : m.rest) if (y0(r.y) < -7.9f) { Foot& f = both[r.x > 0]; const float u = (r.z - f.z0) / std::max(.1f, f.z1 - f.z0); if (u < .25f) { f.heelX += r.x; ++f.heelN; } if (u > .60f && u < .85f) { f.toeX += r.x; ++f.toeN; } }
        for (size_t i = 0; i < m.at.size(); ++i) {
            const V r = m.rest[i]; const float y = y0(r.y); if (y > -7.0f) continue;
            const Foot& f = both[r.x > 0]; const char* b = r.x > 0 ? "foot.L" : "foot.R";
            const float u = clamp1((r.z - f.z0) / std::max(.1f, f.z1 - f.z0)), xh = f.heelX / std::max(1.f, f.heelN), xt = f.toeX / std::max(1.f, f.toeN), mid = mix(xh, xt, clamp1((u - .12f) / .60f)), low = 1 - ss(-7.75f, -7.1f, y);
            const float end = std::max(0.f, (u - .80f) / .20f), wide = mix(1.10f, 1.06f, ss(.15f, .5f, u)) * mix(1.f, 1.05f, ss(.50f, .72f, u)) * std::sqrt(1 - .62f * end * end);
            const float high = std::max(0.f, y - from), dx = (r.x - mid) * (wide - 1) * low + (y <= from ? (r.x > mid ? .035f : -.035f) * (1 - .6f * end) : 0.f), dz = (r.z - .10f) * .13f * low;
            const float under = to + .07f * ss(.86f, 1.f, u) - heel * (1 - ss(.27f, .30f, u));
            const float dy = y <= from ? under - y : high * .62f * ss(.45f, .78f, u) * (1 - .35f * end * end) * (1 - ss(.35f, .75f, high)); // the toe stands full over the toes
            m.at[i] = m.at[i] + turned(p.way(b), V{dx, dy, dz}) * p.scale;
        }
        m.faces(); };
    auto shut = [](Form& m, float k) { for (size_t i = 0; i < m.at.size(); ++i) if (m.kind[i] == Body::Eye) { m.at[i] = m.at[i] + m.out[i] * (.034f * k); } }; // closed eyes: the lids are the balls themselves
    auto downArm = [](V r) { return (std::abs(r.x) - 1.55f) * .67f + (4.56f - r.y) * .74f; }; // how far from the shoulder, in decimetres
    { // In white
        const float legs = 1.20f; static const Body body = Body::longer(false, legs); auto y0 = [legs](float y) { return Body::plain(y, legs); };
        auto stand = [&](Body::Pose& p) { p.turn("root", -16, 94, 0); p.spine(17, -36, 12); p.neck(27, 2, 2); p.turn("head", -21, 0, 0); };
        Body::Pose first(body, {}, k); stand(first); Body::Pose p(body, at(298, 396, -70) - first.place("root", in), k); stand(p);
        p.arm('R', at(394, 193, 104), at(298, 262, 135)); p.hand('R', {.34f, .88f, -.34f}, {-.58f, -.14f, -.80f}, 36, 1, 10);
        p.arm('L', at(437, 254, 66), at(446, 236, -130)); p.hand('L', {-.90f, .36f, .24f}, {-.32f, -.12f, -.94f}, 16, 8, 20);
        p.leg('R', at(474, 802, -70), at(500, 600, -100)); p.leg('L', at(494, 772, -130), at(476, 592, -180)); p.foot('R', {.93f, -.17f, .32f}, {-.18f, -.98f, 0}); p.foot('L', {.92f, -.24f, .26f}, {-.25f, -.97f, 0});
        // skin: the head, the bare arm, the hands
        Form skin = p.mesh(); skin.keep([&](V r, int b) { return (r.y > 5.3f && std::abs(r.x) < 1.4f) || (armBone(b) && downArm(r) > .8f); });
        shut(skin, k); all.add(finer(skin), [](V, int) { return float(Skin); });
        // cloth
        Form c = p.mesh(true); c.keep([&](V r, int b) { return !(armBone(b) && downArm(r) > 1.9f); }); calm(c, 6, [&](V r, int) { return y0(r.y) < -7.6f ? .6f : 0.f; });
        c = finer(finer(c)); split(c, [&](V r, int b) { return armBone(b) ? 1.42f - downArm(r) : 1.f; }, false); edges(c, {1.9f, .95f, .55f, -4.55f, -4.9f, -6.6f, -7.0f, -7.98f}, y0);
        c.swell([&](V r, int b) {
            const float y = y0(r.y); if (armBone(b)) return .10f + .05f * ss(1.18f, 1.22f, downArm(r));
            const float around = std::atan2(r.x - (r.x > 0 ? 1.2f : -1.2f), r.z - .3f);
            float s = .05f + .05f * within(y, 5.4f, 6.2f, .05f) + .05f * within(y, .95f, 1.9f, .02f) + .12f * within(y, .55f, .95f, .02f); // collar, corset, belt
            if (y < .55f) {
                // it hangs loose over the knee and gathers above the strap: roll upon roll, each with a sharp crease under it
                const float s0 = r.x > 0 ? 40.f : 0.f, slack = noise({around * .9f + s0, y * .8f, 1}), turn1 = y * 1.75f + .45f * std::sin(around - (r.x > 0 ? 1.2f : 2.4f)) + .8f * noise({around * .7f + s0, y * .55f, 7}), roll = std::pow(std::abs(std::sin(turn1 * 3.14159f)), .62f), little = 1 - std::abs(2 * noise({around * 1.6f + s0, y * 3.2f + std::sin(around) * .8f, 9}) - 1);
                const float baggy = ss(-1.1f, -2.3f, y) * (1 - ss(-4.60f, -4.75f, y)), crease2 = little * little;
                s = .06f + .05f * ss(-.2f, -1.6f, y) + baggy * ((.07f + .10f * slack) * roll + .05f * crease2 - .02f) + (1 - baggy) * .035f * crease2 * ss(.3f, -.4f, y);
                s += .07f * within(y, -4.9f, -4.55f, .02f) + (.04f + .04f * crease2) * within(y, -6.6f, -4.9f, .02f); // straps under the knee, gaiters
                s += .045f * (1 - ss(-6.62f, -6.58f, y)) * ss(-7.9f, -7.2f, y) + .05f * within(y, -7.0f, -6.6f, .02f); // boots
            }
            return s;
        }, k); sole(c, p, y0, -8.05f, -8.21f, .05f); calm(c, 3, [&](V r, int) { return y0(r.y) < -7.75f ? .6f : 0.f; });
        for (V& q : c.rest) q.y = y0(q.y);
        all.add(c, [&](V r, int b) { const float y = r.y; return float(armBone(b) || y > .95f ? Top : y > .55f ? WhiteLeather : y > -6.62f ? Trousers : WhiteLeather); });
        // hair: combed back tight, a tail
        Form h = p.mesh(); h.keep([](V r, int) { return r.y > 6.5f && std::abs(r.x) < .86f && r.z < 1.45f; }); h = finer(h); split(h, [](V r, int) { return r.y - 6.98f - .30f * ss(.7f, 1.4f, r.z) - .12f * std::sin(r.z * 2.2f); }, false);
        h.swell([](V r, int) { const float in1 = r.y - 6.98f - .30f * ss(.7f, 1.4f, r.z) - .12f * std::sin(r.z * 2.2f); return .015f + .085f * ss(0, .22f, in1) + .03f * noise({r.x * 7, r.z * 1.2f, 4}); }, k);
        all.add(h, [](V, int) { return float(Hair); });
        std::mt19937 rng(5); std::uniform_real_distribution<float> uni(-1, 1);
        const V tie = p.place("head", {0, 7.12f, -.62f}); all.cord({p.place("head", {0, 7.10f, -.42f}), tie, p.place("head", {0, 7.02f, -.80f})}, [&](float) { return .17f * k; }, Hair, k, 1, 12, 8);
        auto from = [&](float x, float y, float z) { return tie + V{x * U, -y * U, z * U}; };
        for (int i = 0; i < 7; ++i) { const float a = 6.2832f * float(i) / 6, q = i < 6 ? 1.f : 0.f, x = q * std::cos(a), z = q * std::sin(a); all.cord({from(1.5f * x, 0, 2 * z), from(-6 + 4 * x, 16, 5 * z), from(-8 + 6 * x, 42, 7 * z), from(-3 + 5 * x, 66, 6 * z)}, [&](float t) { return (.15f + .03f * std::sin(t * 3) - .13f * ss(.7f, 1.f, t)) * k; }, Hair, k, 200 + float(i), 12, 18); }
        for (int i = 0; i < 110; ++i) {
            const float a = uni(rng), b = uni(rng), l = .8f + .2f * uni(rng);
            all.cord({from(3 * a, 2 * b, 3 * b), from(-6 + 8 * a, 14, 8 * b), from(-8 + 12 * a, 44 * l, 12 * b), from(-1 + 13 * a, 76 * l, 12 * b)}, [&](float t) { return (.030f - .020f * t * t) * k; }, Hair, k, 2 + float(i), 5, 14);
        }
        for (int i = 0; i < 5; ++i) { const float a = .5f * float(i) - 1; all.cord({from(0, 0, -3), from(-6 + 3 * a, 28, -4 + 5 * a), from(-11 + 5 * a, 62, -24 + 8 * a), from(-38 + 6 * a, 98, -44 + 8 * a), from(-58 + 8 * a, 136 + 7 * std::sin(a * 5), 9 * a)}, [&](float t) { return (.115f - .100f * t * t) * k; }, Hair, k, 210 + float(i), 8, 18); }
        for (int i = 0; i < 36; ++i) { const float a = uni(rng), b = uni(rng); all.cord({from(0, 0, -3), from(-6 + 5 * a, 28, -4 + 8 * b), from(-11 + 7 * a, 62 + 6 * b, -24 + 10 * b), from(-38 + 8 * a, 98 + 6 * b, -44 + 10 * b), from(-58 + 11 * a, 134 + 14 * b, 0 + 10 * b)}, [&](float t) { return (.056f - .044f * t) * k; }, Hair, k, 70 + float(i), 4, 18); }
    }
    { // In black
        const float legs = 1.30f; static const Body body = Body::longer(false, legs); auto y0 = [legs](float y) { return Body::plain(y, legs); };
        auto stand = [&](Body::Pose& p) { p.turn("root", -40, -134, 2); p.spine(86, 12, 14); p.neck(60, -8, 10); };
        Body::Pose first(body, {}, k); stand(first); Body::Pose p(body, at(396, 358, 20) - first.place("root", in), k); stand(p);
        p.arm('L', at(206, 256, 58), at(338, 262, 96)); p.hand('L', {-.70f, -.10f, -.70f}, {.65f, 0, -.75f}, 20, 2, 15);
        p.arm('R', at(204, 302, -66), at(280, 240, -130)); p.hand('R', {.05f, .02f, 1.f}, {1.f, 0, -.05f}, 26, 3, 20);
        p.leg('L', at(95, 786, 60), at(160, 548, 90)); p.leg('R', at(184, 766, 0), at(250, 560, 40)); p.foot('L', {-.84f, -.38f, .40f}, {.40f, -.91f, -.02f}); p.foot('R', {-.70f, -.44f, .56f}, {.44f, -.88f, -.14f});
        Form skin = p.mesh(); skin.keep([&](V r, int b) { return armBone(b) && downArm(r) > 4.0f; });
        shut(skin, k); all.add(finer(skin), [&](V r, int) { return float(r.x > 1.6f ? Leather : DarkSkin); });
        // Her head lies on the other's far shoulder and looks out behind the tail: nobody sees the neck, so it stands by itself.
        auto look = [&](Body::Pose& q) { q.turn("root", 4, -28, -8); }; Body::Pose level(body, {}, k); look(level); Body::Pose head(body, at(262, 91, -96) - level.place("head", {0, 7.0f, .5f}), k); look(head);
        Form face = head.mesh(); face.keep([](V r, int) { return r.y > 5.4f && std::abs(r.x) < 1.4f; }); shut(face, k); all.add(finer(face), [](V, int) { return float(DarkSkin); });
        Form c = p.mesh(true); c.keep([&](V r, int b) { return !(armBone(b) && downArm(r) > 4.5f); }); split(c, [&](V r, int) { return 5.42f - r.y; }, false); calm(c, 40, [&](V r, int b) { return armBone(b) || std::abs(r.x) > 1.3f || r.y < -1.3f || r.y > 3.2f || r.z > .4f ? 0.f : .8f * (1 - ss(.9f, 1.3f, std::abs(r.x))); }); calm(c, 6, [&](V r, int) { return y0(r.y) < -7.6f ? .6f : 0.f; }); c = finer(finer(c)); split(c, [&](V r, int b) { return armBone(b) ? 4.4f - downArm(r) : 1.f; }, false); edges(c, {.95f, .52f, -5.5f, -5.85f, -6.4f, -6.65f, -7.05f, -7.3f, -7.98f}, y0); edges(c, {-1.70f, -1.95f, -3.35f, -3.55f}, y0, 1); edges(c, {-2.7f, -2.9f, -3.1f, -3.3f}, y0, -1);
        c.swell([&](V r, int b) {
            const float y = y0(r.y); if (armBone(b)) { const float d = downArm(r); return .07f + .03f * ss(2.6f, 2.9f, d); }
            float s = .06f + .03f * within(y, .95f, 5.2f, .03f) + .13f * within(y, .52f, .95f, .025f);
            if (y < .5f) {
                s = .04f + .02f * noise({r.x * 2, y * 2, r.z * 2});
                s += r.x > 0 ? .03f * within(y, -1.95f, -1.70f, .02f) + .025f * within(y, -3.55f, -3.35f, .02f) : .025f * within(y, -2.9f, -2.7f, .02f) + .025f * within(y, -3.3f, -3.1f, .02f);
                s += .075f * (1 - ss(-5.52f, -5.48f, y)) * ss(-7.9f, -7.2f, y) + .04f * (within(y, -5.85f, -5.6f, .02f) + within(y, -6.65f, -6.4f, .02f) + within(y, -7.3f, -7.05f, .02f));
            }
            return s;
        }, k); sole(c, p, y0, -8.05f, -8.21f, .07f); calm(c, 3, [&](V r, int) { return y0(r.y) < -7.75f ? .6f : 0.f; });
        for (V& q : c.rest) q.y = y0(q.y);
        all.add(c, [&](V r, int b) { return float(armBone(b) && downArm(r) > 1.7f ? Sleeve : Leather); });
        Form h = head.mesh(); h.keep([](V r, int) { return r.y > 5.8f && r.z < 1.45f && std::abs(r.x) < .90f; }); h = finer(h); split(h, [](V r, int) { return r.y - 6.12f - .85f * ss(-.05f, .35f, r.z) - .45f * ss(.9f, 1.4f, r.z); }, false);
        h.swell([](V r, int) { return .10f + .16f * noise({r.x * 9, r.y * 9, r.z * 9}); }, k); all.add(h, [](V, int) { return float(DarkHair); });
        // two thin braids down her back
        const std::vector<std::vector<V>> down = {{at(300, 92, -70), at(338, 98, -14), at(360, 118, 20), at(384, 146, 34), at(402, 180, 40), at(410, 220, 44), at(424, 262, 40), at(444, 306, 36), at(458, 352, 30)}, {at(300, 98, -66), at(334, 104, -4), at(350, 124, 34), at(356, 150, 52), at(368, 176, 56), at(394, 214, 52), at(408, 250, 48)}};
        for (size_t b = 0; b < down.size(); ++b) for (int s = 0; s < 3; ++s) {
            std::vector<V> way; const auto& d = down[b]; const int n = 46 + 20 * int(1 - b); for (int i = 0; i <= n; ++i) { const float t = float(i) / float(n) * float(d.size() - 1); const int j = std::min(int(d.size()) - 2, int(t)); const float a = t * 5.2f + float(s) * 2.0944f; const V q = mix(d[size_t(j)], d[size_t(j) + 1], t - float(j)), dir = unit(d[size_t(j) + 1] - d[size_t(j)]), side = unit(cross(dir, {0, 0, 1})); way.push_back(q + side * (std::sin(a) * 4.6f * U) + cross(side, dir) * (std::sin(2 * a) * 2.4f * U)); }
            all.cord(way, [&](float t) { return .066f * k * (1 - .5f * ss(.93f, 1.f, t)); }, DarkHair, k, 1 + float(b * 3) + float(s), 6, n * 2);
        }
    }
    all.open(.012f, .16f);
    return all.done();
}
// ---- The one who is made of light, as she is 24 s before the bird; and 34 s before it: arms spread, face turned up, eyes shut. 1095 points to her height ----
namespace {
// Threads of light run over her: across them (0) and along them (1). On the arms they run round, in decimetres; elsewhere as one sees them from the front, in
// fiftieths of the picture's points: level over the hips, falling to her left over the ribs, combed down the thighs, rising along the shins.
void flow(Figures::Corner& c)
{
    if (c.stuff == Figures::GlowEye) return;
    const float x = c.rest[0], y = c.rest[1], z = c.rest[2], ax = std::abs(x), q = (ax - 1.55f) * .74f + (y - 4.56f) * .67f, d = (ax - 1.55f) * .67f + (4.56f - y) * .74f;
    if (d > -.1f && std::abs(q) < 1.1f && ax > 1.35f && y > -1.6f) { const float round = std::atan2(z + .1f, q); c.open = d + (x < 0 ? .34f : -.28f) * q + .20f * std::sin(round); c.own = round * .55f + 60; return; }
    const float X = c.at[0] * 1095 + 325, Y = 597 - c.at[1] * 1095; auto way = [Y](std::initializer_list<std::pair<float, float>> k) { auto i = k.begin(), last = i; for (; i != k.end(); last = i++) if (Y < i->first) return i == k.begin() ? i->second : mix(last->second, i->second, (Y - last->first) / (i->first - last->first)); return last->second; };
    const float middle = way({{470, 352}, {600, 380}, {740, 392}}), left = way({{430, 232}, {540, 238}, {600, 262}, {670, 290}, {740, 306}}), right = way({{470, 455}, {560, 448}, {650, 428}, {740, 402}});
    const float body = way({{215, .55f}, {260, .75f}, {330, .60f}, {390, .32f}, {470, .22f}}) * (X - 340), t = x < 0 ? clamp1((X - left) / (middle - left)) : clamp1((X - middle) / (right - middle)), thigh = x < 0 ? way({{450, 55}, {620, 125}}) * (.35f * t + .65f * t * t) - 12 : -30 + 170 * (.12f * t + .88f * t * t * t);
    const float s = clamp1((X - way({{780, 300}, {1010, 308}})) / way({{780, 92}, {1010, 58}})), shin = -way({{800, 95}, {980, 60}, {1030, 14}, {1100, 20}}) * std::sqrt(s);
    c.open = (Y - mix(mix(body, thigh, ss(430, 540, Y)), shin, ss(700, 800, Y))) * .02f; c.own = (X + mix(.65f, -.9f, ss(700, 800, Y)) * Y) * .02f;
}
Figures::Mesh glowing(bool first)
{
    constexpr float U = 1 / 1095.f, k = 50 * U; auto at = [](float x, float y, float z) { return V{(x - 325) * U, (597 - y) * U, z * U}; };
    const float legs = 1.575f; static const Body body = Body::longer(false, legs, 1.17f); auto y0 = [legs](float y) { return Body::plain(y, legs); };
    auto armBone = [](V r) { return std::abs(r.x) > 1.35f && r.y > -1.6f && std::abs((std::abs(r.x) - 1.55f) * .74f + (r.y - 4.56f) * .67f) < 1.1f; }; auto downArm = [](V r) { return (std::abs(r.x) - 1.55f) * .67f + (4.56f - r.y) * .74f; };
    Build all; const V in{0, 0, .17f};
    auto stand = [&](Body::Pose& p) { p.turn("root", -4, 4, 4); p.spine(-10, -3, first ? 4.f : -2.f); for (const char* s : {"clavicle.L", "clavicle.R"}) p.turn(s, 0, 0, s[9] == 'L' ? 9.f : -9.f); if (first) p.neck(-20, 30, 12); else p.neck(1, 2, -3); };
    Body::Pose zero(body, {}, k); stand(zero); Body::Pose p(body, at(340, 472, 0) - zero.place("root", in), k); stand(p);
    if (first) {
        p.arm('R', at(118, 446, 50), at(100, 330, -90)); p.hand('R', {-.10f, -.98f, .10f}, {.55f, -.15f, -.80f}, 24, 5, 14);
        p.arm('L', at(496, 452, 40), at(490, 330, -100)); p.hand('L', {.72f, -.66f, .12f}, {-.55f, -.45f, -.70f}, 15, 9, 10);
    } else {
        p.arm('R', at(160, 474, 40), at(150, 340, -90)); p.hand('R', {-.03f, -.99f, .12f}, {.85f, 0, -.50f}, 20, 4, 14);
        p.arm('L', at(468, 484, 30), at(470, 360, -110)); p.hand('L', {.30f, -.95f, .10f}, {-.80f, -.2f, -.45f}, 16, 5, 12);
    }
    p.leg('R', at(340, 1044, 40), at(470, 760, 90)); p.leg('L', at(326, 930, -320), at(420, 780, 140));
    p.foot('R', {-.03f, -.93f, .36f}, {0, -.36f, -.93f}, -6); p.foot('L', {.05f, -.95f, .12f}, {0, -.12f, -.99f});
    auto wider = [&](Form& m) { const V side = turned(p.way("head"), V{1, 0, 0}); for (size_t i = 0; i < m.at.size(); ++i) m.at[i] = m.at[i] + side * (m.rest[i].x * .10f * ss(5.7f, 6.4f, m.rest[i].y) * ss(1.4f, 1.1f, std::abs(m.rest[i].x)) * k); }; // her face is broader than the model's
    auto plain = [&](Form& m) { for (V& r : m.rest) r.y = y0(r.y); };
    // the head and the neck, the hands, the feet; the rest is smooth
    Form skin = p.mesh(); skin.keep([&](V r, int) { return (r.y > 5.2f && std::abs(r.x) < 1.35f) || (armBone(r) && downArm(r) > 3.2f) || y0(r.y) < -7.0f; });
    if (first) for (size_t i = 0; i < skin.at.size(); ++i) if (skin.kind[i] == Body::Eye) skin.at[i] = skin.at[i] + skin.out[i] * (.034f * k);
    for (size_t i = 0; i < skin.at.size(); ++i) if (skin.kind[i] == Body::Eye) skin.bone[i] = 255;
    wider(skin);     skin = finer(finer(skin)); plain(skin); all.add(skin, [](V, int b) { return float(b == 255 ? Figures::GlowEye : Figures::Glow); });
    Form c = p.mesh(true); c.keep([&](V r, int) { return !(armBone(r) && downArm(r) > 3.6f) && y0(r.y) > -7.35f; });
    calm(c, 14, [&](V r, int) { return armBone(r) || r.y > 4.6f ? 0.f : .7f * std::max(ss(1.5f, 2.6f, r.y) * ss(4.6f, 4.0f, r.y) * ss(-.3f, .5f, r.z), ss(.6f, -.2f, r.y) * ss(-1.8f, -1.0f, y0(r.y)) * ss(1.1f, .6f, std::abs(r.x))); }); // a smooth figure, as of glass
    c = finer(c); c.swell([&](V r, int) { if (armBone(r)) return .06f * ss(1.2f, .2f, downArm(r)) - .10f * ss(2.4f, 3.5f, downArm(r)); const float y = y0(r.y); return .02f + .22f * ss(.35f, 1.5f, std::abs(r.x)) * ss(2.3f, .2f, y) * ss(-3.4f, -.6f, y) + .12f * ss(.6f, 1.2f, std::abs(r.x)) * within(y, 1.0f, 3.4f, .8f) + .07f * ss(-3.6f, -2.f, y) * ss(.3f, -.6f, y); }, k); calm(c, 3, [&](V r, int) { return !armBone(r) && std::abs(y0(r.y) + .3f) < 2.4f ? .5f : 0.f; }); plain(c); all.add(c, [](V, int) { return float(Figures::Glow); });
    if (!first) for (auto& v : all.corner) flow(v);
    // Hair: parted in the middle, it falls beside her face and is blown outwards over the shoulders.
    Form h = p.mesh(); h.keep([](V r, int) { return r.y > 6.3f && std::abs(r.x) < .95f && r.z < 1.5f; }); h = finer(h); split(h, [](V r, int) { return r.y - 6.95f - 1.02f * ss(.55f, 1.35f, r.z) + .25f * ss(0, .5f, std::abs(r.x)) * ss(.8f, 1.3f, r.z); }, false);
    wider(h); h.swell([](V r, int) { const float in1 = r.y - 6.95f - 1.02f * ss(.55f, 1.35f, r.z); return .03f + .13f * ss(-.1f, .35f, in1) * ss(.02f, .22f, std::abs(r.x)); }, k); all.add(h, [](V, int) { return float(Figures::GlowHair); });
    std::mt19937 rng(11); std::uniform_real_distribution<float> uni(0, 1);
    auto put = [&](V r) { const float w = ss(5.0f, 6.9f, r.y); return p.place("spine01", r) * (1 - w) + p.place("head", r) * w; }; // the ends stay with the shoulders
    for (int i = 0; i < 760; ++i) {
        const float s = i % 2 ? 1.f : -1.f, inner = i >= 620 ? 1.f : 0.f, a = inner > 0 ? 0.f : std::pow(uni(rng), .8f), b = inner > 0 ? 1.1f + .4f * uni(rng) : uni(rng), c1 = uni(rng), j = uni(rng) - .5f; // a: from beside the face to the outermost; b: how far back it grows
        const float front = 1.30f - 1.45f * b * (.3f + .7f * a), z1 = mix(1.36f, .15f, b), wide = a * (1 - .15f * b), wave = .10f * std::sin(c1 * 40);
        auto g = [&](V in1, V out1) { return mix(in1, out1, wide); };
        std::vector<V> way = {{.02f * s, 8.24f - .30f * ss(.8f, 1.4f, front), front}, g({.34f, 8.02f, front + .10f}, {.56f, 8.15f, front - .10f}), g({.66f, 7.56f, z1 - .02f}, {1.06f, 7.72f, z1 * .7f}), g({.76f, 6.92f, z1}, {1.40f, 7.02f, z1 * .55f}), g({.70f, 6.25f, z1 * .95f}, {1.68f, 6.30f, z1 * .4f}),
            g({.74f, 5.62f, .95f + .2f * z1}, {2.05f, 5.70f, .1f + .2f * z1}), g({1.00f + .3f * c1, 5.05f, 1.02f}, {2.45f + .30f * c1, 5.50f + .22f * j, -.05f}), g({1.35f + .5f * c1, 4.62f + .3f * j, .95f}, {2.65f + .60f * c1 + (s > 0 ? .3f : 0.f), 5.44f + .30f * j + .10f * c1 + (s > 0 ? .25f : .05f), -.2f})};
        if (i % 3 == 0) way.pop_back(); // some end sooner
        for (size_t n = 1; n < way.size(); ++n) { V& v = way[n]; if (n > 1) v.x += wave * float(n) * .12f + .05f * j; if (inner > 0 && n > 1) { v.x *= .15f + .9f * c1; v.z = -.15f - .25f * j; } v.x *= s; v = put(v); } // the last ones fill the back of her neck
        way[0] = put(way[0]); const float thin = .6f + .5f * c1; const size_t n0 = all.corner.size();
        all.cord(way, [&](float t) { return (.125f + .04f * std::sin(t * 5)) * thin * (1 - .93f * ss(.35f, .95f, t)) * k; }, Figures::GlowHair, k, 2 + float(i), 6, 22, .38f, {0, 0, 1});
        for (size_t n = n0; n < all.corner.size(); ++n) all.corner[n].open = a; // how far outside
    }
    return all.done();
}
}
Figures::Mesh Figures::light()
{
    Mesh now = glowing(false); now.before = glowing(true).corner; if (now.before.size() != now.corner.size()) now.before = now.corner;
    return now;
}
