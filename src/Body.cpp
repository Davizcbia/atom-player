#include "Body.h"
#include <array>
#include <cstdio>
#include <cstring>
#include <unordered_map>

namespace {
struct Shared { std::vector<std::string> name; std::vector<int> above; std::vector<std::array<uint8_t, 8>> held; std::vector<std::array<uint16_t, 4>> quad; std::vector<uint8_t> kind, cornerKind; } shared;
Body both[2];
int side(char s) { return s == 'L' ? 1 : -1; }
}

int Body::bone(const char* name)
{
    for (size_t i = 0; i < shared.name.size(); ++i) if (shared.name[i] == name) return int(i);
    return 0;
}
const Body& Body::get(bool man) { return both[man]; }
constexpr float kHip = -.4f, kAnkle = -7.4f;
Body Body::longer(bool man, float k, float arms)
{
    Body b = both[man]; auto y = [k, arms](V& p) {
        const float ax = std::abs(p.x), d = (ax - 1.55f) * .67f + (4.56f - p.y) * .74f; float& v = p.y;
        if (ax > 2.4f || d < 0 || v > kHip) { // the arms hang out to the sides: down them to the wrist
            const float w = std::clamp((ax - 1.35f) * 2.5f, 0.f, 1.f), more = std::clamp(d, 0.f, 4.1f) * (arms - 1) * w; p.x += (p.x < 0 ? -.67f : .67f) * more; v -= .74f * more; return;
        }
        v = v > kAnkle ? kHip + (v - kHip) * k : v + (kAnkle - kHip) * (k - 1);
    };
    for (V& v : b.rest_) y(v);
    for (V& v : b.head) y(v);
    for (V& v : b.tail) y(v);
    return b;
}
float Body::plain(float v, float k) { const float low = kHip + (kAnkle - kHip) * k; return v > kHip ? v : v > low ? kHip + (v - kHip) / k : v - (kAnkle - kHip) * (k - 1); }

bool Body::load(const std::string& file)
{
    if (!shared.name.empty()) return true;
    FILE* f = std::fopen(file.c_str(), "rb");
    if (!f) return false;
    std::vector<uint8_t> all; std::fseek(f, 0, SEEK_END); all.resize(size_t(std::max(0l, std::ftell(f)))); std::fseek(f, 0, SEEK_SET);
    const bool read = std::fread(all.data(), 1, all.size(), f) == all.size(); std::fclose(f);
    size_t at = 0;
    auto take = [&](void* to, size_t n) { if (at + n > all.size()) { at = all.size() + 1; std::memset(to, 0, n); } else { std::memcpy(to, &all[at], n); at += n; } };
    char mark[4]; uint32_t n[4]; take(mark, 4); take(n, 16);
    if (!read || std::memcmp(mark, "BODY", 4) || n[0] != 2 || n[1] > 200 || n[2] > 65535 || n[3] > 200000) return false;
    Shared s;
    for (uint32_t i = 0; i < n[1]; ++i) { char b[17] = {}; uint8_t p; take(b, 16); take(&p, 1); s.name.push_back(b); s.above.push_back(p == 255 ? -1 : p); }
    for (Body& b : both) {
        for (uint32_t i = 0; i < n[1]; ++i) { V h, t; take(&h, 12); take(&t, 12); b.head.push_back(h); b.tail.push_back(t); }
        for (uint32_t i = 0; i < n[2]; ++i) { int16_t c[3]; take(c, 6); const float k = 9.f / 32767; b.rest_.push_back({c[0] * k, c[1] * k, c[2] * k}); }
    }
    s.held.resize(n[2]); for (auto& h : s.held) take(h.data(), 8);
    s.cornerKind.assign(n[2], 0);
    for (uint32_t i = 0; i < n[3]; ++i) { uint8_t k; std::array<uint16_t, 4> q; take(&k, 1); take(q.data(), 8); for (uint16_t c : q) { if (c >= n[2]) return false; s.cornerKind[c] = k; } s.kind.push_back(k); s.quad.push_back(q); }
    if (at > all.size()) return false;
    shared = std::move(s);
    return true;
}

void Body::Mesh::faces()
{
    out.assign(at.size(), {});
    for (size_t i = 0; i + 2 < tri.size(); i += 3) { const V n = cross(at[tri[i + 1]] - at[tri[i]], at[tri[i + 2]] - at[tri[i]]); for (size_t k = 0; k < 3; ++k) out[tri[i + k]] = out[tri[i + k]] + n; }
    for (V& n : out) n = unit(n);
}
void Body::Mesh::add(const Mesh& o)
{
    const uint32_t from = uint32_t(at.size());
    at.insert(at.end(), o.at.begin(), o.at.end()); rest.insert(rest.end(), o.rest.begin(), o.rest.end()); out.insert(out.end(), o.out.begin(), o.out.end());
    kind.insert(kind.end(), o.kind.begin(), o.kind.end()); bone.insert(bone.end(), o.bone.begin(), o.bone.end());
    for (uint32_t i : o.tri) tri.push_back(from + i);
}

void Body::Mesh::swell(const std::function<float(V, int)>& much, float scale) { for (size_t i = 0; i < at.size(); ++i) at[i] = at[i] + out[i] * (much(rest[i], bone[i]) * scale); faces(); }
void Body::Mesh::keep(const std::function<bool(V, int)>& those)
{
    std::vector<uint8_t> in(at.size()); for (size_t i = 0; i < at.size(); ++i) in[i] = those(rest[i], bone[i]);
    size_t n = 0; for (size_t i = 0; i + 2 < tri.size(); i += 3) if (in[tri[i]] && in[tri[i + 1]] && in[tri[i + 2]]) { for (size_t k = 0; k < 3; ++k) tri[n + k] = tri[i + k]; n += 3; }
    tri.resize(n);
}

void Body::Mesh::close()
{
    std::unordered_map<uint64_t, int> edge; auto key = [](uint32_t a, uint32_t b) { return uint64_t(a) << 32 | b; };
    for (size_t i = 0; i + 2 < tri.size(); i += 3) for (size_t k = 0; k < 3; ++k) edge[key(tri[i + k], tri[i + (k + 1) % 3])] = 1;
    std::unordered_map<uint32_t, uint32_t> next; // round a hole, the other way than its faces go
    for (const auto& e : edge) { const uint32_t a = uint32_t(e.first >> 32), b = uint32_t(e.first); if (!edge.count(key(b, a))) next[b] = a; }
    while (!next.empty()) {
        std::vector<uint32_t> loop; uint32_t c = next.begin()->first; V mid, r;
        for (auto i = next.find(c); i != next.end(); i = next.find(c)) { loop.push_back(c); mid = mid + at[c]; r = r + rest[c]; c = i->second; next.erase(i); }
        const float w = 1 / float(loop.size()); const uint32_t m = uint32_t(at.size());
        at.push_back(mid * w); rest.push_back(r * w); kind.push_back(kind[loop[0]]); bone.push_back(bone[loop[0]]);
        for (size_t i = 0; i < loop.size(); ++i) tri.insert(tri.end(), {loop[i], loop[(i + 1) % loop.size()], m});
    }
    faces();
}

Body::Pose::Pose(bool man, V pelvis, float s) : Pose(both[man], pelvis, s) {}
Body::Pose::Pose(const Body& b, V pelvis, float s) : body(b), scale(s), own_(shared.name.size()), all_(shared.name.size()), at_(shared.name.size())
{
    if (!at_.empty()) at_[0] = pelvis * (1 / s);
    settle();
}
void Body::Pose::settle()
{
    for (size_t i = 0; i < own_.size(); ++i) {
        const int up = shared.above[i];
        if (up < 0) { all_[i] = own_[i]; continue; }
        all_[i] = unit(all_[size_t(up)] * own_[i]);
        at_[i] = at_[size_t(up)] + turned(all_[size_t(up)], body.head[i] - body.head[size_t(up)]);
    }
}
void Body::Pose::turn(const char* name, float pitch, float yaw, float roll)
{
    const size_t i = size_t(bone(name));
    own_[i] = own_[i] * about({0, 1, 0}, yaw) * about({1, 0, 0}, pitch) * about({0, 0, 1}, roll); settle();
}
void Body::Pose::spine(float p, float y, float r) { for (const char* b : {"spine05", "spine04", "spine03", "spine02", "spine01"}) turn(b, p * .2f, y * .2f, r * .2f); }
void Body::Pose::neck(float p, float y, float r) { const char* b[] = {"neck01", "neck02", "neck03", "head"}; const float w[] = {.18f, .18f, .20f, .44f}; for (int i = 0; i < 4; ++i) turn(b[i], p * w[i], y * w[i], r * w[i]); }
void Body::Pose::face(int b, Turn world) { const int up = shared.above[size_t(b)]; own_[size_t(b)] = up < 0 ? world : unit(back(all_[size_t(up)]) * world); settle(); }
void Body::Pose::limb(int u, int u2, int l, int l2, int end, V to, V pole, V front)
{
    to = to * (1 / scale); pole = pole * (1 / scale);
    const V a = at_[size_t(u)], h0 = body.head[size_t(u)], h1 = body.head[size_t(l)], h2 = body.head[size_t(end)];
    const float A = len(h1 - h0), B = len(h2 - h1);
    V d = to - a; const float D = std::clamp(len(d), std::abs(A - B) + .02f, A + B - .01f); d = unit(d);
    V p = pole - a; p = unit(p - d * dot(p, d));
    const float x = (A * A - B * B + D * D) / (2 * D), y = std::sqrt(std::max(0.f, A * A - x * x));
    const V bend = a + d * x + p * y, e = a + d * D;
    const Turn over = all_[size_t(shared.above[size_t(u)])];
    const Turn first = frame(h1 - h0, front, bend - a, p), least = between(turned(over, h1 - h0), bend - a) * over;
    face(u, halfway(least, first, .5f)); face(u2, first); // half of the twist in the first part, all of it in the second
    // the hinge stays square to both parts: the lower one turns about the same axis
    const V hinge0 = cross(unit(h1 - h0), front), hinge = turned(first, hinge0);
    face(l, frame(h2 - h1, hinge0, e - bend, hinge)); own_[size_t(l2)] = {}; own_[size_t(end)] = {}; settle();
}
void Body::Pose::arm(char s, V wrist, V elbow)
{
    const std::string e = std::string(".") + s; auto b = [&](const char* n) { return bone((n + e).c_str()); };
    limb(b("upperarm01"), b("upperarm02"), b("lowerarm01"), b("lowerarm02"), b("wrist"), wrist, elbow, {0, 0, -1});
}
void Body::Pose::leg(char s, V ankle, V knee)
{
    const std::string e = std::string(".") + s; auto b = [&](const char* n) { return bone((n + e).c_str()); };
    limb(b("upperleg01"), b("upperleg02"), b("lowerleg01"), b("lowerleg02"), b("foot"), ankle, knee, {0, 0, 1});
}
void Body::Pose::hand(char s, V along, V palm, float curl, float spread, float thumb)
{
    const std::string e = std::string(".") + s; auto b = [&](const std::string& n) { return size_t(bone((n + e).c_str())); };
    const V w = body.head[b("wrist")], l0 = unit((body.head[b("finger3-1")] + body.head[b("finger4-1")]) * .5f - w), across = body.head[b("finger2-1")] - body.head[b("finger5-1")];
    const V palm0 = unit(cross(l0, across)) * float(side(s)); // checked against the thumb's side: down when the arms are out
    const Turn t = frame(l0, palm0, along, palm);
    const size_t lower = b("lowerarm02"), up = size_t(shared.above[lower]);
    const V fore = turned(all_[up], w - body.head[size_t(bone(("lowerarm01" + e).c_str()))]); // the forearm takes part of the hand's twist
    Turn d = t * back(all_[up]); const V f = unit(fore); const float n = dot({d.x, d.y, d.z}, f); Turn twist = unit(Turn{f.x * n, f.y * n, f.z * n, d.w}); if (twist.w < 0) twist = {-twist.x, -twist.y, -twist.z, -twist.w};
    face(int(lower), halfway({}, twist, .6f) * all_[up]); face(int(b("wrist")), t);
    for (int k = 2; k <= 5; ++k) for (int j = 1; j <= 3; ++j) {
        const std::string name = "finger" + std::to_string(k) + "-" + std::to_string(j); const size_t i = b(name);
        const V dir = unit(body.tail[i] - body.head[i]), axis = unit(cross(dir, palm0));
        own_[i] = (j == 1 ? about(palm0, spread * (float(k) - 3.4f) * float(side(s))) : Turn{}) * about(axis, curl * (j == 1 ? .8f : j == 2 ? 1.1f : .7f) * (1 + .10f * float(k - 3)));
    }
    for (int j = 1; j <= 3; ++j) { const size_t i = b("finger1-" + std::to_string(j)); const V dir = unit(body.tail[i] - body.head[i]); own_[i] = about(unit(cross(dir, palm0 + across * .4f)), thumb * (j == 1 ? .6f : 1.f)); }
    settle();
}
void Body::Pose::foot(char s, V along, V sole, float toes)
{
    const std::string e = std::string(".") + s; const size_t f = size_t(bone(("foot" + e).c_str())), t = size_t(bone(("toe1-1" + e).c_str()));
    V l0 = body.tail[t] - body.head[f]; l0.y = 0; l0.x *= .4f;
    face(int(f), frame(unit(l0), {0, -1, 0}, along, sole)); own_[t] = about({1, 0, 0}, toes); settle();
}
V Body::Pose::joint(const char* b) const { return at_[size_t(bone(b))] * scale; }
V Body::Pose::place(const char* b, V rest) const { const size_t i = size_t(bone(b)); return (at_[i] + turned(all_[i], rest - body.head[i])) * scale; }
Turn Body::Pose::way(const char* b) const { return all_[size_t(bone(b))]; }

Body::Mesh Body::Pose::mesh(bool suit) const
{
    // Dual quaternions: elbows and shoulders keep their thickness however far they turn.
    struct Dual { Turn r, d; };
    std::vector<Dual> move(own_.size());
    for (size_t i = 0; i < own_.size(); ++i) { const V t = at_[i] - turned(all_[i], body.head[i]); const Turn r = all_[i], d = Turn{t.x, t.y, t.z, 0} * r; move[i] = {r, {d.x * .5f, d.y * .5f, d.z * .5f, d.w * .5f}}; }
    Mesh m; std::vector<uint32_t> now(body.rest_.size(), ~0u);
    auto corner = [&](uint16_t c) {
        if (now[c] != ~0u) return now[c];
        const auto& h = shared.held[c]; Dual s{{0, 0, 0, 0}, {0, 0, 0, 0}}; const Turn first = move[h[0]].r;
        for (size_t k = 0; k < 4; ++k) if (h[4 + k]) {
            const Dual& q = move[h[k]]; const float w = h[4 + k] / 255.f * (first.x * q.r.x + first.y * q.r.y + first.z * q.r.z + first.w * q.r.w < 0 ? -1.f : 1.f);
            s.r = {s.r.x + q.r.x * w, s.r.y + q.r.y * w, s.r.z + q.r.z * w, s.r.w + q.r.w * w}; s.d = {s.d.x + q.d.x * w, s.d.y + q.d.y * w, s.d.z + q.d.z * w, s.d.w + q.d.w * w};
        }
        const float l = 1 / std::sqrt(s.r.x * s.r.x + s.r.y * s.r.y + s.r.z * s.r.z + s.r.w * s.r.w); const Turn r{s.r.x * l, s.r.y * l, s.r.z * l, s.r.w * l}, d{s.d.x * l, s.d.y * l, s.d.z * l, s.d.w * l};
        const Turn t = d * back(r); const V p = body.rest_[c];
        m.at.push_back((turned(r, p) + V{t.x, t.y, t.z} * 2) * scale); m.rest.push_back(p); m.kind.push_back(shared.cornerKind[c]); m.bone.push_back(h[0]);
        return now[c] = uint32_t(m.at.size()) - 1;
    };
    for (size_t i = 0; i < shared.quad.size(); ++i) {
        if ((shared.kind[i] == Suit) != suit) continue;
        const auto& q = shared.quad[i]; const uint32_t a = corner(q[0]), b = corner(q[1]), c = corner(q[2]), d = corner(q[3]);
        m.tri.insert(m.tri.end(), {a, b, c, a, c, d});
    }
    m.faces();
    return m;
}
