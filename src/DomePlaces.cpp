#include "Dome.h"
#include <QPainterPath>
#include <QFont>
#include <QPainter>
#include <QTransform>
#include <algorithm>
#include <cmath>
#include <random>
#undef near
#undef far

// The places' outlines, measured in the recordings (pictures of 1920 x 1080). See shaders/dm.glsl for what a place is measured in.
namespace {
constexpr float F = 1371.f;
constexpr float kFloor = -5.35f; // of the hall, below the eye
struct P2 { float x, y; };
using Line = std::vector<P2>;
// The Sphere's screen is a dome: seen from one seat a level line hangs down at both ends and an upright one leans inwards. How much was fitted on what must be
// straight (the floor's edge at the gate, the giant's columns; the pedestals of all columns then stand on one level, and the artist's name is a straight line), and is taken
// out of everything that was measured in the pictures. cx: the middle of the place in that picture; it becomes 960.
P2 straight(P2 p, float cx)
{
    const float x = p.x - cx; float Y = p.y, X = x;
    for (int k = 0; k < 12; ++k) { const float up = std::clamp((560 - Y) / 560, 0.f, 2.f); Y = p.y - (170 + 300 * up * up) * x * x * 1e-6f; }
    for (int k = 0; k < 12; ++k) { const float t = std::clamp((1015 - Y) / 1015, 0.f, 1.5f); X = x / (1 - .22f * std::pow(t, 2.4f) * 1.35f / (1 + X * X / 490000)); }
    return {960 + X, Y};
}
struct Make {
    std::vector<float>& g; std::mt19937 rng; std::uniform_real_distribution<float> uni{0.f, 1.f}; float horizon; float bent = 0; // the picture's middle, if what comes was measured in one
    float r() { return uni(rng); }
    void put(float x, float y, float z, int kind, float tone, float own) { const quint32 w = quint32(kind) << 16 | quint32(std::clamp(tone, 0.f, 1.f) * 255 + .5f) << 8 | quint32(std::clamp(own, 0.f, 1.f) * 255 + .5f); float f; memcpy(&f, &w, 4); g.insert(g.end(), {x, y, z, f}); }
    void at(float px, float py, float z, int kind, float tone, float own) { if (bent > 0) { const P2 q = straight({px, py}, bent); px = q.x; py = q.y; } put((px - 960) * z / F, (horizon - py) * z / F, -z, kind, tone, own); } // where it stands in the picture, how far away
    void line(const Line& l, float z, int kind, float tone, float step, float loose = .5f) // grains one behind the other
    {
        float left = 0, all = 0;
        for (size_t i = 1; i < l.size(); ++i) {
            const float dx = l[i].x - l[i - 1].x, dy = l[i].y - l[i - 1].y, len = std::hypot(dx, dy);
            for (float s = left; s < len; s += step) { at(l[i - 1].x + dx * s / len + (r() - .5f) * loose, l[i - 1].y + dy * s / len + (r() - .5f) * loose, z, kind, tone, std::fmod((all + s) / 700.f, 1.f)); left = s + step - len; }
            all += len; left = std::max(left, 0.f);
        }
    }
};
bool inside(const Line& p, float x, float y) { bool in = false; for (size_t i = 0, j = p.size() - 1; i < p.size(); j = i++) if ((p[i].y > y) != (p[j].y > y) && x < (p[j].x - p[i].x) * (y - p[i].y) / (p[j].y - p[i].y) + p[i].x) in = !in; return in; }
float away(const Line& l, float x, float y) { float best = 1e9f; for (size_t i = 1; i < l.size(); ++i) { const float dx = l[i].x - l[i - 1].x, dy = l[i].y - l[i - 1].y, t = std::clamp(((x - l[i - 1].x) * dx + (y - l[i - 1].y) * dy) / std::max(1e-6f, dx * dx + dy * dy), 0.f, 1.f); best = std::min(best, std::hypot(x - l[i - 1].x - dx * t, y - l[i - 1].y - dy * t)); } return best; }
struct Crack { Line l; float w; };
// noise in the picture, for the stone's uneven brightness and the cracks' ragged edges
float hashed(int x, int y) { quint32 n = quint32(x) * 374761393u + quint32(y) * 668265263u; n = (n ^ (n >> 13)) * 1274126177u; return float((n ^ (n >> 16)) & 0xffff) / 65535.f; }
float value(float x, float y) { const int i = int(std::floor(x)), j = int(std::floor(y)); float u = x - float(i), v = y - float(j); u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v); return (hashed(i, j) * (1 - u) + hashed(i + 1, j) * u) * (1 - v) + (hashed(i, j + 1) * (1 - u) + hashed(i + 1, j + 1) * u) * v; }
float rough(float x, float y) { return .55f * value(x, y) + .3f * value(x * 2.1f + 7, y * 2.1f) + .15f * value(x * 4.3f, y * 4.3f + 3); }
void box(const Line& p, float* b) { b[0] = b[1] = 1e9f; b[2] = b[3] = -1e9f; for (P2 q : p) { b[0] = std::min(b[0], q.x); b[1] = std::min(b[1], q.y); b[2] = std::max(b[2], q.x); b[3] = std::max(b[3], q.y); } }

// The order in the store: any, so that the first few of them are a fair share of all; but grains of the kinds in `kinds` go by lots of 128 that stand close together (dm.glsl, lot()).
void lots(std::vector<float>& g, quint32 kinds, unsigned seed)
{
    struct One { float v[4]; }; const size_t n = g.size() / 4; std::vector<One> in(n), rest, out; memcpy(static_cast<void*>(in.data()), g.data(), n * sizeof(One)); std::mt19937 rng(seed);
    auto kind = [](const One& a) { quint32 w; memcpy(&w, &a.v[3], 4); return w >> 16; };
    std::array<std::vector<One>, 32> by; for (const One& a : in) { const quint32 k = kind(a); if (k < 32 && (kinds >> k & 1)) by[k].push_back(a); else rest.push_back(a); }
    constexpr size_t kLot = 128; std::vector<std::vector<One>> all;
    for (auto& b : by) if (!b.empty()) {
        float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f}; for (const One& a : b) for (int c = 0; c < 3; ++c) { lo[c] = std::min(lo[c], a.v[c]); hi[c] = std::max(hi[c], a.v[c]); } const float side = std::max({hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2], 1e-4f});
        std::vector<std::pair<quint32, size_t>> key(b.size()); for (size_t i = 0; i < b.size(); ++i) { quint32 w = 0; for (int c = 0; c < 3; ++c) { const quint32 q = quint32((b[i].v[c] - lo[c]) / side * 1023.f); for (int k = 0; k < 10; ++k) w |= (q >> k & 1u) << (k * 3 + c); } key[i] = {w, i}; } std::sort(key.begin(), key.end());
        const size_t whole = b.size() / kLot * kLot; for (size_t i = 0; i < b.size(); ++i) { if (i >= whole) { rest.push_back(b[key[i].second]); continue; } if (i % kLot == 0) all.emplace_back(); all.back().push_back(b[key[i].second]); } for (size_t k = all.size() - whole / kLot; k < all.size(); ++k) std::shuffle(all[k].begin(), all[k].end(), rng); }
    std::shuffle(rest.begin(), rest.end(), rng); std::vector<One> tail; for (size_t i = 0; i < rest.size(); i += kLot) { if (i + kLot > rest.size()) tail.assign(rest.begin() + std::ptrdiff_t(i), rest.end()); else all.emplace_back(rest.begin() + std::ptrdiff_t(i), rest.begin() + std::ptrdiff_t(i + kLot)); }
    std::shuffle(all.begin(), all.end(), rng); out.reserve(n); for (const auto& l : all) out.insert(out.end(), l.begin(), l.end()); out.insert(out.end(), tail.begin(), tail.end()); memcpy(g.data(), out.data(), n * sizeof(One));
}

void gate(Dome::Place& o)
{
    Make m{o.grains, std::mt19937(5), {}, 540, 973};
    // ---- the walls. Tone: how far above the wall's lower edge.
    const Line left = {{250,835},{250,780},{285,748},{310,722},{335,696},{360,668},{372,662},{400,655},{425,650},{445,641},{470,637},{473,600},{474,560},{480,548},{505,530},{530,505},{535,480},{537,460},{552,440},{565,415},{580,390},{590,378},{590,395},{587,420},{587,447},{595,455},{612,452},{630,446},{660,425},{657,560},{656,700},{640,707},{600,725},{590,730},{560,742},{520,756},{470,768},{450,776},{443,785},{438,800},{415,806},{380,818},{340,833},{310,843},{285,848},{262,843}};
    const Line right = {{1273,412},{1325,415},{1332,425},{1345,375},{1352,378},{1368,420},{1380,440},{1378,452},{1395,460},{1418,463},{1424,500},{1432,523},{1450,540},{1460,555},{1472,558},{1476,600},{1480,640},{1500,650},{1550,665},{1582,675},{1600,690},{1650,745},{1690,780},{1718,805},{1718,875},{1700,878},{1650,867},{1600,850},{1580,845},{1550,830},{1522,812},{1510,793},{1480,778},{1467,772},{1400,752},{1362,728},{1340,718},{1310,708},{1298,697},{1293,640},{1290,570},{1283,500}};
    const std::vector<Crack> lc = {{{{592,440},{597,520},{594,600},{592,740}}, 6.5f}, {{{426,640},{421,690},{429,720},{424,760},{416,812}}, 4.2f}, {{{371,655},{376,700},{373,760},{373,835}}, 3.6f}, {{{244,824},{300,803},{370,787},{430,776},{475,764}}, 3.6f}, {{{556,430},{580,446},{596,456}}, 1.6f}};
    const std::vector<Crack> rc = {{{{1322,395},{1335,480},{1343,560},{1352,650},{1356,735}}, 7.2f}, {{{1458,550},{1455,575},{1463,600},{1455,640},{1460,680},{1477,715},{1470,780}}, 5.f}, {{{1582,670},{1586,740},{1589,850}}, 4.6f}, {{{1478,777},{1530,790},{1590,805},{1650,825},{1722,851}}, 4.f}, {{{1284,508},{1300,530},{1345,543}}, 6.f}, {{{1334,428},{1356,441},{1380,449}}, 2.f}, {{{1457,640},{1470,628},{1479,622}}, 1.6f}};
    auto deep = [](float x) { return 13.7f - .0016f * std::max(0.f, std::abs(x - 965) - 300); };
    auto wall = [&](const Line& p, const std::vector<Crack>& cracks, int kind, int many) {
        float b[4]; box(p, b); // the lower edge, column by column
        std::vector<float> low(size_t(b[2] - b[0]) + 2, b[1]); for (size_t i = 0; i < low.size(); ++i) for (float y = b[3]; y > b[1]; y -= 2) if (inside(p, b[0] + float(i) + .5f, y)) { low[i] = y; break; }
        while (many > 0) { const float x = b[0] + (b[2] - b[0]) * m.r(), y = b[1] + (b[3] - b[1]) * m.r(), ragged = (value(x * .22f, y * .22f) - .5f) * 5; if (!inside(p, x + ragged * .5f, y + ragged * .4f)) continue; bool in = true; for (const Crack& c : cracks) if (away(c.l, x, y) < c.w * (.75f + .7f * value(x * .13f + 4, y * .13f))) { in = false; break; }
            if (!in) continue; m.at(x, y, deep(x) + .02f * m.r(), kind, (low[size_t(x - b[0])] - y) / 150, m.r()); --many; } };
    wall(left, lc, 0, 150000); wall(right, rc, 1, 150000);
    // the piers beside the arch and the ledge over it: fewer grains, one sees them singly
    auto patch = [&](const Line& p, int kind, float z, int many, float tone, float uneven) { float b[4]; box(p, b); while (many > 0) { const float x = b[0] + (b[2] - b[0]) * m.r(), y = b[1] + (b[3] - b[1]) * m.r(); const float n = rough(x * .035f, y * .022f); if (!inside(p, x + (n - .5f) * 6, y + (m.r() - .5f) * 5) || m.r() < uneven * (1 - n * 1.25f)) continue; m.at(x, y, z, kind, tone + (n - .5f) * 1.5f, m.r()); --many; } };
    auto pale = [&](const Line& p, int side, int many, float z) { float b[4]; box(p, b); while (many > 0) { const float x = b[0] + (b[2] - b[0]) * m.r(), y = b[1] + (b[3] - b[1]) * m.r(); if (!inside(p, x, y + (m.r() - .5f) * 5) || (y > 480 && m.r() < (y - 480) / 130)) continue; m.at(x, y, z, side, .5f + .4f * m.r(), m.r()); --many; } };
    pale({{660,395},{700,350},{700,430},{698,500},{657,500}}, 0, 11000, 13.4f); pale({{657,520},{696,524},{694,570},{680,592},{656,580}}, 0, 3600, 13.4f); pale({{657,398},{700,348},{757,308},{825,297},{893,289},{893,304},{830,311},{770,316},{720,347},{700,366}}, 0, 9500, 13.2f); pale({{612,445},{640,418},{655,406},{655,415},{620,446}}, 0, 1000, 13.5f);
    pale({{1230,350},{1268,372},{1275,420},{1282,500},{1290,580},{1285,615},{1255,605},{1245,520},{1236,440}}, 1, 13000, 13.4f); pale({{1025,290},{1130,292},{1132,305},{1025,303}}, 1, 2600, 13.2f); pale({{1145,297},{1160,295},{1230,347},{1268,372},{1240,374},{1195,340},{1150,309}}, 1, 6500, 13.2f);
    // what has come loose along their upper edges
    auto loose = [&](const Line& edge, float side, int many) { std::vector<float> len{0}; for (size_t i = 1; i < edge.size(); ++i) len.push_back(len.back() + std::hypot(edge[i].x - edge[i - 1].x, edge[i].y - edge[i - 1].y)); for (; many > 0; --many) { const float s = m.r() * len.back(); size_t i = 1; while (i + 1 < len.size() && len[i] < s) ++i; const float t = (s - len[i - 1]) / std::max(.01f, len[i] - len[i - 1]), far = -std::log(1 - .985f * m.r()) * 26; m.at(edge[i - 1].x + (edge[i].x - edge[i - 1].x) * t + side * far * (.35f + .65f * m.r()), edge[i - 1].y + (edge[i].y - edge[i - 1].y) * t - far * (.2f + .7f * m.r()), 13.5f - .4f * m.r(), 2, m.r(), m.r()); } };
    loose({{250,780},{335,696},{372,662},{470,637},{474,560},{530,505},{552,440},{590,378}}, -1, 3800); loose({{1345,375},{1380,440},{1418,463},{1432,523},{1472,558},{1480,640},{1582,675},{1650,745},{1718,805}}, 1, 3800);
    // ---- the arch: a ring of stone, bright in some places and nearly dark in others
    const float cx = 973; int many = 118000;
    auto ring = [&](float x, float y, float w, float top, float spring) { const float a = std::abs(x - cx) / w; if (a >= 1) return false; const float t = y > spring ? 1.f : std::pow(a, 2.15f) + std::pow((spring - y) / (spring - top), 2.f); return y > spring || t < 1; };
    while (many > 0) { const float x = 745 + 460 * m.r(), y = 328 + 540 * m.r(), n = rough(x * .021f + 3, y * .016f), rag = (n - .5f) * 22; if (!ring(x, y, 224 + rag, 334 - rag, 560) || ring(x, y, 170 + rag * .4f, 414 - rag * .3f, 575)) continue;
        const float inner = 1 - std::clamp((std::abs(x - cx) - 170) / 54, 0.f, 1.f), bright = std::pow(std::clamp((n - .36f) * 2.6f, 0.f, 1.f), 1.6f), foot = std::clamp((868 - y) / 60, 0.f, 1.f); if (m.r() > (.13f + .87f * bright) * (.35f + .65f * foot)) continue; m.at(x, y, 13.0f + .7f * inner + .1f * m.r(), 3, bright * (.75f + .25f * inner), m.r()); --many; }
    for (const auto& [p, n, t] : {std::tuple<Line, int, float>{{{700,380},{716,420},{742,455},{745,560},{742,700},{738,860},{700,868},{702,700},{696,520}}, 11000, .40f}, {{{1202,470},{1212,400},{1230,380},{1236,440},{1245,520},{1240,700},{1240,868},{1200,868},{1203,700}}, 11000, .38f}, {{{652,765},{672,757},{690,775},{684,800},{694,850},{694,895},{650,895},{654,850},{648,820}}, 9000, .85f}, {{{1262,890},{1268,830},{1282,792},{1292,812},{1300,895}}, 6000, .75f}, {{{478,815},{490,806},{560,808},{572,822},{572,900},{478,905}}, 19000, .95f}, {{{420,900},{478,890},{478,910},{420,915}}, 2400, .9f}, {{{-60,935},{76,922},{78,1002},{-60,1010}}, 13000, .75f}, {{{1674,918},{1868,965},{1862,1040},{1668,990}}, 15000, .72f}, {{{1872,985},{1990,1015},{1990,1090},{1880,1060}}, 7000, .7f}, {{{560,300},{590,250},{592,320},{575,350}}, 0, .3f}}) if (n) patch(p, 4, 12.6f, n, t, .75f);
    // edges that stay as thin lines
    for (const Line& l : {Line{{558,743},{600,737},{652,730}}, {{1303,742},{1345,749},{1387,757}}, {{-60,934},{40,924},{76,922},{78,1002}}, {{1674,918},{1770,935},{1868,965},{1862,1040}}, {{1674,918},{1668,990}}, {{1718,875},{1718,915}}, {{902,318},{906,350},{912,378}}}) for (int k = 0; k < 2; ++k) m.line(l, 12.6f, 6, .95f, .9f, 1.6f);
    // ---- the veil the arch turns into: a wide low dome of red grains, thickest in the middle
    for (int k = 0; k < 170000; ++k) { const float a = (m.r() + m.r() + m.r()) / 1.5f - 1, x = a * 6.6f, top = 4.9f * std::sqrt(std::max(0.f, 1 - a * a)) - .3f, y = -3.25f + (top + 3.25f) * std::pow(m.r(), 1.35f); m.put(x, y, -13.3f + 1.6f * (m.r() - .5f), 5, 1 - .7f * std::abs(a), m.r()); }
    // ---- the ground, a shallow hill whose brow lies under the gate
    // (It once ended where the recordings' picture does, and in a window one saw its edges when the camera went back: now it goes on far beyond, also for a wide screen. As many grains to a piece of it as before.)
    for (int k = 0; k < 10200; ++k) { const float z = 13.5f - 6.6f * std::pow(1.3077f * m.r(), 2.6f), half = 2 + 1.05f * (z + 6); for (float n = half / (.8077f * std::max(z, 2.f)); n > m.r(); n -= 1) m.put((m.r() * 2 - 1) * half, -3.26f + .02f * m.r(), -z, 7, m.r(), m.r()); }
    // ---- in the air: clumps of grains, and single ones
    for (int c = 0; c < 115; ++c) { const float z = 7 + 11 * m.r(), x = (m.r() - .5f) * 2 * 1050 * z / F, y = -2.f * z / 13 + m.r() * 760 * z / F, wide = .06f + .13f * m.r(), tilt = 3.14f * m.r(), own = m.r(); const int n = 7 + int(24 * m.r()); for (int k = 0; k < n; ++k) { const float a = (m.r() + m.r() - 1) * wide * 1.7f, b = (m.r() + m.r() - 1) * wide * .55f; m.put(x + a * std::cos(tilt) - b * std::sin(tilt), y + a * std::sin(tilt) + b * std::cos(tilt), -z + b, 8, m.r(), own); } }
    for (int k = 0; k < 3600; ++k) { const float z = 5 + 18 * m.r(); m.put((m.r() - .5f) * 2 * 1150 * z / F, -3.f + m.r() * 760 * z / F + 1.2f, -z, 9, m.r(), m.r()); }
    for (int k = 0; k < 9000; ++k) m.put(0, 0, 0, 10, m.r(), m.r());
    // ---- the gate in thin lines (1:40 of the recording)
    for (const Line& l : {Line{{800,860},{803,600},{812,530},{850,460},{905,425},{973,414},{1040,425},{1095,460},{1132,530},{1141,600},{1144,860}}, {{752,866},{752,560},{765,480},{810,395},{880,350},{973,334},{1065,350},{1135,395},{1180,480},{1196,560},{1198,866}}, {{656,700},{657,560},{660,425},{660,395},{700,350},{757,308},{825,297},{893,289},{1060,289},{1145,297},{1230,347},{1268,372},{1275,420},{1290,570},{1298,697}}, {{250,835},{250,780},{372,662},{470,637},{474,560},{530,505},{590,378},{595,455},{660,425}}, {{1273,412},{1332,425},{1348,376},{1380,440},{1418,463},{1432,523},{1472,558},{1480,640},{1582,675},{1718,805},{1718,875}}, {{250,835},{440,790},{590,735},{656,702},{700,712},{700,866}}, {{1718,875},{1510,800},{1362,728},{1298,697},{1240,712},{1240,866}}, {{478,905},{478,815},{560,808},{572,822},{572,900}}, {{372,662},{373,820}}, {{592,440},{592,735}}, {{1343,420},{1356,725}}, {{1582,675},{1589,840}}}) m.line(l, 13.1f, 13, .6f + .4f * m.r(), .95f, .5f);
    // who stands in the doorway
    auto quad = [&](float x0, float y0, float x1, float y1, float z, std::array<float, 4> own) { const auto v = [&](float x, float y, float u, float w) { return Dome::Vertex{(x - 960) * z / F, (540 - y) * z / F, -z, {own[0], own[1], own[2], own[3]}, u, w}; }; for (const auto& q : {v(x0, y0, 0, 0), v(x0, y1, 0, 1), v(x1, y0, 1, 0), v(x1, y0, 1, 0), v(x0, y1, 0, 1), v(x1, y1, 1, 1)}) o.solid.push_back(q); };
    quad(803, 414, 1143, 868, 13.9f, {3, 0, 0, 1});
}

void vault(Dome::Place& o)
{
    const float H0 = 737; Make m{o.grains, std::mt19937(9), {}, H0};
    for (int k = 0; k < 34000; ++k) { const float s = m.r(); m.put(m.r(), s < .62f ? -.16f + 1.36f * m.r() : 1.2f - std::log(1 - .97f * m.r()) * .75f, 0, 8, s < .62f ? 1.f : .4f, m.r()); } // the boards with the name: grains all over them (the shader leaves the letters out), thinning out above
    for (int k = 0; k < 2600; ++k) m.put(m.r(), k & 1 ? -.16f : 1.2f, 0, 8, 1, m.r());
    const float Rv = 9.94f, top = 9.6f, half = 26.1f * .0174533f;
    auto roof = [&](float a, float z, float in = 0) { return std::array<float, 3>{(Rv - in) * std::sin(a), top - Rv + (Rv - in) * std::cos(a), -z}; };
    struct Row { float a, b; int parts, lamp; float dim; };
    const Row rows[] = {{9.4f, 12.0f, 6, 0, 1.f}, {14.6f, 18.2f, 6, 0, 1.f}, {20.8f, 23.3f, 2, 1, 1.f}, {25.0f, 27.5f, 2, 1, .96f}, {31.6f, 34.3f, 6, 2, .85f}, {36.4f, 38.7f, 6, 2, .62f}, {42.3f, 44.0f, 6, 3, .34f}, {47.0f, 48.6f, 6, 3, .16f}};
    int n = 0;
    for (const Row& r : rows) {
        for (int k = 0; k < r.parts; ++k) {
            const float gap = r.parts == 2 ? .018f : .055f, a0 = -half + 2 * half * (float(k) + (r.parts == 2 && k == 1 ? gap : r.parts == 2 ? 0.f : gap * 2.4f)) / float(r.parts), a1 = -half + 2 * half * (float(k) + 1 - (r.parts == 2 && k == 0 ? gap : r.parts == 2 ? 0.f : gap * 2.4f)) / float(r.parts);
            const int cuts = r.parts == 2 ? 14 : 3;
            for (int c = 0; c < cuts; ++c) { const float s0 = a0 + (a1 - a0) * float(c) / float(cuts), s1 = a0 + (a1 - a0) * float(c + 1) / float(cuts); auto v = [&](float a, float z, float w) { const auto p = roof(a, z); return Dome::Vertex{p[0], p[1], p[2], {1, float(r.lamp), a / half, r.dim}, (a / half + 1) * 3 + float(n), w}; }; for (const auto& q : {v(s0, r.a, 0), v(s0, r.b, 1), v(s1, r.a, 0), v(s1, r.a, 0), v(s0, r.b, 1), v(s1, r.b, 1)}) o.solid.push_back(q); }
            for (int i = 0; i < 2600; ++i) { const float u = m.r(), e = std::pow(m.r(), 2.f) * .35f; const int side = int(m.r() * 4); const float a = side < 2 ? a0 + (a1 - a0) * u : side == 2 ? a0 - e * .04f : a1 + e * .04f, z = side == 0 ? r.a - e : side == 1 ? r.b + e : r.a + (r.b - r.a) * u; const auto p = roof(a, z, .05f); m.put(p[0], p[1], p[2], 4, r.dim * (1 - e), m.r()); }
        }
        ++n;
    }
    for (int i = 0; i < 26000; ++i) { const auto p = roof((m.r() * 2 - 1) * half * 1.15f, 10 + 42 * m.r(), .05f); m.put(p[0], p[1], p[2], 4, .35f * m.r(), m.r()); }
    // The ribs: piers that stand on the floor and bend over into the vault. At the foot of each lies a searchlight that shines up along it: what one sees is its cone on the pier's
    // face, cut off by the pier's edges (dm_solid.frag works it out). The last ones frame the wall at the hall's end. From the back to the front, for they cover each other.
    struct Rib { float in, wide, top, z; int lamp; float dim; };
    const Rib ribs[] = {{5.35f, 1.75f, 6.6f, 43.f, 2, 1.f}, {11.1f, 2.5f, 11.8f, 32.3f, 0, 1.f}};
    auto bow = [&](float g, float in, float top) { const float c = std::cos(g), s1 = std::sin(g); return P2{(c < 0 ? -1.f : 1.f) * in * std::pow(std::abs(c), .50f), kFloor + (top - kFloor) * std::pow(std::max(s1, 0.f), .62f)}; }; // 0: the right foot, half a turn: the left one
    for (const Rib& r : ribs) {
        const int cuts = 72;
        for (int k = 0; k < cuts; ++k) { const float g0 = 3.14159265f * float(k) / cuts, g1 = 3.14159265f * float(k + 1) / cuts;
            auto v = [&](float g, bool outer, float back) { const P2 q = bow(g, r.in + (outer ? r.wide : 0), r.top + (outer ? r.wide * .8f : 0)); return Dome::Vertex{q.x, q.y, -r.z - back, {2, float(r.lamp), r.in, r.dim}, back > 0 ? 1.f : 0.f, r.wide}; };
            for (const auto& q : {v(g0, false, 1.5f), v(g0, false, 0), v(g1, false, 1.5f), v(g1, false, 1.5f), v(g0, false, 0), v(g1, false, 0)}) o.solid.push_back(q); // the inner side
            for (const auto& q : {v(g0, false, 0), v(g0, true, 0), v(g1, false, 0), v(g1, false, 0), v(g0, true, 0), v(g1, true, 0)}) o.solid.push_back(q); }
        for (float side : {-1.f, 1.f}) { const float x = side * (r.in + r.wide * .36f); // the beam in the air, and its light on the floor
            auto beam = [&](float u, float w) { return Dome::Vertex{x + (u - .5f) * 9.f, kFloor + w * 11.f, -r.z + .5f, {5, float(r.lamp + (side > 0 ? 1 : 0)), side, r.dim}, u, w}; }; for (const auto& q : {beam(0, 0), beam(0, 1), beam(1, 0), beam(1, 0), beam(0, 1), beam(1, 1)}) o.solid.push_back(q);
            auto pool = [&](float u, float w) { return Dome::Vertex{x + (u - .5f) * 7.f, kFloor, -r.z + .4f + (w - .5f) * 7.f, {6, float(r.lamp + (side > 0 ? 1 : 0)), side, r.dim}, u, w}; }; for (const auto& q : {pool(0, 0), pool(0, 1), pool(1, 0), pool(1, 0), pool(0, 1), pool(1, 1)}) o.solid.push_back(q);
            // a bar of light on the pier, higher up
            if (false) { auto bar = [&](float u, float w) { return Dome::Vertex{side * (r.in + .16f + .13f * u), .8f + 5.6f * w, -r.z + .06f, {7, 0, side, r.dim}, u, w}; }; for (const auto& q : {bar(0, 0), bar(0, 1), bar(1, 0), bar(1, 0), bar(0, 1), bar(1, 1)}) o.solid.push_back(q); }
            // the grains that hang in the beam
            for (int k = 0; k < 5200; ++k) { const float h = 9.f * std::pow(m.r(), .8f), a = 6.2831853f * m.r(), q = std::sqrt(m.r()) * (.10f + .30f * h); m.put(x + side * .06f * h + q * std::cos(a), kFloor + h, -r.z + .5f + q * std::sin(a) * .8f, 6, std::exp(-h / 4.2f), side > 0 ? .75f : .25f); } }
    }
    // windows in the vault beside the ribs, dim: they lie in it, between one rib and the next
    for (const float z0 : {22.6f, 33.4f}) for (float side : {-1.f, 1.f}) for (const auto& [g0, g1, dim] : {std::tuple<float, float, float>{.62f, .74f, .055f}, {.86f, .96f, .035f}}) { auto v = [&](float g, float z, float u, float w) { P2 q = bow(g, 12.2f, 12.6f); return Dome::Vertex{side * q.x, q.y, -z, {4, 0, 0, dim}, u, w}; }; const float a = z0 + 1.6f, b2 = z0 + 7.6f; for (const auto& q : {v(g0, a, 0, 0), v(g0, b2, 0, 1), v(g1, a, 1, 0), v(g1, a, 1, 0), v(g0, b2, 0, 1), v(g1, b2, 1, 1)}) o.solid.push_back(q); }
    // the room at the hall's end, when it is full of light (Wooli, 7vGjWFnC4LA at 1:20)
    { auto v = [&](int u, int w) { return Dome::Vertex{(float(u) - .5f) * 13, kFloor + 12.4f * float(w), -45.f, {55, 0, 0, 1}, float(u), float(w)}; }; for (const auto& q : {v(0, 0), v(0, 1), v(1, 0), v(1, 0), v(0, 1), v(1, 1)}) o.solid.push_back(q); }
    // the cover's figure, twice, hanging in the hall
    for (float x : {-185.f, 185.f}) { const float z = 36; auto v = [&](float u, float w) { return Dome::Vertex{(x - 88 + 176 * u + 0) * z / F, (H0 - 575 - 176 * w) * z / F, -z, {3, 1, 0, .95f}, u, w}; }; for (const auto& q : {v(0, 0), v(0, 1), v(1, 0), v(1, 0), v(0, 1), v(1, 1)}) o.solid.push_back(q); }
    // ---- grains
    for (int k = 0; k < 230000; ++k) { const float a = (m.r() + m.r()) - 1, b = m.r(); m.put(a * 8.2f, -5.3f + 13.f * std::pow(b, 1.5f), -17 - 27 * m.r(), 0, 1 - std::abs(a), m.r()); }
    for (int k = 0; k < 150000;) { const float x = (m.r() * 2 - 1) * 5.5f, y = kFloor + 12.1f * m.r(); { const P2 q = bow(std::asin(std::pow((y - kFloor) / 12.1f, 1 / .62f)), 5.45f, 6.75f); if (std::abs(x) > q.x) continue; } if (m.r() > .35f + .65f * std::exp(-y * .18f)) continue; m.put(x, y, -44 + 2.5f * (m.r() - .5f), 1, .5f, m.r()); ++k; }
    for (int k = 0; k < 15000; ++k) { const float g = 3.14159265f * m.r(); const P2 q = bow(g, 11.4f, 12.f); m.put(q.x, q.y, -20.6f, 2, m.r(), g / 3.14159265f); }
    for (int k = 0; k < 9000; ++k) { const float z = 9 + 33 * std::sqrt(m.r()); m.put((m.r() - .5f) * 2 * 1200 * z / F, (H0 - 1080 * m.r()) * z / F, -z, 3, m.r(), m.r()); }
    // the hall's own arches and the doorway at its end
    for (int k = 0; k < 88000; ++k) { // three deep arches, one behind the other: of each its face, and its inner side running back to the next
        const int a = k % 3; const float w = 5.25f - .30f * float(a), high = 6.1f - .35f * float(a), z0 = 43.2f + 4.6f * float(a), g = m.r() * 1.5708f, s = m.r() < .5f ? -1.f : 1.f, e = m.r(); const bool inner = m.r() < .6f; const float edge = std::pow(e, 1.25f), off = inner ? 0.f : edge * .80f, z = inner ? z0 + 4.4f * edge : z0;
        m.put(s * (w - .8f + off) * std::pow(std::sin(g), .50f), kFloor + (high - .8f + off - kFloor) * std::pow(std::cos(g), .62f), -z, 5, (1 - .75f * edge) * (1 - .20f * float(a)), m.r()); }
    for (int k = 0; k < 15000; ++k) { const float g = m.r(), w = 1.9f, high = 4.2f; const float s = g * (2 * high + 2 * w); const float x = s < high ? -w : s < high + 2 * w ? -w + (s - high) : w, y = -5.4f + (s < high ? s : s < high + 2 * w ? high : 2 * high + 2 * w - s); m.put(x + (m.r() - .5f) * .3f, y + (m.r() - .5f) * .25f, -46, 5, 1, m.r()); }
    for (int k = 0; k < 8000; ++k) { const float z = 9 + 37 * std::sqrt(m.r()), x = (m.r() - .5f) * 2 * 1000 * z / F; m.put(x, kFloor, -z, 7, m.r(), m.r()); }
}

void giant(Dome::Place& o)
{
    Make m{o.grains, std::mt19937(13), {}, 540, 960};
    const float shift = -8; // his middle on the picture's
    auto moved = [&](Line l, float dx, float dy = 0) { for (P2& p : l) { p.x += dx; p.y += dy; } return l; };
    const std::vector<Line> foot = {{{825,973},{961,973},{962,900},{976,900},{976,974},{1114,975},{1114,960},{1100,945},{1100,910},{976,906}}, {{961,906},{838,908},{838,940},{825,952},{825,973}}, {{838,940},{961,938}}, {{825,953},{961,952}}, {{976,938},{1100,944}}, {{976,952},{1114,960}}, {{902,905},{902,897},{1036,897},{1036,906}}, {{961,916},{976,916}}, {{961,930},{976,930}}, {{961,958},{976,958}}};
    for (const Line& l : foot) for (int k = 0; k < 2; ++k) m.line(moved(l, shift), 13.0f, 1, 1, 2.0f, .7f);
    // the columns: upright, two on each side in his own row, and rows of them behind; all stand on one floor
    { const float ground = (540 - 972) * 13.f / F; // in the place's own units
      auto upright = [&](float x, float z, float bright, float from, float to, int twice) { const float step = 2.2f * z / F; for (int k = 0; k < twice; ++k) for (float y = from + step * m.r(); y < to; y += step) m.put(x + .004f * (m.r() - .5f), y, -z, 2, bright, std::fmod(y * .31f + x, 1.f) < 0 ? 0.f : std::fmod(y * .31f + x + 40, 1.f)); };
      auto level = [&](float x0, float x1, float y, float z, float bright) { const float step = 2.2f * z / F; for (float x = x0; x < x1; x += step) m.put(x, y + .004f * (m.r() - .5f), -z, 2, bright, m.r()); };
      auto column = [&](float x, float z, float wide, float bright, int many) { // a square one with grooves, on a foot of two steps
          const float high = 9.f; for (int k = 0; k < many; ++k) { const float u = many == 5 ? std::array<float, 5>{0, .13f, .42f, .78f, 1}[size_t(k)] : float(k) / float(many - 1); upright(x - wide / 2 + wide * u, z, bright * (k == 0 || k == many - 1 ? 1.f : k % 2 ? .75f : .5f), ground + .30f, high, bright > .5f ? 2 : 1); }
          for (int t = 0; t < 2; ++t) { const float w = wide / 2 + .10f + .10f * float(1 - t), y0 = ground + .15f * float(t); level(x - w, x + w, y0, z, bright); level(x - w, x + w, y0 + .15f, z, bright); upright(x - w, z, bright, y0, y0 + .15f, 1); upright(x + w, z, bright, y0, y0 + .15f, 1); } };
      for (float side : {-1.f, 1.f}) { column(side * 4.85f, 13.f, .66f, .85f, 4); column(side * 7.85f, 13.f, 1.35f, 1.f, 5); column(side * 4.85f, 18.f, .66f, .34f, 4); column(side * 7.85f, 18.f, 1.35f, .30f, 5); column(side * 4.85f, 24.f, .66f, .20f, 4); column(side * 7.85f, 24.f, 1.35f, .16f, 4); column(side * 4.85f, 31.f, .66f, .11f, 3); }
      // round arches from column to column in the rows behind
      for (float z : {18.f, 24.f, 31.f}) for (float side : {-1.f, 1.f}) { const float bright = z < 20 ? .30f : z < 28 ? .18f : .10f, x0 = side * 4.85f, r = 4.5f; for (float g = 0; g < 1.5708f; g += 2.4f * z / F / r) m.put(x0 - side * r * (1 - std::cos(g)), 6.2f + r * .75f * std::sin(g), -z, 2, bright, m.r()); }
    }
    // Who stands on the pedestal comes with the song (dress(), statue): here only the sheet he is black on, which the shaders put where he stands
    m.bent = 0;
    { auto v = [&](float u, float w) { return Dome::Vertex{0, 0, -13.6f, {0, 1, 1, -3.42f}, u, w}; }; for (const auto& q : {v(0, 0), v(0, 1), v(1, 0), v(1, 0), v(0, 1), v(1, 1)}) o.solid.push_back(q);
      for (const Line& q : {Line{{902,897},{1036,897},{1036,906},{902,906}}, {{838,906},{1100,908},{1100,945},{838,942}}, {{825,942},{1114,945},{1114,975},{825,973}}}) { auto v = [&](int k) { const float zz = 13.4f; const P2 c = straight({q[size_t(k)].x + shift, q[size_t(k)].y}, 960); return Dome::Vertex{(c.x - 960) * zz / F, (540 - c.y) * zz / F, -zz, {0, 0, 0, 0}, 0, 0}; }; for (int k : {0, 1, 2, 0, 2, 3}) o.solid.push_back(v(k)); } }
    for (int k = 0; k < 1900; ++k) { const float z = 8 + 13 * m.r(); m.put((m.r() - .5f) * 2 * 1050 * z / F, 0, -z, 3, m.r(), m.r()); }
    for (int k = 0; k < 700; ++k) m.put((m.r() + m.r() - 1) * 3.2f, 0, -12.5f + 2 * (m.r() - .5f), 3, m.r(), m.r());
    for (int k = 0; k < 52000; ++k) { const float s = std::pow(m.r(), 1.9f), x = (m.r() + m.r() - 1) * (.35f + 9.5f * std::pow(1 - s, 2.6f)), y = -4.6f - .012f * x * x + s * 3.0f; m.put(x, y, -13.f + 3 * (m.r() - .5f), 5, s, m.r()); }
    for (int k = 0; k < 26000; ++k) { const float s = std::pow(m.r(), 1.6f), x = (m.r() + m.r() + m.r() - 1.5f) * (8.5f - 3.f * s), z = 9 + 8 * m.r(); m.put(x * z / 13, (-4.7f + 10.5f * s) * z / 13, -z, 5, s, m.r()); }
    for (int k = 0; k < 11000; ++k) { const float z = 8 + 11 * m.r(); m.put((m.r() - .5f) * 2 * 1000 * z / F, 0, -z, 6, m.r(), m.r()); }
    for (int k = 0; k < 4200; ++k) m.put(0, 0, 0, 7, m.r(), m.r());
    for (int k = 0; k < 60000; ++k) { const float z = 16 + 6 * m.r(); m.put((m.r() - .5f) * 2 * 1000 * z / F, (540 - 1000 * m.r()) * z / F, -z, 8, m.r(), m.r()); }
}

// The same pillars as dm_pillar.comp's ROW: half of their place, how far, half their width.
void pillars(Dome::Place& o)
{
    Make m{o.grains, std::mt19937(41), {}, 600}; constexpr float kGround = -3.4f;
    struct Row { float x, z, w; int skin, edge; }; const Row rows[] = {{0, 23.5f, 2.05f, 76000, 9000}, {4.25f, 22, 1.15f, 44000, 9000}, {7.3f, 26, .95f, 16000, 6000}, {8.55f, 15.4f, .85f, 34000, 7000}, {7.f, 9.2f, .75f, 14000, 3600}, {12.2f, 30, 1.3f, 16000, 4600}};
    for (int r = 0; r < 6; ++r) for (float side : {-1.f, 1.f}) { const Row& a = rows[r]; if (r == 0 && side < 0) continue; const float cx = a.x * side, high = 24.f, tone = float(r * 2) / 15, deep = a.w * 1.6f, in = -side * a.w; // its inner side, which one sees too
        for (int k = 0; k < a.skin; ++k) { const bool flank = r && m.r() < .30f; const float y = kGround + high * std::pow(m.r(), 1.55f); if (flank) m.put(cx + in, y, -a.z - deep * m.r(), 10, tone + 1.f / 15, m.r()); else m.put(cx + (m.r() * 2 - 1) * a.w, y, -a.z, 10, tone, m.r()); }
        for (int k = 0; k < a.edge; ++k) { const int e = std::min(6, int(m.r() * 6.25f)); const float u = e == 0 ? -1.f : e == 1 ? 1.f : e == 2 ? -.62f : e == 3 ? .62f : e == 4 ? -.25f : e == 5 ? .30f : 0.f; const float y = kGround + high * std::pow(m.r(), 1.4f); if (e == 6) m.put(cx + (m.r() * 2 - 1) * a.w * 1.15f, kGround + .10f * float(int(m.r() * 3)), -a.z + .1f, 11, tone, m.r()); else m.put(cx + u * a.w + .03f * (m.r() - .5f), y, -a.z, 11, tone, m.r()); } }
    for (int k = 0; k < 17000; ++k) { const float z = 3.5f + 28 * std::pow(m.r(), .8f); m.put((m.r() - .5f) * 2 * 1250 * z / F, kGround, -z, 12, m.r(), m.r()); }
    for (int k = 0; k < 6400; ++k) { const float z = 5 + 24 * m.r(); m.put((m.r() - .5f) * 2 * 1150 * z / F, (600 - 1080 * m.r()) * z / F, -z, 13, m.r(), m.r()); }
    for (int k = 0; k < 38000; ++k) m.put(0, 0, 0, 14, m.r(), m.r());
    for (int k = 0; k < 30000; ++k) m.put(0, 0, 0, 15, m.r(), m.r());
    for (int n = 0; n < 34; ++n) { const float side = n & 1 ? 1.f : -1.f, z = 4.6f + 11.f * std::pow(m.r(), 1.2f), x = side * z * (.30f + .46f * m.r()), id = m.r(); for (int k = 0; k < 900; ++k) m.put(x, kGround + 13.f * (float(k) + .5f * m.r()) / 900.f, -z, 16, id, m.r()); } // strings that hang before them at both sides
    // what is solid: the pillars themselves, black before what lies behind them; the glowing slabs; the lamp's cone; he
    auto quad = [&](float x0, float y0, float x1, float y1, float z, std::array<float, 4> own) { const auto v = [&](float u, float w) { return Dome::Vertex{x0 + (x1 - x0) * u, y0 + (y1 - y0) * w, -z, {own[0], own[1], own[2], own[3]}, u, w}; }; for (const auto& q : {v(0, 0), v(0, 1), v(1, 0), v(1, 0), v(0, 1), v(1, 1)}) o.solid.push_back(q); };
    quad(-1.02f, kGround, 1.02f, 3.4f, 22.4f, {21, 0, 0, 1}); for (float s : {-1.f, 1.f}) { const std::array<std::array<float, 4>, 4> bars = {{{2.17f, .13f, 1.95f, .55f}, {3.40f, .20f, 1.95f, .75f}, {4.66f, .31f, 1.45f, 1.f}, {7.06f, .07f, -1.4f, .7f}}}; int n = 1; for (const auto& b : bars) quad(s * b[0] - b[1], kGround, s * b[0] + b[1], b[2], 21.8f, {21, float(n++), s, b[3]}); quad(s * 8.75f - .55f, kGround - .35f, s * 8.75f + .55f, kGround + .75f, 21.f, {22, 0, s, 1}); }
    quad(-2.6f, kGround, 2.6f, 6.9f, 21.4f, {20, 0, 0, 1});
    { auto v = [&](float u, float w) { return Dome::Vertex{0, 0, -21.f, {0, 1, .74f, -3.12f}, u, w}; }; for (const auto& q : {v(0, 0), v(0, 1), v(1, 0), v(1, 0), v(0, 1), v(1, 1)}) o.solid.push_back(q); }
}

// how large the vault is was measured where the recording is at 29.5 s.
void cocoon(Dome::Place& o)
{
    Make m{o.grains, std::mt19937(43), {}, 690}; constexpr float kGround = -3.5f;
    auto rib = [&](float wide, float top, float z, int many, float from, float to, float own, float thick) { for (int k = 0; k < many; ++k) { const float g = from + (to - from) * m.r(), c = std::cos(g), s1 = std::sin(g), off = std::pow(m.r(), 2.5f) * thick; m.put((c < 0 ? -1.f : 1.f) * (wide + off) * std::pow(std::abs(c), .72f), kGround + (top + off - kGround) * std::pow(std::max(s1, 0.f), .74f), -z - .4f * m.r(), 19, m.r(), own); } };
    for (int k = 0; k < 170000; ++k) m.put(0, 0, 0, 10, m.r(), m.r());
    rib(9.f, 10.7f, 28, 26000, 0, 3.1416f, .2f, .5f); rib(7.f, 9.1f, 33.5f, 24000, 0, 3.1416f, .2f, .45f); rib(11.7f, 11.6f, 27, 9000, .1f, 3.04f, .2f, .9f); for (int k = 0; k < 5; ++k) rib(8.7f - .3f * float(k), 10.4f - .24f * float(k), 28.8f + float(k), 5200, .75f, 2.39f, .8f, .25f);
    // the vault's windows: bars from the front rib to the back one, and short bright spokes that stand out over the front rib (the recording at 29.5 s)
    for (int k = 0; k < 26000; ++k) { const int n = int(m.r() * 11); const bool spoke = n >= 1 && n <= 9 && m.r() < .16f; const float g = .62f + (3.1416f - 1.24f) * float(n) / 10, u = spoke ? 0.f : m.r(), out = spoke ? .1f + 1.5f * m.r() : 0.f, wide = 9.f - 2.f * u + out, top = 10.7f - 1.6f * u + out, c = std::cos(g + .012f * (m.r() - .5f)), s1 = std::sin(g); m.put((c < 0 ? -1.f : 1.f) * wide * std::pow(std::abs(c), .72f), kGround + (top - kGround) * std::pow(s1, .74f), -28.f - 5.5f * u, 19, m.r(), .2f); }
    for (int k = 0; k < 34000; ++k) m.put((m.r() * 2 - 1) * 7.f, 0, -37, 13, .2f, m.r()); for (int k = 0; k < 11000; ++k) m.put((k & 1 ? -1.f : 1.f) * (2.8f + .45f * std::pow(m.r(), 2.f)), 0, -36.8f, 13, .9f, m.r());
    for (int k = 0; k < 26000; ++k) { const float z = 25.5f + 11.5f * m.r(); m.put((m.r() * 2 - 1) * 10.5f, kGround, -z, 14, m.r(), m.r()); } for (int k = 0; k < 9000; ++k) { const float z = 6 + 28 * m.r(); m.put((m.r() - .5f) * 2 * 1200 * z / F, kGround, -z, 14, m.r(), m.r()); }
    for (int k = 0; k < 36000; ++k) { const float z = 2 + 35 * std::sqrt(m.r()), x = (m.r() * 2 - 1) * 62; if (std::abs(x) > 10.5f) m.put(x, kGround, -z, 14, m.r(), m.r()); } // on to both sides, beyond the screen: from afar one saw it end
    for (int k = 0; k < 15000; ++k) m.put(0, 0, 0, 15, m.r(), m.r());
    for (int k = 0; k < 30000; ++k) { const float s = m.r(); m.put(m.r(), s < .62f ? -.16f + 1.36f * m.r() : 1.2f - std::log(1 - .97f * m.r()) * .9f, 0, 8, s < .62f ? 1.f : .4f, m.r()); } for (int k = 0; k < 2600; ++k) m.put(m.r(), k & 1 ? -.16f : 1.2f, 0, 8, 1, m.r());
    for (int k = 0; k < 90000; ++k) m.put(0, 0, 0, 16, m.r(), m.r());
    for (int k = 0; k < 90000; ++k) m.put(0, 0, 0, 17, m.r(), m.r());
    for (int k = 0; k < 3000; ++k) { const float z = 5 + 30 * m.r(); m.put((m.r() - .5f) * 2 * 1150 * z / F, (690 - 1080 * m.r()) * z / F, -z, 18, m.r(), m.r()); }
    { const float z = 36.3f, half = 2.75f, foot = kGround + .1f; auto v = [&](float u, float w) { return Dome::Vertex{(u * 2 - 1) * half, foot + (1 - w) * half * 2, -z, {3, 1, 2, 1.15f}, u, w}; }; for (const auto& q : {v(0, 0), v(0, 1), v(1, 0), v(1, 0), v(0, 1), v(1, 1)}) o.solid.push_back(q); }
}

// seven gates; when the nearest has gone by it is the furthest again.
void gates(Dome::Place& o)
{
    Make m{o.grains, std::mt19937(47), {}, 737}; constexpr float kGround = -4.9f, kApart = 8.5f, kIn = 8.4f, kWide = 2.1f, kTop = 7.6f;
    auto bow = [&](float g, float more) { const float c = std::cos(g), s1 = std::sin(g); return P2{(c < 0 ? -1.f : 1.f) * (kIn + more) * std::pow(std::abs(c), .55f), kGround + (kTop + more - kGround) * std::pow(std::max(s1, 0.f), .66f)}; };
    for (int k = 0; k < 7; ++k) { const float z = -(float(k) + 1) * kApart; const int cuts = 72; auto six = [&](const auto& v) { for (const auto& q : {v(0, 0), v(0, 1), v(1, 0), v(1, 0), v(0, 1), v(1, 1)}) o.solid.push_back(q); };
        for (int c = 0; c < cuts; ++c) { const float a = float(c) / cuts, b = float(c + 1) / cuts; six([&](int u, int w) { const float g = w ? b : a; const P2 p = bow(g * 3.14159265f, u ? kWide : 0); return Dome::Vertex{p.x, p.y, z, {30, float(k), 0, 1}, float(u), g}; }); six([&](int u, int w) { const float g = w ? b : a; const P2 p = bow(g * 3.14159265f, 0); return Dome::Vertex{p.x, p.y, u ? z : z - 1.3f, {30, float(k), 1, 1}, float(u), g}; }); }
        for (float side : {-1.f, 1.f}) { const P2 a = bow(.70f, -.05f), b = bow(.94f, -.05f), low = bow(.10f, .02f); six([&](int u, int w) { const P2 p = w ? b : a; return Dome::Vertex{side * p.x, p.y, z - 1.5f - (u ? 2.6f : 0), {31, float(k), side, 1}, float(u), float(w)}; });
            six([&](int u, int w) { return Dome::Vertex{side * (low.x - .10f - .10f * float(u)), 1.2f + 4.2f * float(w), z - 1.4f, {32, float(k), side, 1}, float(u), float(w)}; });
            six([&](int u, int w) { const P2 p = w ? b : a; const float x0 = side * p.x, x1 = -side * (kIn + 1), y1 = w ? 3.4f : -2.6f; return Dome::Vertex{u ? x1 : x0, u ? y1 : p.y, z - 1.5f - 1.3f * float(u ? 0 : 1) - (side > 0 ? .6f : 0), {33, float(k), side, 1}, float(u), float(w)}; }); }
        const int many = 9000; for (int i = 0; i < many; ++i) { const P2 p = bow(3.14159265f * m.r(), i % 3 ? kWide + .1f : -.05f); m.put(p.x, p.y, float(k), 10, m.r(), m.r()); } }
    for (int k = 0; k < 105000; ++k) m.put((m.r() * 2 - 1) * (m.r() < .5f ? 9.f : 17.f), 0, m.r(), 14, m.r(), m.r());
    // rows of dots from floor to floor between the gates, five to each: the tunnel's shape, clear and even (what the arches had)
    for (int k = 0; k < 7 * 5; ++k) { const int n = 150; for (int i = 0; i < n; ++i) { const float g = (float(i) + .5f) / float(n); const P2 p = bow(g * 3.14159265f, .15f); m.put(p.x, p.y, float(k) / 5, 18, k % 5 == 2 ? 1.f : .55f, g); } }
    for (int k = 0; k < 90000; ++k) m.put(0, 0, m.r(), 13, m.r(), m.r());
    for (int k = 0; k < 74000; ++k) m.put(0, 0, 0, 15, m.r(), m.r());
    for (int k = 0; k < 52000; ++k) { const float s = m.r(); m.put(m.r(), s < .7f ? -.16f + 1.36f * m.r() : 1.2f - std::log(1 - .97f * m.r()) * .7f, 0, 8, s < .7f ? 1.f : .4f, m.r()); } for (int k = 0; k < 6000; ++k) m.put(m.r(), k & 1 ? -.16f : 1.2f, 0, 8, 1, m.r());
    { const float z = 52.f, half = 4.7f, foot = kGround + .25f; auto v = [&](float u, float w) { return Dome::Vertex{(u * 2 - 1) * half, foot + (1 - w) * half * 2, -z, {3, 1, 1, 1.15f}, u, w}; }; for (const auto& q : {v(0, 0), v(0, 1), v(1, 0), v(1, 0), v(0, 1), v(1, 1)}) o.solid.push_back(q); }
}

// Its land is worked out in dm_crater.comp; here only where its grains are.
void crater(Dome::Place& o)
{
    Make m{o.grains, std::mt19937(53), {}, 640};
    for (int k = 0; k < 262000; ++k) { const float z = 4.5f + 42 * std::pow(m.r(), .85f), u = m.r() * 2 - 1; m.put((k % 5 ? u * .86f : (u < 0 ? -.86f : .86f) + u * .42f) * z, 0, -z, 10, m.r(), m.r()); }
    for (int k = 0; k < 42000; ++k) m.put(0, 0, 0, 11, m.r(), m.r());
    for (int k = 0; k < 60000; ++k) { const float z = 4 + 34 * m.r(); m.put((m.r() * 2 - 1) * z * 1.12f, 0, -z, 12, m.r(), m.r()); }
    // blades that sweep out of the middle to both sides, as in Dab The Sky's showing of this place (38:00): one line each along its crest, and a sheet of grains hanging from it
    for (int n = 0; n < 26; ++n) for (int k = 0; k < 3400; ++k) { const float side = n & 1 ? 1.f : -1.f, j = float(n / 2) * .64f, s = std::pow(m.r(), .75f), crest = m.r() < .45f ? 0.f : std::pow(m.r(), 2.f); const float x = side * (1.5f + (6.f + 1.35f * j) * s), y = -2.45f + (2.3f + .95f * j) * std::pow(s, 1.75f) - .06f * j - crest * (.5f + 1.1f * s), z = -20.6f + (j - 3.f) * 1.15f * (.25f + s) + crest * .8f; m.put(x + .02f * (m.r() - .5f), y, z, 16, crest > 0 ? .4f : (n / 2) % 2 ? .95f : 1.f, s); }
    for (int n = 0; n < 12; ++n) for (int k = 0; k < (n < 2 ? 15000 : 3600); ++k) { const float c = m.r() * 2 - 1, a = 6.2831853f * m.r(), s1 = std::sqrt(1 - c * c); m.put(s1 * std::cos(a), c, s1 * std::sin(a), 13, float(n) / 15, m.r()); }
    for (int k = 0; k < 120000; ++k) m.put(0, 0, 0, 15, m.r(), m.r());
    auto quad = [&](float x0, float y0, float x1, float y1, float z) { const auto v = [&](float u, float w) { return Dome::Vertex{x0 + (x1 - x0) * u, y0 + (y1 - y0) * w, -z, {0, 0, 0, 0}, u, w}; }; for (const auto& q : {v(0, 0), v(0, 1), v(1, 0), v(1, 0), v(0, 1), v(1, 1)}) o.solid.push_back(q); };
    quad(-.95f, -3.1f, .95f, -2.18f, 19.4f);
    { auto v = [&](float u, float w) { return Dome::Vertex{0, 0, -19.45f, {0, 1, .62f, -2.16f}, u, w}; }; for (const auto& q : {v(0, 0), v(0, 1), v(1, 0), v(1, 0), v(0, 1), v(1, 1)}) o.solid.push_back(q); }
}

// After Levity's nebula of threads: only where the grains are; dm_silk.comp draws them out.
void silk(Dome::Place& o)
{
    Make m{o.grains, std::mt19937(59), {}, 540};
    for (int k = 0; k < 430000; ++k) { const float z = 3 + 33 * std::pow(m.r(), .75f); m.put((m.r() * 2 - 1) * (4 + z * .78f), (m.r() * 2 - 1) * (3 + z * .47f), -z, 10, m.r(), m.r()); }
    for (int k = 0; k < 9000; ++k) { const float z = 3 + 32 * m.r(); m.put((m.r() * 2 - 1) * (2 + z * .8f), (m.r() * 2 - 1) * (2 + z * .5f), -z, 13, m.r(), m.r()); }
}

// Dab The Sky, 41 to 50 minutes; Levity, 12 to 17 minutes. Lamps five units to the side, the measured ones stood 11, 25 and 39 away.
void lamps(Dome::Place& o)
{
    Make m{o.grains, std::mt19937(61), {}, 760}; constexpr float kGround = -4.3f; const float LZ[5] = {11.f, 17.5f, 25.f, 33.5f, 43.f};
    // the walls stand 10.5 to the side and bend over into a vault
    for (int k = 0; k < 150000; ++k) { const float z = 6 + 44 * std::pow(m.r(), .9f), g = 3.14159265f * m.r(), c = std::cos(g), s1 = std::sin(g); m.put((c < 0 ? -1.f : 1.f) * 10.8f * std::pow(std::abs(c), .45f), kGround + 15.5f * std::pow(s1, .7f), -z, 10, m.r(), m.r()); }
    // contour lines: bundles that run along the walls and climb a storey where something stands
    for (float side : {-1.f, 1.f}) for (int n = 0; n < 11; ++n) { const float base = kGround + (n < 6 ? .35f + .34f * float(n) : 5.4f + .34f * float(n - 6)), at = 17 + 1.1f * float(n % 6), at2 = 33 - .9f * float(n % 6); for (float z = 6; z < 48; z += .020f + .0016f * z) { const float up = 1 / (1 + std::exp(-(z - at) * 2.2f)) - 1 / (1 + std::exp(-(z - at2) * 2.2f)); m.put(side * (10.4f + .25f * std::sin(z * .3f)), base + 4.2f * up * (n < 6 ? 1.f : .6f), -z, 16, float(n) / 11, m.r()); } }
    // what shows how the hall runs away from us: the foot of each wall and the rail the lamps hang on, both towards the orb
    for (float side : {-1.f, 1.f}) for (int n = 0; n < 2; ++n) for (float z = 5; z < 49; z += .012f + .0013f * z) m.put(side * (n ? 5.f : 10.3f), n ? 6.75f : kGround + .05f, -z, 18, n ? 1.f : 0.f, m.r());
    for (int n = 0; n < 9; ++n) { const float r = 3.6f + .62f * float(n); for (float g = .05f; g < 3.09f; g += .016f / (r / 4)) m.put(std::cos(g) * r * .92f, -1.7f + std::sin(g) * r * 1.08f, -49.f + .5f * float(n), 17, float(n) / 9, m.r()); }
    for (int k = 0; k < 42000; ++k) { const float z = 4 + 46 * std::pow(m.r(), .8f); m.put((m.r() * 2 - 1) * std::min(36.f, z * .98f), kGround, -z, 14, m.r(), m.r()); }
    for (int k = 0; k < 26000; ++k) { const float z = 5 + 40 * m.r(); m.put((m.r() * 2 - 1) * std::min(10.5f, z * .85f), kGround + 12 * m.r(), -z, 13, m.r(), m.r()); }
    for (int k = 0; k < 60000; ++k) m.put(m.r(), m.r(), 0, 8, m.r(), m.r());
    auto six = [&](const auto& v) { for (const auto& q : {v(0, 0), v(0, 1), v(1, 0), v(1, 0), v(0, 1), v(1, 1)}) o.solid.push_back(q); };
    six([&](int u, int w) { return Dome::Vertex{(float(u) - .5f) * 17, 1.6f + 8.2f * float(w), -46.f, {44, 0, 0, 1}, float(u), float(w)}; });                       // a slab of light under the vault's end
    six([&](int u, int w) { return Dome::Vertex{(float(u) - .5f) * 22, -1.8f + (float(w) - .5f) * 22, -50.f, {42, 0, 0, 1}, float(u), float(w)}; });               // the orb and its glow
    for (int k = 4; k >= 0; --k) for (float side : {-1.f, 1.f}) { const float x = side * 5, y = 6.2f, z = -LZ[k];
        six([&](int u, int w) { return Dome::Vertex{x - side * .10f * 11 * (1 - float(w)) * .0f + (float(u) - .5f) * 9, y - 11.5f * (1 - float(w)), z, {40, float(k), side, 1}, float(u), float(w)}; });
        six([&](int u, int w) { return Dome::Vertex{x + (float(u) - .5f) * 1.5f, y + (float(w) - .5f) * 1.1f, z + .02f, {41, float(k), side, 1}, float(u), float(w)}; }); }
    for (int k = 4; k >= 0; --k) for (float side : {-1.f, 1.f}) six([&](int u, int w) { return Dome::Vertex{side * 5 + (float(u) - .5f) * 9, kGround + .02f, -LZ[k] + (float(w) - .5f) * 7, {38, float(k), side, 1}, float(u), float(w)}; });
    for (float side : {-1.f, 1.f}) six([&](int u, int w) { const float a = (float(u) - .5f) * 11, b = (float(w) - .5f) * 11; return Dome::Vertex{side * 8.3f + a * .24f, kGround + 3.1f + b, -19.5f + side * a * .971f, {43, 0, side, 1}, float(u), float(w)}; }); // they lean on the side walls: the outer edge is the nearer one, and the taller
}

// Levity, 18:40 to 23:00; Wooli, 2:14 to 3:12. Where the planets are is worked out in dm_planets.comp; the bubble is drawn round the origin and put in its place there.
void planets(Dome::Place& o)
{
    Make m{o.grains, std::mt19937(67), {}, 540};
    for (int n = 0; n < 9; ++n) for (int k = 0; k < (n == 0 ? 46000 : 27000); ++k) { const float c = m.r() * 2 - 1, a = 6.2831853f * m.r(), s1 = std::sqrt(1 - c * c); m.put(s1 * std::cos(a), c, s1 * std::sin(a), 20, float(n) / 15, m.r()); }
    for (int k = 0; k < 150000; ++k) { const float z = 12 + 24 * m.r(); m.put((m.r() * 2 - 1) * z * .80f, (m.r() * 2 - 1) * z * .46f, -z, 21, m.r(), m.r()); }
    for (int k = 0; k < 9000; ++k) { const float z = 4 + 30 * m.r(); m.put((m.r() * 2 - 1) * z * .80f, (m.r() * 2 - 1) * z * .48f, -z, 13, m.r(), m.r()); }
    auto six = [&](const auto& v) { for (const auto& q : {v(0, 0), v(0, 1), v(1, 0), v(1, 0), v(0, 1), v(1, 1)}) o.solid.push_back(q); };
    six([&](int u, int w) { return Dome::Vertex{(float(u) - .5f) * 2.7f, (float(w) - .5f) * 2.7f, 0, {45, 0, 0, 1}, float(u), float(w)}; });
    six([&](int u, int w) { return Dome::Vertex{(float(u) - .5f) * 1.22f, -.68f + 1.22f * float(w), .02f, {3, 1, 0, 1.2f}, float(u), 1 - float(w)}; });
    for (int k = 0; k < 64; ++k) { const float a = 6.2831853f * m.r(), r = std::sqrt(m.r()) * .90f, x = r * std::cos(a), y = r * std::sin(a), q = .010f + .034f * std::pow(m.r(), 2.f), id = m.r(); if (std::abs(x) < .42f && y < .32f && k % 4) continue; six([&](int u, int w) { return Dome::Vertex{x + (float(u) - .5f) * 2 * q, y + (float(w) - .5f) * 2 * q, .04f, {46, id, 0, 1}, float(u), float(w)}; }); }
}

// Wooli's short film with the green lamp; Dab The Sky, 6:50. Rows of square pillars 7.5 apart, seven of them; each row knows its number and is moved by the shader.
void neon(Dome::Place& o)
{
    Make m{o.grains, std::mt19937(71), {}, 700}; constexpr float kGround = -4.4f, kHalf = .62f; const float X[3] = {4.7f, 9.6f, 15.2f};
    auto edge = [&](float x0, float y0, float z0, float x1, float y1, float z1, int row, int kind) { // grains one behind the other, as close as they must be when the row is nearest
        const float len = std::hypot(x1 - x0, std::hypot(y1 - y0, z1 - z0)), near = std::max(3.5f, float(row) * 7.5f), id = m.r(); const int n = std::max(8, int(len / (1.25f * near / F))); for (int k = 0; k < n; ++k) { const float s = (float(k) + m.r()) / float(n); m.put(x0 + (x1 - x0) * s, y0 + (y1 - y0) * s, z0 + (z1 - z0) * s, kind, float(row) / 15, id); } };
    auto six = [&](const auto& v) { for (const auto& q : {v(0, 0), v(0, 1), v(1, 0), v(1, 0), v(0, 1), v(1, 1)}) o.solid.push_back(q); };
    for (int row = 0; row < 7; ++row) {
        const float zr = -(float(row) + 1) * 7.5f, kHigh = 6.5f + .56f * float(row + 1) * 7.5f; // up to where one can see when the row is furthest
        for (float side : {-1.f, 1.f}) for (int c = 0; c < (row < 2 ? 2 : 3); ++c) { const float x = side * X[c], in = x - side * kHalf, out = x + side * kHalf;
            for (float xe : {in, out}) edge(xe, kGround + .9f, kHalf, xe, kGround + kHigh, kHalf, row, 20); edge(in, kGround + .9f, -kHalf, in, kGround + kHigh, -kHalf, row, 20); if (row < 4) for (float u : {-.30f, .30f}) edge(x + u, kGround + 1.2f, kHalf, x + u, kGround + kHigh, kHalf, row, 20);
            for (int step = 0; step < 3; ++step) { const float w = kHalf + .34f - .15f * float(step), y0 = kGround + .30f * float(step), y1 = y0 + .30f; for (float y : {y0, y1}) { edge(x - w, y, w, x + w, y, w, row, 22); edge(x - side * w, y, w, x - side * w, y, -w, row, 22); } for (float xe : {x - w, x + w}) edge(xe, y0, w, xe, y1, w, row, 22); }
            const int skin = 3400 / (row + 1) + 500; for (int k = 0; k < skin; ++k) { const bool flank = m.r() < .4f; const float y = kGround + kHigh * std::pow(m.r(), 1.3f); m.put(flank ? in : x + (m.r() * 2 - 1) * kHalf, y, flank ? (m.r() * 2 - 1) * kHalf : kHalf, 23, float(row) / 15, m.r()); }
            // the pillar itself, black
            six([&](int u, int w) { return Dome::Vertex{x + (float(u) * 2 - 1) * kHalf, kGround + kHigh * float(w), zr + kHalf - .02f, {48, 0, 0, 1}, float(u), float(w)}; }); six([&](int u, int w) { return Dome::Vertex{in, kGround + kHigh * float(w), zr + kHalf - .02f - 2 * kHalf * float(u), {48, 0, 0, 1}, float(u), float(w)}; }); }
        if (row >= 2) { // a tall narrow arch with round corners across the aisle, one inside the other the further back
            const float wide = 3.5f - .22f * float(row), top = 8.6f - .5f * float(row), r = .9f; edge(-wide, kGround, 0, -wide, top - r, 0, row, 20); edge(wide, kGround, 0, wide, top - r, 0, row, 20); edge(-wide + r, top, 0, wide - r, top, 0, row, 20); for (float side : {-1.f, 1.f}) for (int k = 0; k < 6; ++k) { const float g0 = 1.5708f * float(k) / 6, g1 = 1.5708f * float(k + 1) / 6; edge(side * (wide - r + r * std::cos(g0)), top - r + r * std::sin(g0), 0, side * (wide - r + r * std::cos(g1)), top - r + r * std::sin(g1), 0, row, 20); } }
    }
    for (int k = 0; k < 150000; ++k) m.put(0, 0, 0, 21, m.r(), m.r());
    for (int k = 0; k < 30000; ++k) m.put((m.r() * 2 - 1) * 20, 0, m.r(), 14, m.r(), m.r());
    for (int k = 0; k < 15000; ++k) m.put(0, 0, m.r(), 13, m.r(), m.r());
    six([&](int u, int w) { return Dome::Vertex{(float(u) - .5f) * 7, kGround + 12.6f * float(w), -22.6f, {47, 0, 0, 1}, float(u), float(w)}; });
    six([&](int u, int w) { return Dome::Vertex{(float(u) - .5f) * 9, 2.55f + 2.6f * float(w), -22.2f, {39, 9, 2.6f, 1}, float(u), float(w)}; }); // the name, a neon sign over him
    six([&](int u, int w) { return Dome::Vertex{0, 0, -22.1f, {0, 1, .92f, -4.30f}, float(u), float(w)}; }); // he, black
}

// Wooli's short film at 0:23 (aFoaSfKuDl8): the hall as a drawing. The nave is 18 wide, its bays 8 deep, the vault half a circle.
void nave(Dome::Place& o)
{
    Make m{o.grains, std::mt19937(73), {}, 690}; constexpr float G = -4.2f, W = 9.f, S = 3.0f, B0 = 7.f, B = 8.f; float number = 0; double run = 0;
    using V3 = std::array<float, 3>; auto seg = [&](V3 a, V3 b, int kind, float dash = 1.15f) { const float len = std::sqrt((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2])); // z: how far, above 0
        for (float s = 0; s < len;) { const float q = s / len, z = a[2] + (b[2] - a[2]) * q; m.put(a[0] + (b[0] - a[0]) * q, a[1] + (b[1] - a[1]) * q, -z, kind, number, float(std::fmod((run + s) / dash, 1.0))); s += std::max(2.5f, z - 3) * 1.15f / F * (.6f + .8f * m.r()); } run += len; };
    auto fresh = [&] { number = m.r(); run = m.r() * 5; };
    auto arch = [&](float r, float cy, float z, float g0, float g1, int kind, float dash = 1.15f, float flat = 1) { const int n = 40; for (int k = 0; k < n; ++k) { const float a = g0 + (g1 - g0) * float(k) / n, b = g0 + (g1 - g0) * float(k + 1) / n; seg({r * std::cos(a), cy + r * flat * std::sin(a), z}, {r * std::cos(b), cy + r * flat * std::sin(b), z}, kind, dash); } };
    constexpr float pi = 3.14159265f;
    for (int i = 0; i <= 4; ++i) { const float z = B0 + B * float(i); for (const auto& [r, dz] : {std::pair<float, float>{W, 0.f}, {W - .55f, 0.f}, {W - .55f, .9f}}) { fresh(); for (float s : {-1.f, 1.f}) seg({s * r, G, z + dz}, {s * r, S, z + dz}, 26); arch(r, S, z + dz, 0, pi, 26); } for (float s : {-1.f, 1.f}) for (float y : {G, G + .5f, S}) { fresh(); seg({s * (W - .8f), y, z - .2f}, {s * (W - .8f), y, z + 1.1f}, 26); seg({s * (W - .8f), y, z - .2f}, {s * W, y, z - .2f}, 26); } }
    for (int i = 0; i < 4; ++i) for (float s : {-1.f, 1.f}) { const float z0 = B0 + B * float(i) + 2.0f, z1 = B0 + B * float(i + 1) - 1.4f, mid = (z0 + z1) / 2, r = (z1 - z0) / 2; // a tall window with a round top; its inner frame lies deeper
        for (const auto& [x, in] : {std::pair<float, float>{W, 0.f}, {W + 1.0f, .5f}}) { fresh(); const float a = z0 + in, b = z1 - in, y0 = -.7f + in, y1 = 2.6f, q = r - in; seg({s * x, y0, a}, {s * x, y1, a}, 26); seg({s * x, y0, b}, {s * x, y1, b}, 26); seg({s * x, y0, a}, {s * x, y0, b}, 26); for (int k = 0; k < 16; ++k) { const float g = pi * float(k) / 16, h = pi * float(k + 1) / 16; seg({s * x, y1 + q * std::sin(g), mid - q * std::cos(g)}, {s * x, y1 + q * std::sin(h), mid - q * std::cos(h)}, 26); } }
        for (float z : {z0, z1}) { fresh(); const float in = z == z0 ? .5f : -.5f; seg({s * W, -.7f, z}, {s * (W + 1), -.2f, z + in}, 26); seg({s * W, 2.6f, z}, {s * (W + 1), 2.6f, z + in}, 26); }
        for (int k = 1; k < 4; ++k) for (float off : {-.09f, .09f}) { fresh(); const float z = z0 + .5f + (z1 - z0 - 1) * float(k) / 4 + off; seg({s * (W + 1), -.2f, z}, {s * (W + 1), 2.6f + std::sqrt(std::max(0.f, (r - .5f) * (r - .5f) - (z - mid) * (z - mid))), z}, 26); }
        for (float y : {.9f, 2.6f}) { fresh(); seg({s * (W + 1), y, z0 + .5f}, {s * (W + 1), y, z1 - .5f}, 26); }
        for (float y : {-1.25f, -1.6f}) for (float x : {W, W - .35f}) { fresh(); seg({s * x, y, z0 - 1.1f}, {s * x, y, z1 + .5f}, 26); } // a ledge
        if (i & 1) for (float x : {W, W - 1.5f}) { fresh(); float y = G, z = z0 + .4f; for (int k = 0; k < 5; ++k) { seg({s * x, y, z}, {s * x, y + .36f, z}, 26, .7f); y += .36f; seg({s * x, y, z}, {s * x, y, z + .6f}, 26, .7f); if (x < W) { seg({s * x, y, z}, {s * W, y, z}, 26, .7f); } z += .6f; } seg({s * x, y, z}, {s * x, G, z}, 26, .7f); } // stairs
        else { fresh(); const float a = mid - .75f, b = mid + .75f; seg({s * W, G, a}, {s * W, -2.0f, a}, 26); seg({s * W, -2.0f, a}, {s * W, -2.0f, b}, 26); seg({s * W, -2.0f, b}, {s * W, G, b}, 26); fresh(); seg({s * W, G, a + .2f}, {s * W, -2.2f, a + .2f}, 26); seg({s * W, -2.2f, a + .2f}, {s * W, -2.2f, b - .2f}, 26); seg({s * W, -2.2f, b - .2f}, {s * W, G, b - .2f}, 26); } } // a small door
    for (int k = 2; k <= 10; ++k) { fresh(); const float g = pi * float(k) / 12; seg({W * std::cos(g), S + W * std::sin(g), B0}, {W * std::cos(g), S + W * std::sin(g), B0 + 4 * B}, 28); } for (int i = 0; i < 4; ++i) for (int k = 1; k < 4; ++k) { fresh(); arch(W, S, B0 + B * (float(i) + float(k) / 4), pi / 6, pi * 5 / 6, 28); }
    for (float s : {-1.f, 1.f}) for (float x : {W, 6.6f, 6.2f}) { fresh(); seg({s * x, G, 5}, {s * x, G, B0 + 4 * B + 2}, 26); }
    for (const auto& [r, z] : {std::pair<float, float>{5.2f, 40.5f}, {4.85f, 40.5f}, {4.4f, 42.5f}, {4.0f, 44.5f}}) for (int twice = 0; twice < 5; ++twice) { fresh(); for (float s : {-1.f, 1.f}) seg({s * r, G, z}, {s * r, .4f, z}, 27); arch(r, .4f, z, 0, pi, 27, 1.15f, 1.12f); } // the arch that burns
    for (float r : {1.9f, 1.65f}) for (int twice = 0; twice < 2; ++twice) { fresh(); for (float s : {-1.f, 1.f}) seg({s * r, G, 46}, {s * r, -.3f + (1.9f - r), 46}, 27); seg({-r, -.3f + (1.9f - r), 46}, {r, -.3f + (1.9f - r), 46}, 27); }
    for (float s : {-1.f, 1.f}) { fresh(); seg({s * 5.6f, G, 40.3f}, {s * 5.6f, .2f, 40.3f}, 26); seg({s * 8.8f, G, 40.3f}, {s * 8.8f, .2f, 40.3f}, 26); for (int k = 0; k < 14; ++k) { const float g = pi * float(k) / 14, h = pi * float(k + 1) / 14; seg({s * 7.2f + 1.6f * std::cos(g), .2f + 1.6f * std::sin(g), 40.3f}, {s * 7.2f + 1.6f * std::cos(h), .2f + 1.6f * std::sin(h), 40.3f}, 26); } } // niches
    for (int k = 0; k < 26000; ++k) { const float z = 4 + 38 * std::pow(m.r(), .8f); m.put((m.r() * 2 - 1) * std::min(W, z * .9f), G, -z, 14, m.r(), m.r()); }
    for (int k = 0; k < 9000; ++k) { const float z = 4 + 38 * m.r(); m.put((m.r() * 2 - 1) * std::min(W, z * .85f), G + 14 * m.r(), -z, 13, m.r(), m.r()); }
    { const float z = 46.2f, half = 1.9f; auto v = [&](float u, float w) { return Dome::Vertex{(u * 2 - 1) * half, G + .1f + (1 - w) * half * 2, -z, {3, 1, 0, 1.2f}, u, w}; }; for (const auto& q : {v(0, 0), v(0, 1), v(1, 0), v(1, 0), v(0, 1), v(1, 1)}) o.solid.push_back(q); }
}

// Wooli, 0:50 (nXY6QGWzlhk): fire, black figures before it, rubble. The figure is the song's.
void fire(Dome::Place& o)
{
    Make m{o.grains, std::mt19937(79), {}, 600};
    for (int k = 0; k < 250000; ++k) { const float a = m.r() + m.r() - 1; m.put(a * 9.5f, 0, -17.2f - 3.0f * m.r(), 24, m.r(), m.r()); }
    for (int k = 0; k < 34000; ++k) m.put((m.r() * 2 - 1) * 9.5f, 0, -14.8f - .6f * m.r(), 25, m.r(), m.r());
    for (int k = 0; k < 20000; ++k) m.put(0, 0, 0, 13, m.r(), m.r());
    for (int k = 0; k < 60000; ++k) { const float z = 5 + 26 * std::pow(m.r(), .8f); m.put((m.r() * 2 - 1) * z * .9f, -4.3f, -z, 14, m.r(), m.r()); }
    auto six = [&](const auto& v) { for (const auto& q : {v(0, 0), v(0, 1), v(1, 0), v(1, 0), v(0, 1), v(1, 1)}) o.solid.push_back(q); };
    six([&](int u, int w) { return Dome::Vertex{(float(u) - .5f) * 30, -4.6f + 17.f * float(w), -18.6f, {50, 0, 0, 1}, float(u), float(w)}; });
    six([&](int u, int w) { return Dome::Vertex{0, 0, -16.f, {0, 1, 1, -3.42f}, float(u), float(w)}; });
    six([&](int u, int w) { return Dome::Vertex{(float(u) - .5f) * 40, -4.55f, -26.f + 20.f * float(1 - w), {51, 0, 0, 1}, float(u), float(w)}; });
}

// Wooli's short film with the round door (ajkoJd-CGNs), 0:25 to 0:41: rings that step back into a round tunnel. A ring's grains are given by angle, radius and depth; the shader turns them.
void portal(Dome::Place& o)
{
    Make m{o.grains, std::mt19937(83), {}, 600}; constexpr float kTurn = 6.2831853f;
    for (int n = 0; n < 7; ++n) { const float r0 = 2.35f + .78f * float(n), z0 = -27 + 1.35f * float(n); const int many = 9000 + 2600 * n;
        for (int k = 0; k < many; ++k) { const float g = kTurn * m.r(), u = m.r(); if (u < .62f) m.put(g, r0 + .72f * m.r(), z0, 30, float(n) / 15, .7f * m.r()); else m.put(g, r0 + .74f, z0 + 1.35f * std::pow(m.r(), 1.3f), 30, float(n) / 15, .7f * m.r()); } // the step's face, and the wall up to the next
        for (int row = 0; row < 4; ++row) { // rows of dots with gaps, each its own; its colour with it
            const float r = r0 + (row == 0 ? .02f : row == 1 ? .27f : row == 2 ? .50f : .74f), apart = .030f + .004f * float(n); float g = kTurn * m.r(); const float end = g + kTurn; while (g < end - .1f) { const float len = row == 0 ? 1.0f + 2.2f * m.r() : .16f + 1.3f * std::pow(m.r(), 1.6f), gap = .14f + (row == 0 ? .3f : 1.0f) * m.r() * m.r(), own = .82f + .18f * m.r(); for (float a = 0; a < len && g + a < end; a += apart / r) for (int twice = 0; twice < 2; ++twice) m.put(g + a, r + .012f * (m.r() - .5f), z0 + .04f, 30, float(n) / 15, own); g += len + gap; } } }
    for (int k = 0; k < 120000; ++k) m.put(6.2831853f * m.r(), 0, m.r(), 31, m.r(), m.r());
    for (int k = 0; k < 13000; ++k) { const float z = 4 + 24 * m.r(); m.put((m.r() * 2 - 1) * z * .8f, (m.r() * 2 - 1) * z * .46f, -z, 13, m.r(), m.r()); }
    auto six = [&](const auto& v) { for (const auto& q : {v(0, 0), v(0, 1), v(1, 0), v(1, 0), v(0, 1), v(1, 1)}) o.solid.push_back(q); };
    six([&](int u, int w) { return Dome::Vertex{(float(u) - .5f) * 12, -.1f + (float(w) - .5f) * 12, -27.1f, {52, 0, 0, 1}, float(u), float(w)}; });
    six([&](int u, int w) { return Dome::Vertex{(float(u) - .5f) * 3.1f, -.1f - 1.6f + 3.1f * float(w), -27.f, {3, 1, 0, 1.15f}, float(u), 1 - float(w)}; });
    for (float side : {-1.f, 1.f}) six([&](int u, int w) { return Dome::Vertex{side * 6.2f + (float(u) - .5f) * 7, -2.6f + 9.8f * float(w), -14.5f, {54, 0, side, 1}, float(u), float(w)}; });
}

void bolt(Dome::Place& o)
{
    Make m{o.grains, std::mt19937(17), {}, 540};
    for (int k = 0; k < 90000; ++k) m.put(0, 0, 0, 3, m.r(), m.r());
    for (int k = 0; k < 9000; ++k) m.put(0, 0, 0, 4, m.r(), m.r());
    for (int k = 0; k < 1100; ++k) m.put((m.r() + m.r() - 1) * 8.5f, .2f + (m.r() + m.r() - 1) * 3.6f, (m.r() - .5f) * 2, 5, m.r(), m.r());
    // what it stands in (round 140; before that there was nothing round the name): a bank of storm clouds behind it, over the whole sky and out beyond a wide screen, and wet ground that carries the name upside down
    { auto six = [&](const auto& v) { for (const auto& q : {v(0, 0), v(0, 1), v(1, 0), v(1, 0), v(0, 1), v(1, 1)}) o.solid.push_back(q); };
      six([&](int u, int w) { return Dome::Vertex{(float(u) * 2 - 1) * 60, -2.9f + 32.f * float(w), -44.f, {56, 0, 0, 1}, float(u), float(w)}; });
      six([&](int u, int w) { return Dome::Vertex{(float(u) * 2 - 1) * (w ? 62.f : 8.f), -2.9f, w ? -44.f : -2.f, {57, 0, 0, 1}, float(u), float(w)}; }); }
    for (int k = 0; k < 110000; ++k) { const float z = 20 + 22 * std::pow(m.r(), 1.2f); m.put((m.r() * 2 - 1) * z * 1.02f, -3.2f + z * .62f * std::pow(m.r(), .85f), -z, 6, m.r(), m.r()); }
    for (int k = 0; k < 60000; ++k) { const float z = 5.2f + 38 * std::pow(m.r(), 1.7f); m.put((m.r() * 2 - 1) * (z + 4) * .98f, 0, -z, 7, m.r(), m.r()); }
    for (int k = 0; k < 26000; ++k) m.put(0, 0, 0, 8, m.r(), m.r()); // the strokes inside the clouds
}
}

Dome::Place Dome::place(int which)
{
    Place o; o.grains.reserve(size_t(3) << 20);
    if (which == DomeShot::Gate) gate(o); else if (which == DomeShot::Vault) vault(o); else if (which == DomeShot::Giant) giant(o); else if (which == DomeShot::Bolt) bolt(o); else if (which == DomeShot::Pillars) pillars(o); else if (which == DomeShot::Cocoon) cocoon(o); else if (which == DomeShot::Gates) gates(o); else if (which == DomeShot::Crater) crater(o); else if (which == DomeShot::Silk) silk(o); else if (which == DomeShot::Lamps) lamps(o); else if (which == DomeShot::Planets) planets(o); else if (which == DomeShot::Neon) neon(o); else if (which == DomeShot::Nave) nave(o); else if (which == DomeShot::Fire) fire(o); else if (which == DomeShot::Portal) portal(o);
    { // what is solid is laid down from the back to the front
        std::vector<std::array<Vertex, 3>> t(o.solid.size() / 3); memcpy(static_cast<void*>(t.data()), o.solid.data(), t.size() * sizeof t[0]); std::stable_sort(t.begin(), t.end(), [](const auto& a, const auto& b) { return a[0].z + a[1].z + a[2].z < b[0].z + b[1].z + b[2].z - 1e-4f; }); if (which == DomeShot::Vault || which == DomeShot::Gates || which == DomeShot::Lamps || which == DomeShot::Neon) memcpy(static_cast<void*>(o.solid.data()), t.data(), t.size() * sizeof t[0]);
    }
    if (o.solid.empty()) o.solid.assign(3, Vertex{0, 0, 1, {0, 0, 0, 0}, 0, 0});
    const size_t n = o.grains.size() / 4; lots(o.grains, which == DomeShot::Gate ? 1u | 2u | 8u | 16u | 32u : which == DomeShot::Vault ? 1u | 2u : which == DomeShot::Giant ? 1u << 8 | 1u << 7 : which == DomeShot::Pillars ? 1u << 10 | 1u << 15 : which == DomeShot::Cocoon ? 1u << 10 | 1u << 16 : which == DomeShot::Gates ? 1u << 15 : which == DomeShot::Silk || which == DomeShot::Lamps ? 1u << 10 : which == DomeShot::Nave ? 1u << 26 | 1u << 27 | 1u << 28 : which == DomeShot::Planets || which == DomeShot::Neon ? 1u << 21 : 0u, 3);
    o.grains.resize((n + 255) / 256 * 256 * 4, 0.f); // the last few stand nowhere: kind 0 at the eye
    for (size_t i = n; i < o.grains.size() / 4; ++i) { const quint32 w = 255u << 16; memcpy(&o.grains[i * 4 + 3], &w, 4); }
    return o;
}

namespace {
QPainterPath written(const QString& name) // the name as the program writes it
{
    QString say = name.trimmed().toUpper(); if (say.isEmpty()) say = QStringLiteral("ATOM");
    QFont font(QStringLiteral("Segoe UI")); font.setPixelSize(200); font.setWeight(QFont::Black); font.setStretch(134); font.setLetterSpacing(QFont::PercentageSpacing, 104); font.setHintingPreference(QFont::PreferNoHinting);
    QPainterPath path; path.addText(0, 0, font, say);
    if (const QRectF one = path.boundingRect(); one.width() > 12.5 * one.height() && say.contains(' ')) { // too long for one line: two, cut where they come out most alike
        int at = -1; for (int k = 0; k < say.size(); ++k) if (say[k] == ' ' && (at < 0 || std::abs(k - say.size() / 2) < std::abs(at - say.size() / 2))) at = k;
        path = {}; for (int k = 0; k < 2; ++k) { QPainterPath l; l.addText(0, 0, font, k ? say.mid(at + 1) : say.left(at)); l.translate(-l.boundingRect().center().x(), k * 185); path.addPath(l); }
    }
    return path;
}
QImage lettersOf(const QString& name) { const QPainterPath p = written(name).simplified(); const QRectF b = p.boundingRect(); QImage o(std::max(8, int(b.width() * 2)), std::max(8, int(b.height() * 2)), QImage::Format_Grayscale8); o.fill(0); QPainter q(&o); q.setRenderHint(QPainter::Antialiasing); q.scale(2, 2); q.translate(-b.topLeft()); q.fillPath(p, Qt::white); return o; }
}

// The figure on the pedestal, out of a picture of whom or what it shall be (how much of each place it covers, how bright it is there): dotted lines along its outline and along
// what one sees inside it, and grains all over it. Places are parts of the picture's side: x from its middle, y from its foot.
namespace {
void statue(std::vector<float>& out, const QImage& pic, bool lines)
{
    const int n = pic.width(), N = n * n; std::vector<float> a(size_t(N), 0.f), l(size_t(N), 0.f);
    for (int y = 0; y < n; ++y) { const uchar* p = pic.constScanLine(y); for (int x = 0; x < n; ++x, p += 4) { const size_t i = size_t(y) * n + x; a[i] = float(p[3]) / 255; l[i] = (.3f * float(p[0]) + .59f * float(p[1]) + .11f * float(p[2])) / 255; } }
    auto in = [&](int x, int y) { return x >= 0 && y >= 0 && x < n && y < n && a[size_t(y) * n + x] >= .5f; };
    double sum = 0, two = 0; int many = 0; for (int i = 0; i < N; ++i) if (a[size_t(i)] >= .5f) { sum += l[size_t(i)]; two += double(l[size_t(i)]) * l[size_t(i)]; ++many; } if (many < 40) { out.assign(size_t(Dome::kName) * 4, 0.f); for (int i = 0; i < Dome::kName; ++i) { const quint32 w = 255u << 16; memcpy(&out[size_t(i) * 4 + 3], &w, 4); } return; }
    const float mean = float(sum / many), wide = std::max(.06f, float(std::sqrt(std::max(0.0, two / many - double(mean) * mean))));
    // what is not him takes his mean, or his outline would be found twice; then softer, so that only the large shapes give lines
    std::vector<float> g(l), h(l); for (int i = 0; i < N; ++i) if (a[size_t(i)] < .5f) g[size_t(i)] = mean;
    const int r = std::max(1, n / 200); for (int round = 0; round < 3; ++round) { for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) { float v = 0; for (int k = -r; k <= r; ++k) v += g[size_t(y) * n + std::clamp(x + k, 0, n - 1)]; h[size_t(y) * n + x] = v / float(2 * r + 1); } for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) { float v = 0; for (int k = -r; k <= r; ++k) v += h[size_t(std::clamp(y + k, 0, n - 1)) * n + x]; g[size_t(y) * n + x] = v / float(2 * r + 1); } }
    std::vector<uchar> edge(size_t(N), 0); std::vector<P2> rim, inner;
    for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) if (in(x, y) && (!in(x - 1, y) || !in(x + 1, y) || !in(x, y - 1) || !in(x, y + 1)) && y < n - 3) rim.push_back({float(x), float(y)});
    if (lines) {
        std::vector<float> st(size_t(N), 0.f); const int far = std::max(2, n / 90);
        auto dx = [&](int x, int y) { return g[size_t(y) * n + x + 1] - g[size_t(y) * n + x - 1]; }; auto dy = [&](int x, int y) { return g[size_t(y + 1) * n + x] - g[size_t(y - 1) * n + x]; };
        for (int y = far; y < n - far; ++y) for (int x = far; x < n - far; ++x) if (in(x, y) && in(x - far, y) && in(x + far, y) && in(x, y - far) && in(x, y + far)) st[size_t(y) * n + x] = std::hypot(dx(x, y), dy(x, y));
        std::vector<float> all; for (int y = far; y < n - far; ++y) for (int x = far; x < n - far; ++x) { const float v = st[size_t(y) * n + x]; if (v <= 0) continue; const float ux = dx(x, y) / v, uy = dy(x, y) / v; auto at = [&](float px, float py) { const int i = int(px), j = int(py); const float u = px - float(i), w = py - float(j); return (st[size_t(j) * n + i] * (1 - u) + st[size_t(j) * n + i + 1] * u) * (1 - w) + (st[size_t(j + 1) * n + i] * (1 - u) + st[size_t(j + 1) * n + i + 1] * u) * w; }; if (v < at(float(x) + ux, float(y) + uy) || v < at(float(x) - ux, float(y) - uy)) continue; edge[size_t(y) * n + x] = 1; all.push_back(v); }
        // the strongest of them, as many as his outline is long and a little more; of those only what goes on for a while
        if (!all.empty()) { const size_t keep = std::min(all.size() - 1, rim.size() * 3 / 2); std::nth_element(all.begin(), all.begin() + std::ptrdiff_t(keep), all.end(), std::greater<>()); const float least = std::max(all[keep], .05f * wide), low = least * .5f; std::vector<uchar> seen(size_t(N), 0); std::vector<int> run;
            for (int i = 0; i < N; ++i) { if (!edge[size_t(i)] || seen[size_t(i)] || st[size_t(i)] < least) continue; run.assign(1, i); seen[size_t(i)] = 1; for (size_t k = 0; k < run.size(); ++k) for (int q = 0; q < 9; ++q) { const int j = run[k] + (q / 3 - 1) * n + q % 3 - 1; if (j >= 0 && j < N && edge[size_t(j)] && !seen[size_t(j)] && st[size_t(j)] >= low) { seen[size_t(j)] = 1; run.push_back(j); } } if (int(run.size()) < n / 22) continue; for (int j : run) inner.push_back({float(j % n), float(j / n)}); } }
    }
    Make m{out, std::mt19937(31), {}, 0}; out.clear(); out.reserve(size_t(Dome::kName) * 4); const int fill = Dome::kName * 7 / 16, line = Dome::kName - fill; auto place = [&](float x, float y, int kind, float tone, float own) { m.put((x + .5f) / float(n) - .5f, 1 - (y + .5f) / float(n), .5f * (m.r() - .5f), kind, tone, own); };
    const float spare = std::clamp(std::sqrt(float(many) / float(N) / .22f), .34f, 1.f); // a thin name gets as many grains as a whole figure: each of them less light
    float top = float(n), foot = 0; for (const P2& p : rim) { top = std::min(top, p.y); foot = std::max(foot, p.y); }
    for (int got = 0, tries = 0; got < fill && tries < fill * 80; ++tries) { const float x = m.r() * float(n), y = m.r() * float(n); const size_t i = size_t(std::min(int(y), n - 1)) * n + size_t(std::min(int(x), n - 1)); if (a[i] < .5f) continue; const float light = std::clamp(.5f + (l[i] - mean) / wide * .26f, .06f, 1.f); if (m.r() > .35f + .65f * light) continue; place(x, y, 4, std::clamp((foot - y) / std::max(1.f, foot - top), 0.f, 1.f), light * spare); ++got; }
    const size_t both = rim.size() + inner.size(); if (both) for (int k = 0; k < line; ++k) { const size_t j = size_t(m.r() * float(both)) % both; const P2 p = j < rim.size() ? rim[j] : inner[j - rim.size()]; place(p.x + .7f * (m.r() - .5f), p.y + .7f * (m.r() - .5f), 0, j < rim.size() ? 1.f : .62f, m.r()); }
    const size_t got = out.size() / 4; out.resize(size_t(Dome::kName) * 4, 0.f); for (size_t i = got; i < size_t(Dome::kName); ++i) { const quint32 w = 255u << 16; memcpy(&out[i * 4 + 3], &w, 4); } lots(out, 0, 6);
}
}

// Whether who was cut out of the cover can stand by himself as a statue: not cut off by the cover's upper edge or its sides, not tiny, in one piece. (The lower edge may cut him: he
// stands in spray.) alpha: how much of a place is him.
static bool entire(const QImage& sq, QString& note, bool& scrap) // scrap: too little of him to be shown anywhere
{
    const int n = sq.width(); std::vector<uchar> m(size_t(n) * n, 0); int all = 0, x0 = n, x1 = -1, y0 = n; int cx0 = n, cx1 = -1, cy0 = n; // the cover's own edges: it may not be square
    for (int y = 0; y < n; ++y) { const uchar* p = sq.constScanLine(y); for (int x = 0; x < n; ++x) { if (p[x * 4] | p[x * 4 + 1] | p[x * 4 + 2]) { cx0 = std::min(cx0, x); cx1 = std::max(cx1, x); cy0 = std::min(cy0, y); } if (p[x * 4 + 3] >= 128) { m[size_t(y) * n + x] = 1; ++all; x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); } } }
    if (!all) return false;
    int top = 0, left = 0, right = 0; auto in = [&](int x, int y) { return x >= 0 && y >= 0 && x < n && y < n && m[size_t(y) * n + x]; };
    for (int k = 0; k < n; ++k) { bool t = false, l = false, r = false; for (int e = 1; e < 8; ++e) { t |= in(k, cy0 + e); l |= in(cx0 + e, k); r |= in(cx1 - e, k); } top += t; left += l; right += r; }
    int most = 0; std::vector<int> run; for (int i = 0; i < n * n; ++i) { if (m[size_t(i)] != 1) continue; run.assign(1, i); m[size_t(i)] = 2; for (size_t k = 0; k < run.size(); ++k) { const int j = run[k], x = j % n; for (const int q : {x > 0 ? j - 1 : -1, x < n - 1 ? j + 1 : -1, j - n, j + n}) if (q >= 0 && q < n * n && m[size_t(q)] == 1) { m[size_t(q)] = 2; run.push_back(q); } } most = std::max(most, int(run.size())); }
    const double t = double(top) / n, s = double(std::max(left, right)) / n, share = double(all) / n / n, piece = double(most) / all; const bool ok = t < .05 && s < .28 && share > .10 && piece > .88;
    scrap = share < .10 || piece < .75; note = QStringLiteral("him: top %1, side %2, share %3, piece %4").arg(t, 0, 'f', 2).arg(s, 0, 'f', 2).arg(share, 0, 'f', 2).arg(piece, 0, 'f', 2); return ok;
}

Dome::Dress Dome::dress(const QImage& cover, const std::vector<float>& body, int field, bool clear, const QString& name, const QImage& sign, const QImage& emblem, bool lettered)
{
    Dress d; bool whole = body.size() == 1, scrap = false;
    QImage c = cover.isNull() ? QImage(512, 512, QImage::Format_RGBA8888) : cover.convertToFormat(QImage::Format_RGBA8888); if (cover.isNull()) c.fill(Qt::transparent);
    const int side = std::max(c.width(), c.height()), n = 512; QImage sq(n, n, QImage::Format_RGBA8888); sq.fill(Qt::transparent); { QPainter p(&sq); p.setRenderHint(QPainter::SmoothPixmapTransform); p.drawImage(QRectF((side - c.width()) * .5 * n / side, (side - c.height()) * .5 * n / side, double(c.width()) * n / side, double(c.height()) * n / side), c); }
    if (clear && body.size() == size_t(field) * field * 4) {
        double x0 = 1e9, x1 = -1, y0 = 1e9, y1 = -1, heavy = 0, sum = 0;
        for (int y = 0; y < n; ++y) { uchar* l = sq.scanLine(y); for (int x = 0; x < n; ++x) { // the field has the cover's own shape, its first row is the cover's upper edge
            const double cx = (double(x) + .5 - (side - c.width()) * .5 * n / side) / (double(c.width()) * n / side), cy = (double(y) + .5 - (side - c.height()) * .5 * n / side) / (double(c.height()) * n / side); if (cx < 0 || cy < 0 || cx >= 1 || cy >= 1) { l[x * 4 + 3] = 0; continue; }
            const float away = body[(size_t(std::clamp(int(cy * field), 0, field - 1)) * field + size_t(cx * field)) * 4]; const double a = std::clamp((.012 - double(away)) / .03, 0.0, 1.0); l[x * 4 + 3] = uchar(l[x * 4 + 3] * a); if (a > .5) { heavy += 1; sum += x; x0 = std::min(x0, double(x)); x1 = std::max(x1, double(x)); y0 = std::min(y0, double(y)); y1 = std::max(y1, double(y)); } } }
        whole = entire(sq, d.note, scrap);
        // Where the cover's own edge cuts him off he fades, in the places that show him as a picture: a straight cut looks like a fault.
        for (int y = 0; y < n; ++y) { uchar* l = sq.scanLine(y); for (int x = 0; x < n; ++x) { const double cx = (double(x) + .5 - (side - c.width()) * .5 * n / side) / (double(c.width()) * n / side), cy = (double(y) + .5 - (side - c.height()) * .5 * n / side) / (double(c.height()) * n / side), in = std::clamp(std::min({cx, 1 - cx, cy}) / .07, 0.0, 1.0); if (in < 1) l[x * 4 + 3] = uchar(l[x * 4 + 3] * in * in * (3 - 2 * in)); } }
        if (x1 > x0 + 30 && y1 > y0 + 30) { const double s = std::max(x1 - x0, y1 - y0) * 1.08, mid = (x0 + x1) / 2, mx = std::clamp(.4 * mid + .6 * sum / std::max(1.0, heavy), std::min(mid, x1 + 4 - s / 2), std::max(mid, x0 - 4 + s / 2)) /* where most of him is, not half way between an outstretched wing and the other side */, foot = y1 + 6; QImage near(n, n, QImage::Format_RGBA8888); near.fill(Qt::transparent); QPainter p(&near); p.setRenderHint(QPainter::SmoothPixmapTransform); p.drawImage(QRectF(0, 0, n, n), sq, QRectF(mx - s / 2, foot - s, s, s)); p.end(); sq = near; }
    }
    auto fitted = [&](const QImage& p, double room) { QImage o(n, n, QImage::Format_RGBA8888); o.fill(Qt::transparent); QImage w(p.size(), QImage::Format_RGBA8888); const QImage gray = p.convertToFormat(QImage::Format_Grayscale8); for (int y = 0; y < w.height(); ++y) for (int x = 0; x < w.width(); ++x) { const int v = gray.constScanLine(y)[x]; uchar* q = w.scanLine(y) + x * 4; q[0] = q[1] = q[2] = uchar(v); q[3] = uchar(std::min(255, v * 4)); }
        const double k = n * room / std::max(p.width(), p.height()); const QSizeF z(p.width() * k, p.height() * k); QPainter q(&o); q.setRenderHint(QPainter::SmoothPixmapTransform); if (k < .8) w = w.scaled(z.toSize(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation); q.drawImage(QRectF((n - z.width()) / 2, (n - z.height()) / 2, z.width(), z.height()), w); return o; };
    const bool person = clear && !body.empty() && !(scrap && !emblem.isNull()); QImage stands; if (person) d.shows = 1; else if (!emblem.isNull()) { d.shows = 2; } // in the doorway and in the hall
    if (person) { // a dark picture is made brighter: he stands alone in the dark there
        std::array<int, 256> many{}; int all = 0; for (int y = 0; y < n; ++y) { const uchar* p = sq.constScanLine(y); for (int x = 0; x < n; ++x) if (p[x * 4 + 3] >= 128) { ++many[size_t((p[x * 4] * 3 + p[x * 4 + 1] * 6 + p[x * 4 + 2]) / 10)]; ++all; } }
        int high = 255, seen = 0; while (high > 40 && seen + many[size_t(high)] < all / 12) seen += many[size_t(high--)]; const double gain = std::clamp(205.0 / high, 1.0, 2.6); if (gain > 1.02) for (int y = 0; y < n; ++y) { uchar* p = sq.scanLine(y); for (int x = 0; x < n * 4; ++x) if (x % 4 != 3) p[x] = uchar(std::min(255.0, p[x] * gain)); } }
    if (person && whole && !lettered) { stands = sq; d.high = 6.7f; d.foot = -3.42f; d.sign = true; d.note += QStringLiteral("; the statue: him"); }
    else if (!emblem.isNull()) { if (!person) sq = fitted(emblem, .80); d.sign = true; d.note += QStringLiteral("; the statue: the emblem"); stands = fitted(emblem, .98); d.high = 6.1f; const double w = std::max(emblem.width(), emblem.height()); d.foot = -3.25f - d.high * float(.5 - .49 * emblem.height() / w); }
    else { d.note += QStringLiteral("; the statue: the name"); const QImage word = !sign.isNull() ? sign : lettersOf(name); stands = fitted(word, .98); d.high = float(std::min(10.6, 3.4 * word.width() / std::max(1, word.height()))); d.foot = .45f - d.high / 2; }
    statue(d.statue, stands, true);
    d.cover = QImage(n * 2, n * 2, QImage::Format_RGBA8888); d.cover.fill(Qt::transparent); { QPainter p(&d.cover); p.setCompositionMode(QPainter::CompositionMode_Source); p.drawImage(0, 0, sq); p.drawImage(n, 0, stands);
        const QImage word = !sign.isNull() ? sign : lettersOf(name); const double a = double(word.width()) / std::max(1, word.height()), high = std::min(.48, .98 / a) * n * 2; QImage w = word.convertToFormat(QImage::Format_Grayscale8).scaled(QSize(std::max(1, int(high * a)), std::max(1, int(high))), Qt::IgnoreAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_RGBA8888); p.drawImage(QPointF(n - w.width() / 2., n * 1.5 - w.height() / 2.), w); } // under both, the lettering: dm.glsl, written()
    // the name: grains all over the letters, and along their edges; one unit high, its feet at 0
    QPainterPath path = written(name);
    path = path.simplified(); const QRectF b = sign.isNull() ? path.boundingRect() : QRectF(0, 0, sign.width(), sign.height());
    Make m{d.name, std::mt19937(23), {}, 0}; d.name.reserve(size_t(kName) * 4);
    if (b.width() < 2 || b.height() < 2) { d.wide = 1; d.name.assign(size_t(kName) * 4, 0.f); return d; }
    d.wide = float(b.width() / b.height()); const float hi = 100, wi = float(std::min(b.width() / b.height(), 40.0) * hi);
    QImage mask(int(wi) + 4, int(hi) + 4, QImage::Format_Grayscale8); mask.fill(0); { QPainter p(&mask); p.setRenderHint(QPainter::Antialiasing); p.translate(2, 2); p.scale(wi / b.width(), hi / b.height()); p.translate(-b.left(), -b.top()); if (sign.isNull()) p.fillPath(path, Qt::white); else { p.setRenderHint(QPainter::SmoothPixmapTransform); p.drawImage(b, sign); } }
    const int fill = kName * 3 / 4; int got = 0;
    for (long tries = 0; got < fill && tries < 60l * fill; ++tries) { const float x = m.r() * wi, y = m.r() * hi; if (const int v = mask.constScanLine(int(y) + 2)[int(x) + 2]; v < 60 || m.r() * 255 > float(v)) continue; const bool half = got & 1; m.put(x / hi - d.wide / 2, 1 - y / hi, 0, 11, half ? 1.f : 0.f, m.r()); ++got; }
    if (!sign.isNull()) { // along the edges of a picture
        std::vector<P2> rim; const int W = mask.width(), H = mask.height(); auto v = [&](int x, int y) { return x < 0 || y < 0 || x >= W || y >= H ? 0 : int(mask.constScanLine(y)[x]); }; for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) if (const int q = v(x, y); q >= 110 && std::min({v(x - 1, y), v(x + 1, y), v(x, y - 1), v(x, y + 1)}) < std::min(110, q - 30)) rim.push_back({float(x), float(y)});
        while (!rim.empty() && got < kName) { const P2 p = rim[size_t(m.r() * float(rim.size())) % rim.size()]; m.put((p.x - 2 + m.r()) / hi - d.wide / 2, 1 - (p.y - 2 + m.r()) / hi, 0, 12, got & 1 ? 1.f : 0.f, m.r()); ++got; }
    } else {
    double all = 0; const QList<QPolygonF> outlines = path.toSubpathPolygons(); for (const QPolygonF& q : outlines) for (qsizetype i = 1; i < q.size(); ++i) all += std::hypot(q[i].x() - q[i - 1].x(), q[i].y() - q[i - 1].y());
    const double step = all / (kName / 8.0 - 4); double at = 0; for (int twice = 0; twice < 2; ++twice) for (const QPolygonF& q : outlines) for (qsizetype i = 1; i < q.size(); ++i) { const double len = std::hypot(q[i].x() - q[i - 1].x(), q[i].y() - q[i - 1].y()); for (; at < len && got < kName; at += step) { const QPointF p = q[i - 1] + (q[i] - q[i - 1]) * (at / len); m.put(float((p.x() - b.left()) / b.height()) - d.wide / 2 + .006f * (m.r() - .5f), float(1 - (p.y() - b.top()) / b.height()) + .006f * (m.r() - .5f), 0, 12, twice ? 1.f : 0.f, m.r()); ++got; } at -= len; } }
    d.name.resize(size_t(kName) * 4, 0.f); for (int i = got; i < kName; ++i) { const quint32 w = 255u << 16; memcpy(&d.name[size_t(i) * 4 + 3], &w, 4); }
    lots(d.name, 1u << 11 | 1u << 12, 4);
    d.many = got; return d;
}

std::shared_ptr<DomeDress> DomeTurns::made(size_t k) const
{
    if (list.empty()) return {};
    const Turn& t = list[k % list.size()];
    return std::make_shared<DomeDress>(Dome::dress(cover, body, field, clear && !(t.mark && !t.emblem.isNull()), t.name, t.sign, t.emblem, t.mark));
}
