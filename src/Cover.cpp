#include "Cover.h"
#include "Depth.h"
#include <QPainterPath>
#include <QDir>
#include <QPainter>
#include <QRadialGradient>
#include <algorithm>
#include <cmath>
#include <numeric>
#include <random>

namespace {

// Without the model: bright and central things are taken to be near. Only a rough relief.
void roughDepth(const QImage& img, std::vector<float>& d)
{
    const int W = img.width(), H = img.height();
    const QImage small = img.scaled(48, 48, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).scaled(W, H, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    d.resize(size_t(W) * H);
    for (int y = 0; y < H; ++y) {
        const uchar* row = small.constScanLine(y);
        for (int x = 0; x < W; ++x) {
            const float lum = (row[x * 3] * 0.299f + row[x * 3 + 1] * 0.587f + row[x * 3 + 2] * 0.114f) / 255.f;
            const float cx = x / float(W - 1) * 2 - 1, cy = y / float(H - 1) * 2 - 1;
            d[size_t(y) * W + x] = lum * 0.45f + (1 - std::min(1.f, std::sqrt(cx * cx + cy * cy) * 0.75f)) * 0.55f;
        }
    }
}

// The mean of the pixels around each one (a box, twice).
std::vector<float> blurred(std::vector<float> v, int W, int H, int r)
{
    std::vector<float> t(v.size());
    for (int pass = 0; pass < 2; ++pass) {
        for (int y = 0; y < H; ++y) {
            double sum = 0;
            for (int x = -r; x <= r; ++x) sum += v[size_t(y) * W + std::clamp(x, 0, W - 1)];
            for (int x = 0; x < W; ++x) {
                t[size_t(y) * W + x] = float(sum / (2 * r + 1));
                sum += v[size_t(y) * W + std::min(W - 1, x + r + 1)] - v[size_t(y) * W + std::max(0, x - r)];
            }
        }
        for (int x = 0; x < W; ++x) {
            double sum = 0;
            for (int y = -r; y <= r; ++y) sum += t[size_t(std::clamp(y, 0, H - 1)) * W + x];
            for (int y = 0; y < H; ++y) {
                v[size_t(y) * W + x] = float(sum / (2 * r + 1));
                sum += t[size_t(std::min(H - 1, y + r + 1)) * W + x] - t[size_t(std::max(0, y - r)) * W + x];
            }
        }
    }
    return v;
}

float smooth(float a, float b, float x) { x = std::clamp((x - a) / (b - a), 0.f, 1.f); return x * x * (3 - 2 * x); }

// Fills what is missing from what lies around it.
void spread(std::vector<float>& v, const std::vector<float>& have, int W, int H)
{
    std::vector<float> a(v.size()), out(v), full(have);
    for (int r : {4, 16, 60, 200}) {
        for (size_t i = 0; i < v.size(); ++i) a[i] = v[i] * have[i];
        const std::vector<float> sum = blurred(a, W, H, r), n = blurred(have, W, H, r);
        for (size_t i = 0; i < v.size(); ++i) {
            if (full[i] >= 1 || n[i] < 1e-4f) continue;
            const float share = std::min(1 - full[i], n[i] * 3);
            out[i] = (full[i] > 0 ? out[i] * full[i] : 0) + sum[i] / n[i] * share;
            full[i] += share;
            out[i] /= full[i];
        }
    }
    v = std::move(out);
}

// How far inside the shape each pixel is (pixels to its nearest edge).
std::vector<float> inside(const std::vector<uchar>& in, int W, int H)
{
    std::vector<float> d(in.size());
    for (size_t i = 0; i < in.size(); ++i) d[i] = in[i] ? 1e4f : 0.f;
    auto at = [&](int x, int y) { return x < 0 || y < 0 || x >= W || y >= H ? 1e4f : d[size_t(y) * W + x]; }; // the picture's end is no edge
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
        float& v = d[size_t(y) * W + x];
        v = std::min({v, at(x - 1, y) + 1, at(x, y - 1) + 1, at(x - 1, y - 1) + 1.414f, at(x + 1, y - 1) + 1.414f});
    }
    for (int y = H - 1; y >= 0; --y) for (int x = W - 1; x >= 0; --x) {
        float& v = d[size_t(y) * W + x];
        v = std::min({v, at(x + 1, y) + 1, at(x, y + 1) + 1, at(x + 1, y + 1) + 1.414f, at(x - 1, y + 1) + 1.414f});
    }
    return d;
}

// Leaves out the crumbs: what is not joined to a large part of the subject.
thread_local QString gStands; // what standsOut measured, for the log

void dropCrumbs(std::vector<uchar>& in, int W, int H)
{
    std::vector<int> part(in.size(), -1), size, todo;
    for (int i = 0; i < int(in.size()); ++i) {
        if (!in[i] || part[i] >= 0) continue;
        part[i] = int(size.size());
        size.push_back(0);
        todo.assign(1, i);
        while (!todo.empty()) {
            const int p = todo.back(), x = p % W, y = p / W;
            todo.pop_back();
            ++size.back();
            const int next[4] = {x > 0 ? p - 1 : -1, x < W - 1 ? p + 1 : -1, y > 0 ? p - W : -1, y < H - 1 ? p + W : -1};
            for (int q : next) if (q >= 0 && in[q] && part[q] < 0) { part[q] = part[i]; todo.push_back(q); }
        }
    }
    if (size.empty()) return;
    const int most = *std::max_element(size.begin(), size.end());
    for (size_t i = 0; i < in.size(); ++i) if (in[i] && size[part[i]] < most * 0.06) in[i] = 0;
}

// Is what lies in front a subject, or only the ground, a frame, or an accident of a guessed depth? Pieces that only run
// along the edges of the picture are taken away; the rest must reach its middle and have a real edge in depth.
bool standsOut(std::vector<uchar>& in, const std::vector<float>& d, const QImage& img, int W, int H)
{
    const int N = W * H;
    auto middle = [&](int p) { const float x = (p % W + 0.5f) / W - 0.5f, y = (p / W + 0.5f) / H - 0.5f; return x * x / 0.09f + y * y / 0.1444f < 1; };
    std::vector<int> part(N, -1), todo;
    struct Piece { int n = 0, mid = 0, rim = 0; };
    std::vector<Piece> pieces;
    for (int i = 0; i < N; ++i) {
        if (!in[i] || part[i] >= 0) continue;
        const int id = int(pieces.size());
        pieces.push_back({});
        part[i] = id;
        todo.assign(1, i);
        while (!todo.empty()) {
            const int p = todo.back(), x = p % W, y = p / W;
            todo.pop_back();
            Piece& me = pieces[id];
            ++me.n;
            me.mid += middle(p);
            me.rim += x == 0 || y == 0 || x == W - 1 || y == H - 1;
            const int next[4] = {x > 0 ? p - 1 : -1, x < W - 1 ? p + 1 : -1, y > 0 ? p - W : -1, y < H - 1 ? p + W : -1};
            for (int q : next) if (q >= 0 && in[q] && part[q] < 0) { part[q] = id; todo.push_back(q); }
        }
    }
    int all = 0, mid = 0, whole = 0;
    for (int i = 0; i < N; ++i) whole += middle(i);
    for (int i = 0; i < N; ++i) if (in[i]) { const Piece& p = pieces[part[i]]; if (p.rim > W / 12 && p.mid < p.n * 0.15) in[i] = 0; }
    for (int i = 0; i < N; ++i) if (in[i]) { ++all; mid += middle(i); }
    // How far the depth falls across its edge, 5 points to either side.
    double fall = 0;
    int edge = 0;
    for (int y = 6; y < H - 6; ++y) for (int x = 6; x < W - 6; ++x) {
        const int i = y * W + x;
        if (!in[i]) continue;
        for (const auto& [dx, dy] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) if (!in[i + dy * W + dx]) { fall += d[i - 5 * (dy * W + dx)] - d[i + 5 * (dy * W + dx)]; ++edge; }
    }
    fall /= std::max(1, edge);
    const double reach = double(mid) / std::max(1, whole), share = double(all) / N;
    // How plain it is around it (how much of that has nearly one colour), and how much it stands out from that by its light and colour.
    double plain = 0, apart = 0;
    int mean[3] = {};
    if (all > 0 && all < N) {
        std::vector<uchar> of[3];
        for (int i = 0; i < N; ++i) if (!in[i]) { const uchar* c = img.constScanLine(i / W) + (i % W) * 3; for (int k = 0; k < 3; ++k) of[k].push_back(c[k]); }
        for (int k = 0; k < 3; ++k) { std::nth_element(of[k].begin(), of[k].begin() + of[k].size() / 2, of[k].end()); mean[k] = of[k][of[k].size() / 2]; }
        for (int i = 0; i < N; ++i) {
            const uchar* c = img.constScanLine(i / W) + (i % W) * 3;
            const int far = std::max({std::abs(c[0] - mean[0]), std::abs(c[1] - mean[1]), std::abs(c[2] - mean[2])});
            if (in[i]) apart += far > 40; else plain += far < 30;
        }
        plain /= N - all;
        apart /= all;
    }
    gStands = QStringLiteral("middle %1, edge %2, share %3, plain %4, apart %5").arg(reach, 0, 'f', 2).arg(fall, 0, 'f', 2).arg(share, 0, 'f', 2).arg(plain, 0, 'f', 2).arg(apart, 0, 'f', 2);
    // Only what nobody could mistake. Measured on real covers: a monster, an angel, a robot fall 0.55 to 0.82 at their edge; a heap of
    // test tubes, a hill with a tree, half a landscape 0.25 to 0.36. Better the artist's mark than something one cannot name.
    // And it must be one thing, or two: not crumbs of many.
    std::vector<int> mass;
    for (size_t k = 0; k < pieces.size(); ++k) mass.push_back(0);
    for (int i = 0; i < N; ++i) if (in[i]) ++mass[part[i]];
    std::sort(mass.rbegin(), mass.rend());
    const double main = double(mass.empty() ? 0 : mass[0] + (mass.size() > 1 ? mass[1] : 0)) / std::max(1, all);
    gStands += QStringLiteral(", whole %1").arg(main, 0, 'f', 2);
    // 0.45 until round 125: an angel on black (0.37), a woman, a lion, a flower, a disc were passed over. Looked at on 87 covers: from 0.35 on nearly all of them
    // are somebody or something; hills, seas and heaps stay at 0.33 or below.
    const bool yes = share > 0.03 && share < 0.65 && main > 0.80 && (reach > 0.17 ? fall > 0.35 : reach > 0.09 && fall > 0.55);
    if (yes && plain > 0.70 && apart > 0.5) { // on a plain ground its colour tells more than the depth: what hangs together with it and is not the ground is a part of it (a dark wing)
        std::vector<uchar> more = in;
        todo.clear();
        for (int i = 0; i < N; ++i) if (in[i]) todo.push_back(i);
        int n = all;
        while (!todo.empty()) {
            const int p = todo.back(), x = p % W, y = p / W;
            todo.pop_back();
            const int next[4] = {x > 0 ? p - 1 : -1, x < W - 1 ? p + 1 : -1, y > 0 ? p - W : -1, y < H - 1 ? p + W : -1};
            for (int q : next) if (q >= 0 && !more[q]) {
                const uchar* c = img.constScanLine(q / W) + (q % W) * 3;
                if (std::max({std::abs(c[0] - mean[0]), std::abs(c[1] - mean[1]), std::abs(c[2] - mean[2])}) > 24) { more[q] = 1; ++n; todo.push_back(q); }
            }
        }
        if (n < all * 1.9 && n < N * 0.65) in = more;
    }
    return yes;
}

// Where the picture cuts the subject off at a side, its body ends in a slope, not in a wall
// (how far in from the side, half the cover's height is 1; up: 0 at the foot of the picture, 1 at its top).
float slope(float up) { return 0.05f + 0.30f * smooth(0.f, 0.6f, up) + 0.015f * std::sin(up * 60); }

// Three colours that tell the cover: the most vivid, one unlike it, and the lightest.
void findPalette(const std::vector<float>& rgb, int N, QVector3D out[3])
{
    constexpr int K = 8;
    float c[K][3];
    double vivid[K] = {}, share[K] = {};
    std::vector<int> pick;
    for (int i = 0; i < N; i += 7) if (std::max({rgb[size_t(i) * 3], rgb[size_t(i) * 3 + 1], rgb[size_t(i) * 3 + 2]}) > 0.03f) pick.push_back(i);
    if (pick.size() < 50) return;
    auto g = [&](int i, int k) { return std::sqrt(rgb[size_t(i) * 3 + k]); };
    for (int j = 0; j < K; ++j) { // far from those already chosen
        int best = pick[pick.size() / 2];
        float far = -1;
        for (size_t n = 0; n < pick.size() && j > 0; n += 5) {
            float d = 9;
            for (int m = 0; m < j; ++m) { float e = 0; for (int k = 0; k < 3; ++k) e += (g(pick[n], k) - c[m][k]) * (g(pick[n], k) - c[m][k]); d = std::min(d, e); }
            if (d > far) { far = d; best = pick[n]; }
        }
        for (int k = 0; k < 3; ++k) c[j][k] = g(best, k);
    }
    for (int round = 0; round < 10; ++round) {
        double sum[K][3] = {}, n[K] = {};
        for (int i : pick) {
            int best = 0;
            float d = 1e9f;
            for (int j = 0; j < K; ++j) { float e = 0; for (int k = 0; k < 3; ++k) e += (g(i, k) - c[j][k]) * (g(i, k) - c[j][k]); if (e < d) { d = e; best = j; } }
            for (int k = 0; k < 3; ++k) sum[best][k] += g(i, k);
            n[best] += 1;
        }
        for (int j = 0; j < K; ++j) { share[j] = n[j] / pick.size(); if (n[j] > 0) for (int k = 0; k < 3; ++k) c[j][k] = float(sum[j][k] / n[j]); }
    }
    QVector3D col[K];
    auto light = [&](int j) { return std::max({c[j][0], c[j][1], c[j][2]}); };
    int a = 0, b = 0, w = 0;
    for (int j = 0; j < K; ++j) {
        const float mx = light(j), mn = std::min({c[j][0], c[j][1], c[j][2]}), sat = mx > 0.01f ? (mx - mn) / mx : 0;
        vivid[j] = (0.06 + sat * mx) * std::pow(share[j], 0.35);
        for (int k = 0; k < 3; ++k) col[j][k] = std::pow(c[j][k] / std::max(mx, 0.01f), 2.4f); // linear, at full strength
        if (vivid[j] > vivid[a]) a = j;
    }
    double best = -1;
    for (int j = 0; j < K; ++j) {
        const double v = share[j] < 0.004 ? 0 : (0.05 + (col[j] - col[a]).length()) * (0.1 + vivid[j]);
        if (j != a && v > best) { best = v; b = j; }
        if (share[j] > 0.003 && c[j][0] + c[j][1] + c[j][2] > c[w][0] + c[w][1] + c[w][2]) w = j;
    }
    out[0] = col[a]; out[1] = col[b]; out[2] = col[w];
}

void savePlane(const std::vector<float>& d, int W, int H, const QString& path)
{
    QImage out(W, H, QImage::Format_Grayscale8);
    for (int y = 0; y < H; ++y) {
        uchar* row = out.scanLine(y);
        for (int x = 0; x < W; ++x) row[x] = uchar(std::clamp(d[size_t(y) * W + x], 0.f, 1.f) * 255);
    }
    out.save(path);
}

// A shape (1 where it is) as points for the particles, most of them on its outline.
// lines: what is drawn inside it with colour alone; light: how bright each place is (both may be left out).
Logo logoFrom(const std::vector<uchar>& m, int W, int H, quint32 seed, const std::vector<uchar>* lines = nullptr, const std::vector<float>* light = nullptr)
{
    Logo out;
    int x0 = W, x1 = -1, y0 = H, y1 = -1;
    std::vector<int> edge, fill;
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
        const int i = y * W + x;
        if (!m[i]) continue;
        x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y);
        const bool rim = x == 0 || y == 0 || x == W - 1 || y == H - 1 || !m[i - 1] || !m[i + 1] || !m[i - W] || !m[i + W];
        (rim || (lines && (*lines)[i]) ? edge : fill).push_back(i);
    }
    if (edge.size() < 60 || x1 - x0 < 12 || y1 - y0 < 4) return out;
    const float half = (x1 - x0 + 1) / 2.f, cx = (x0 + x1 + 1) / 2.f, cy = (y0 + y1 + 1) / 2.f;
    out.tall = float(y1 - y0 + 1) / (x1 - x0 + 1);
    out.points.resize(size_t(kLogo) * kLogo * 4);
    std::mt19937 rng(seed * 7919u + 13);
    std::uniform_real_distribution<float> uni(0.f, 1.f);
    for (int n = 0; n < kLogo * kLogo; ++n) {
        const bool onEdge = fill.empty() || uni(rng) < 0.7f;
        const std::vector<int>& from = onEdge ? edge : fill;
        int i = from[std::min(from.size() - 1, size_t(uni(rng) * from.size()))];
        if (!onEdge && light) for (int k = 0; k < 12 && uni(rng) > (*light)[i]; ++k) i = from[std::min(from.size() - 1, size_t(uni(rng) * from.size()))];
        float* p = &out.points[size_t(n) * 4];
        p[0] = (i % W + uni(rng) - cx) / half;
        p[1] = -(i / W + uni(rng) - cy) / half;
        p[2] = onEdge ? 1.f : 0.f;
        p[3] = 0;
    }
    for (int gy = 0; gy < kLogo; ++gy) for (int gx = 0; gx < kLogo; ++gx) {
        const float ax = cx + (gx / float(kLogo) * 2 - 1) * 1.1f * half, bx = cx + ((gx + 1) / float(kLogo) * 2 - 1) * 1.1f * half;
        const float ay = cy - ((gy + 1) / float(kLogo) * 2 - 1) * 1.1f * half * out.tall, by = cy - (gy / float(kLogo) * 2 - 1) * 1.1f * half * out.tall;
        int in = 0, all = 0;
        for (int y = int(ay); y <= int(by); ++y) for (int x = int(ax); x <= int(bx); ++x) { ++all; in += x >= 0 && y >= 0 && x < W && y < H && m[y * W + x]; }
        out.points[(size_t(gy) * kLogo + gx) * 4 + 3] = all ? float(in) / all : 0.f;
    }
    out.found = true;
    return out;
}

// The lines inside a mark that only its colours draw: letters on a badge, a face. Edges as Canny finds them:
// the steepest places, followed as long as they go on; short bits (texture) are left out.
std::vector<uchar> innerLines(const QImage& img, const std::vector<uchar>& m)
{
    const int W = img.width(), H = img.height(), N = W * H;
    std::vector<float> c[3], steep(N, 0.f);
    std::vector<uchar> way(N, 0), out(N, 0);
    for (int k = 0; k < 3; ++k) {
        c[k].resize(N);
        for (int y = 0; y < H; ++y) { const uchar* row = img.constScanLine(y); for (int x = 0; x < W; ++x) c[k][y * W + x] = row[x * 4 + k]; }
        for (int round = 0; round < 2; ++round) { // a little softer
            std::vector<float> s(c[k]);
            for (int y = 1; y < H - 1; ++y) for (int x = 1; x < W - 1; ++x) {
                const int i = y * W + x;
                s[i] = (4 * c[k][i] + 2 * (c[k][i - 1] + c[k][i + 1] + c[k][i - W] + c[k][i + W]) + c[k][i - W - 1] + c[k][i - W + 1] + c[k][i + W - 1] + c[k][i + W + 1]) / 16;
            }
            c[k].swap(s);
        }
    }
    const int in = 4; // this far from the outline, which is drawn anyway
    std::vector<uchar> deep(m);
    for (int round = 0; round < in; ++round) {
        std::vector<uchar> s(deep);
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
            const int i = y * W + x;
            if (x == 0 || y == 0 || x == W - 1 || y == H - 1 || !deep[i - 1] || !deep[i + 1] || !deep[i - W] || !deep[i + W]) s[i] = 0;
        }
        deep.swap(s);
    }
    for (int y = 1; y < H - 1; ++y) for (int x = 1; x < W - 1; ++x) {
        const int i = y * W + x;
        if (!deep[i]) continue;
        for (int k = 0; k < 3; ++k) {
            const std::vector<float>& a = c[k];
            const float gx = (a[i + 1] - a[i - 1]) * 2 + a[i - W + 1] - a[i - W - 1] + a[i + W + 1] - a[i + W - 1];
            const float gy = (a[i + W] - a[i - W]) * 2 + a[i + W - 1] - a[i - W - 1] + a[i + W + 1] - a[i - W + 1];
            const float s = std::sqrt(gx * gx + gy * gy) / 4;
            if (s <= steep[i]) continue;
            steep[i] = s;
            const float ax = std::abs(gx), ay = std::abs(gy);
            way[i] = ax > 2.4f * ay ? 0 : ay > 2.4f * ax ? 1 : gx * gy > 0 ? 2 : 3;
        }
    }
    const int side[4] = {1, W, W + 1, W - 1};
    std::vector<uchar> thin(N, 0);
    for (int y = 1; y < H - 1; ++y) for (int x = 1; x < W - 1; ++x) {
        const int i = y * W + x, s = side[way[i]];
        if (steep[i] > 9 && steep[i] >= steep[i - s] && steep[i] >= steep[i + s]) thin[i] = 1;
    }
    // A shape whose outline says it all (letters cut out) needs only the strong ones: the rest is texture or a bevel.
    double area = 0, round = 0;
    for (int y = 1; y < H - 1; ++y) for (int x = 1; x < W - 1; ++x) { const int i = y * W + x; if (m[i]) { area += 1; round += !m[i - 1] || !m[i + 1] || !m[i - W] || !m[i + W]; } }
    const double rich = round / std::sqrt(std::max(area, 1.0));
    const float enough = rich > 10 ? 50.f : 24.f;
    std::vector<int> chain;
    const size_t least = size_t(std::max(24, W / 18));
    for (int at = 0; at < N; ++at) {
        if (thin[at] != 1) continue;
        chain.assign(1, at);
        thin[at] = 2;
        int strong = 0;
        for (size_t n = 0; n < chain.size(); ++n) {
            const int i = chain[n];
            strong += steep[i] > enough;
            for (int dy = -1; dy <= 1; ++dy) for (int dx = -1; dx <= 1; ++dx) { const int j = i + dy * W + dx; if (j >= 0 && j < N && thin[j] == 1) { thin[j] = 2; chain.push_back(j); } }
        }
        if (chain.size() >= least && strong * 3 > int(chain.size())) for (int i : chain) out[i] = 1;
    }
    return out;
}

} // namespace

// Only the mark itself, without what is empty around it.
static QImage trimmed(const std::vector<uchar>& m, const std::vector<float>* light, int W, int H)
{
    int x0 = W, x1 = -1, y0 = H, y1 = -1;
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) if (m[size_t(y) * W + x]) { x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); }
    if (x1 < x0) return {};
    QImage out(x1 - x0 + 1, y1 - y0 + 1, QImage::Format_Grayscale8);
    for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) {
        const size_t i = size_t(y) * W + x;
        out.scanLine(y - y0)[x - x0] = m[i] ? uchar(light ? 70 + 185 * std::clamp((*light)[i], 0.f, 1.f) : 255) : 0;
    }
    return out;
}

Logo buildLogo(const std::vector<uchar>& shape, int w, int h) { Logo out = logoFrom(shape, w, h, 1); out.picture = trimmed(shape, nullptr, w, h); return out; }

std::vector<QImage> partsOf(const QImage& mark)
{
    const QImage img = mark.convertToFormat(QImage::Format_RGBA8888);
    const int W = img.width(), H = img.height();
    if (W < 16 || H < 16) return {mark};
    struct Box { int x0, y0, x1, y1; float wide() const { return float(x1 - x0 + 1) / (y1 - y0 + 1); } int tall() const { return y1 - y0 + 1; } };
    auto box = [&](int from, int to) {
        Box b{W, H, -1, -1};
        for (int y = from; y < to; ++y) for (int x = 0; x < W; ++x) if (img.constScanLine(y)[x * 4 + 3] >= 128) { b.x0 = std::min(b.x0, x); b.x1 = std::max(b.x1, x); b.y0 = std::min(b.y0, y); b.y1 = std::max(b.y1, y); }
        return b;
    };
    const Box all = box(0, H);
    if (all.x1 < 0) return {mark};
    const int h = all.tall();
    int at = -1, most = 0, from = -1;
    for (int y = all.y0 + h / 10; y <= all.y1 - h / 10; ++y) { // the widest empty stripe across it
        int n = 0;
        for (int x = 0; x < W; ++x) n += img.constScanLine(y)[x * 4 + 3] >= 128;
        if (n <= W / 50) { if (from < 0) from = y; if (y - from + 1 > most) { most = y - from + 1; at = from; } } else from = -1; // a thin point may reach across
    }
    if (most < std::max(2, h / 100)) return {mark};
    const Box a = box(all.y0, at), b = box(at + most, all.y1 + 1);
    if (a.x1 < 0 || b.x1 < 0) return {mark};
    const Box& emblem = a.tall() > b.tall() ? a : b, &name = a.tall() > b.tall() ? b : a;
    if (emblem.wide() > 2.2f || name.wide() < 2.2f || emblem.tall() < h * 0.45f || name.tall() < h * 0.10f) return {mark};
    auto cut = [&](const Box& k) { return img.copy(std::max(0, k.x0 - 3), std::max(0, k.y0 - 3), k.x1 - k.x0 + 7, k.y1 - k.y0 + 7); };
    return {cut(emblem), cut(name)};
}

QImage together(const std::vector<QImage>& marks)
{
    const int n = int(marks.size());
    if (n < 2) return n ? marks[0] : QImage();
    // Names one above the other, emblems side by side; each of them about as large as the others.
    int wide = 0;
    for (const QImage& m : marks) wide += m.width() > m.height() * 2;
    const bool stacked = wide * 2 > n;
    std::vector<QSizeF> size;
    double sum = 0, most = 0;
    for (const QImage& m : marks) {
        const double a = std::clamp(double(m.width()) / m.height(), 0.4, 9.0), w = 300 * std::sqrt(std::min(a, 5.0));
        size.push_back({w, w * m.height() / m.width()});
        sum += stacked ? size.back().height() : size.back().width();
        most = std::max(most, stacked ? size.back().width() : size.back().height());
    }
    const double gap = stacked ? 70 : 110, all = sum + gap * (n - 1);
    QImage out(int(stacked ? most : all) + 8, int(stacked ? all : most) + 8, QImage::Format_RGBA8888);
    out.fill(Qt::transparent);
    double at = 4;
    for (int k = 0; k < n; ++k) {
        const QSize s = size[k].toSize();
        const QImage m = marks[k].convertToFormat(QImage::Format_Grayscale8).scaled(s, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        const int x0 = int(stacked ? (out.width() - s.width()) / 2.0 : at), y0 = int(stacked ? at : (out.height() - s.height()) / 2.0);
        for (int y = 0; y < s.height() && y + y0 < out.height(); ++y) for (int x = 0; x < s.width() && x + x0 < out.width(); ++x) {
            const uchar v = m.constScanLine(y)[x];
            uchar* p = out.scanLine(y + y0) + (x + x0) * 4;
            p[0] = p[1] = p[2] = v;
            p[3] = uchar(std::min(255, v * 4));
        }
        at += (stacked ? s.height() : s.width()) + gap;
    }
    return out;
}

Logo buildLogo(const QImage& picture)
{
    QImage img = picture.convertToFormat(QImage::Format_RGBA8888);
    if (img.isNull()) return {};
    const int longest = std::max(img.width(), img.height());
    if (longest > 720) img = img.scaled(img.width() * 720 / longest, img.height() * 720 / longest, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    const int W = img.width(), H = img.height(), N = W * H;
    if (W < 16 || H < 8) return {};
    int clear = 0;
    double edge[3] = {0, 0, 0};
    int edgeN = 0;
    for (int y = 0; y < H; ++y) {
        const uchar* row = img.constScanLine(y);
        for (int x = 0; x < W; ++x) {
            clear += row[x * 4 + 3] < 128;
            if (x == 0 || y == 0 || x == W - 1 || y == H - 1) { for (int k = 0; k < 3; ++k) edge[k] += row[x * 4 + k]; ++edgeN; }
        }
    }
    const bool cut = clear > N / 50; // transparent around it; otherwise whatever differs from its border
    std::vector<uchar> m(N);
    for (int y = 0; y < H; ++y) {
        const uchar* row = img.constScanLine(y);
        for (int x = 0; x < W; ++x) {
            int far = 0;
            for (int k = 0; k < 3; ++k) far = std::max(far, std::abs(row[x * 4 + k] - int(edge[k] / edgeN)));
            m[y * W + x] = cut ? row[x * 4 + 3] >= 128 : far > 70;
        }
    }
    float most = 0;
    std::vector<float> light(N, 1.f);
    for (int i = 0; i < N; ++i) if (m[i]) { const uchar* p = img.constScanLine(i / W) + i % W * 4; light[i] = std::max({p[0], p[1], p[2]}) / 255.f; most = std::max(most, light[i]); }
    // A black one is black all over; a few pale points along its edge do not make it a picture with light and dark (two black triangles once were ten dots).
    { std::vector<float> lit; for (int i = 0; i < N; ++i) if (m[i]) lit.push_back(light[i]); if (!lit.empty()) { const auto at = lit.begin() + std::ptrdiff_t(lit.size() * 95 / 100); std::nth_element(lit.begin(), at, lit.end()); if (*at <= 0.15f) most = 0; } }
    if (most > 0.15f) for (float& v : light) v = std::min(1.f, 0.06f + v / most); // dark parts of it stay dark; a black one is filled evenly
    else std::fill(light.begin(), light.end(), 1.f);
    const std::vector<uchar> lines = innerLines(img, m);
    Logo out = logoFrom(m, W, H, 1, &lines, &light);
    out.note = QStringLiteral("a picture");
    out.picture = trimmed(m, &light, W, H);
    return out;
}

namespace {
// The program's own mark: its outline in a picture of 640 x 640, and how far the note has come apart there (0 whole .. 1 gone).
const QString kMark = QStringLiteral("atom-mark");
double noteLoose(double x, double y);
QPainterPath noteForm()
{
    static const double note[][2] = {{0.7240, 0.1324}, {0.7135, 0.1298}, {0.6965, 0.1340}, {0.3803, 0.2436}, {0.3702, 0.2479}, {0.3607, 0.2558}, {0.3565, 0.2638}, {0.3538, 0.2754}, {0.3538, 0.6615}, {0.3490, 0.6684}, {0.3427, 0.6711}, {0.2977, 0.6785}, {0.2638, 0.6901}, {0.2357, 0.7060}, {0.2230, 0.7161}, {0.2092, 0.7309}, {0.1976, 0.7495}, {0.1912, 0.7648}, {0.1870, 0.7834}, {0.1870, 0.8040}, {0.1901, 0.8183}, {0.1965, 0.8326}, {0.2029, 0.8416}, {0.2156, 0.8528}, {0.2251, 0.8581}, {0.2368, 0.8623}, {0.2537, 0.8649}, {0.2691, 0.8649}, {0.2807, 0.8633}, {0.2982, 0.8591}, {0.3146, 0.8533}, {0.3422, 0.8385}, {0.3602, 0.8236}, {0.3761, 0.8051}, {0.3888, 0.7834}, {0.3951, 0.7654}, {0.3999, 0.7336}, {0.3999, 0.4375}, {0.4015, 0.4301}, {0.4041, 0.4253}, {0.4094, 0.4206}, {0.4163, 0.4174}, {0.6758, 0.3284}, {0.6817, 0.3300}, {0.6849, 0.3332}, {0.6870, 0.3390}, {0.6864, 0.5466}, {0.6817, 0.5530}, {0.6769, 0.5551}, {0.6298, 0.5630}, {0.5985, 0.5736}, {0.5773, 0.5847}, {0.5583, 0.5985}, {0.5461, 0.6102}, {0.5392, 0.6192}, {0.5265, 0.6425}, {0.5201, 0.6647}, {0.5196, 0.6891}, {0.5222, 0.7013}, {0.5286, 0.7161}, {0.5365, 0.7272}, {0.5466, 0.7362}, {0.5577, 0.7426}, {0.5715, 0.7474}, {0.5853, 0.7495}, {0.6022, 0.7495}, {0.6329, 0.7431}, {0.6499, 0.7368}, {0.6658, 0.7288}, {0.6891, 0.7119}, {0.7097, 0.6886}, {0.7214, 0.6684}, {0.7272, 0.6525}, {0.7309, 0.6340}, {0.7331, 0.6086}, {0.7331, 0.1515}, {0.7309, 0.1414}};
    QPainterPath form;
    const auto at = [](double x, double y) { return QPointF(320 + (x - 0.46) * 640 * 0.95, 320 + (y - 0.4975) * 640 * 0.95); };
    for (size_t k = 0; k < std::size(note); ++k) k ? form.lineTo(at(note[k][0], note[k][1])) : form.moveTo(at(note[k][0], note[k][1]));
    form.closeSubpath();
    return form;
}
// The note as it stands: its outline chipped a little by the wind, most where it faces it (left) and towards its loose ends. 0 .. 255
std::vector<uchar> noteSolid(int W, int H)
{
    QImage form(W, H, QImage::Format_Grayscale8);
    form.fill(0);
    QPainter p(&form);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(W / 640.0, H / 640.0);
    p.fillPath(noteForm(), Qt::white);
    p.end();
    const auto chance = [](int x, int y) { quint32 h = quint32(x) * 374761393u + quint32(y) * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return double((h ^ (h >> 16)) & 0xffffff) / 0xffffff; };
    const auto noise = [&](double x, double y) {
        const int i = int(std::floor(x)), j = int(std::floor(y));
        double u = x - i, v = y - j;
        u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v);
        return (chance(i, j) * (1 - u) + chance(i + 1, j) * u) * (1 - v) + (chance(i, j + 1) * (1 - u) + chance(i + 1, j + 1) * u) * v - 0.5;
    };
    std::vector<uchar> out(size_t(W) * H);
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
        const double X = x * 640.0 / W, Y = y * 640.0 / H, far = 1.0 + 1.9 * std::min(1.0, noteLoose(X, Y) * 2);
        const double dx = far * (1.5 * noise(X / 19 + 3, Y / 19) + 1.1 * noise(X / 7 + 40, Y / 7) + 0.8 * noise(X / 3 + 90, Y / 3)), dy = far * (1.5 * noise(X / 19, Y / 19 + 60) + 1.1 * noise(X / 7, Y / 7 + 20) + 0.8 * noise(X / 3, Y / 3 + 50));
        const int sx = std::clamp(int(std::lround(x + dx * W / 640 - std::abs(dx) * 0.35)), 0, W - 1), sy = std::clamp(int(std::lround(y + dy * H / 640)), 0, H - 1); // rather away than on
        out[size_t(y) * W + x] = form.constScanLine(sy)[sx];
    }
    return out;
}
double noteLoose(double x, double y)
{
    const double u = (x - 320) / 640, v = (y - 320) / 640, along = u * 0.80 - v * 0.60;
    const double wave = 0.012 * std::sin(x * 0.055 + y * 0.021) + 0.009 * std::sin(y * 0.083 - x * 0.047 + 2);
    const auto soft = [](double a, double b, double t) { t = std::clamp((t - a) / (b - a), 0.0, 1.0); return t * t * (3 - 2 * t); };
    return std::max(soft(0.22, 0.47, along + wave), soft(0.25, 0.47, -along + wave));
}
}

CoverData buildCover(const QImage& image, Depth* depth, int count, quint32 seed, const QString& dump)
{
    CoverData out;
    QImage img = image.convertToFormat(QImage::Format_RGB888);
    if (img.isNull()) return out;
    const int longest = std::max(img.width(), img.height());
    if (longest != 640) img = img.scaled(img.width() * 640 / longest, img.height() * 640 / longest, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    const int W = img.width(), H = img.height(), N = W * H;
    const float aspect = float(W) / H;

    gStands.clear();
    const bool mark = !img.text(kMark).isEmpty(); // our own note: what is solid in it is known, nothing has to be guessed
    std::vector<float> d;
    out.realDepth = !mark && depth && depth->estimate(img, d);
    if (mark) d.assign(size_t(N), 0.5f);
    else if (!out.realDepth) roughDepth(img, d);

    { // 0 far .. 1 near, leaving out the extremes
        std::vector<float> s(d);
        std::nth_element(s.begin(), s.begin() + N / 50, s.end());
        const float lo = s[N / 50];
        std::nth_element(s.begin(), s.begin() + N - 1 - N / 50, s.end());
        const float hi = s[N - 1 - N / 50];
        const float span = hi - lo;
        for (float& v : d) v = span > 1e-6f ? std::clamp((v - lo) / span, 0.f, 1.f) : 0.5f;
    }
    { // at an edge a pixel belongs to one side or the other, never in between (no curtains)
        std::vector<float> s(d);
        for (int y = 1; y < H - 1; ++y)
            for (int x = 1; x < W - 1; ++x) {
                float lo = 1, hi = 0;
                for (int j = -1; j <= 1; ++j)
                    for (int i = -1; i <= 1; ++i) { const float v = s[size_t(y + j) * W + x + i]; lo = std::min(lo, v); hi = std::max(hi, v); }
                if (hi - lo > 0.07f) { const float v = s[size_t(y) * W + x]; d[size_t(y) * W + x] = v - lo < hi - v ? lo : hi; }
            }
    }

    // Is there a subject standing in front? (Otsu's split of the depths.)
    std::vector<uchar> fg(N, 0), tried(N, 0); // tried: for looking at
    if (mark) {
        const std::vector<uchar> solid = noteSolid(W, H);
        for (int i = 0; i < N; ++i) { fg[i] = solid[i] > 127; d[i] = 0.5f; }
        out.layered = true;
    } else {
        int hist[64] = {};
        for (float v : d) ++hist[std::min(63, int(v * 64))];
        double sum = 0;
        for (int i = 0; i < 64; ++i) sum += i * double(hist[i]);
        double wb = 0, sb = 0, best = 0;
        int cut = 32;
        for (int i = 0; i < 64; ++i) {
            wb += hist[i];
            sb += i * double(hist[i]);
            const double wf = N - wb;
            if (wb < 1 || wf < 1) continue;
            const double mb = sb / wb, mf = (sum - sb) / wf, v = wb * wf * (mb - mf) * (mb - mf);
            if (v > best) { best = v; cut = i + 1; }
        }
        const float t = cut / 64.f;
        double near = 0, far = 0;
        int nn = 0;
        for (int i = 0; i < N; ++i) { if (d[i] >= t) { near += d[i]; ++nn; } else far += d[i]; }
        const float share = float(nn) / N;
        if (nn > 0 && nn < N && share > 0.04f && share < 0.8f && near / nn - far / (N - nn) > 0.3) {
            out.layered = true;
            for (int i = 0; i < N; ++i) fg[i] = d[i] >= t;
            dropCrumbs(fg, W, H);
            out.layered = standsOut(fg, d, img, W, H);
            tried = fg;
            if (!out.layered) std::fill(fg.begin(), fg.end(), uchar(0));
        }
    }

    std::vector<float> rgb(size_t(N) * 3), plane[3];
    for (auto& p : plane) p.resize(N);
    double groundLum = 0, groundN = 0;
    for (int y = 0; y < H; ++y) {
        const uchar* row = img.constScanLine(y);
        for (int x = 0; x < W; ++x) {
            const int i = y * W + x;
            for (int k = 0; k < 3; ++k) { plane[k][i] = row[x * 3 + k] / 255.f; rgb[size_t(i) * 3 + k] = std::pow(plane[k][i], 2.2f); }
            if (!fg[i]) { groundLum += plane[0][i] * 0.3 + plane[1][i] * 0.59 + plane[2][i] * 0.11; ++groundN; }
        }
    }
    findPalette(rgb, N, out.palette);
    { std::vector<float> c; for (int i = 0; i < N; i += 7) { float lo = 9, hi = 0; for (int k = 0; k < 3; ++k) { const float v = std::sqrt(rgb[size_t(i) * 3 + size_t(k)]); lo = std::min(lo, v); hi = std::max(hi, v); } c.push_back(hi - lo); }
      if (!c.empty()) { const size_t at = c.size() * 9 / 10; std::nth_element(c.begin(), c.begin() + std::ptrdiff_t(at), c.end()); out.colourful = std::clamp((c[at] - .05f) / .22f, 0.f, 1.f); } } // the tenth of it that has the most

    // Of what lies behind only the shapes are kept (letters, lightning, outlines): what stands out from
    // the colour around it. The even ground itself becomes the black of the room.
    const bool light = groundN > 0 && groundLum / groundN > 0.5;
    std::vector<float> keep(N, 0.f);
    for (int k = 0; k < 3; ++k) {
        const std::vector<float> wide = blurred(plane[k], W, H, 30), close = blurred(plane[k], W, H, 3);
        for (int i = 0; i < N; ++i) {
            const float stands = light ? wide[i] - plane[k][i] : plane[k][i] - wide[i];
            const float line = std::abs(plane[k][i] - close[i]);
            keep[i] = std::max({keep[i], smooth(0.10f, 0.30f, stands), 0.8f * smooth(0.06f, 0.18f, line)});
        }
    }
    if (mark) for (int i = 0; i < N; ++i) keep[i] = std::min(1.f, 1.3f * std::max({rgb[size_t(i) * 3], rgb[size_t(i) * 3 + 1], rgb[size_t(i) * 3 + 2]})); // every grain of the wind, however thick it is
    const bool flat = !out.layered && !mark; // nobody stands in front: the whole cover, as it is (without its background it looked odd)
    if (flat) std::fill(fg.begin(), fg.end(), uchar(1));

    // The subject as a body: its own relief, rounded towards its edges, closed at the back.
    const std::vector<float> deep = inside(fg, W, H);
    std::vector<float> z(N), bulge(N);
    {
        float lo = 1, hi = 0, mean = 0;
        int n = 0;
        for (int i = 0; i < N; ++i) if (fg[i]) { lo = std::min(lo, d[i]); hi = std::max(hi, d[i]); mean += d[i]; ++n; }
        mean /= std::max(1, n);
        const float span = std::max(0.15f, hi - lo), body = out.layered ? 0.13f * H : 0.03f * H;
        for (int i = 0; i < N; ++i) {
            const float r = std::clamp(deep[i] / body, 0.f, 1.f);
            bulge[i] = fg[i] && !flat ? std::sqrt(1 - (1 - r) * (1 - r)) * (out.layered ? 0.30f : 0.10f) : 0.f;
            z[i] = fg[i] ? (d[i] - mean) / span * (flat ? 0.40f : 0.75f) + bulge[i] : mark ? 0.05f : -0.34f + (d[i] - 1) * 0.35f; // the wind blows where the note stands, not behind it
        }
    }
    out.aspect = aspect;
    out.mark = mark;
    { // the same body as something solid: particles run into it (sim.comp)
        std::vector<uchar> not_(N);
        std::vector<float> have(N), zf(N), zb(N);
        double sx = 0, sy = 0, sz = 0, n = 0;
        std::vector<float> xs;
        int top = H, foot = 0;
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
            const int i = y * W + x;
            not_[i] = !fg[i];
            have[i] = fg[i];
            zf[i] = z[i] + 0.02f;
            zb[i] = z[i] - 2 * bulge[i] - 0.05f;
            if (fg[i]) { sx += x; sy += y; sz += z[i] - bulge[i]; ++n; top = std::min(top, y); foot = std::max(foot, y); if (i % 7 == 0) xs.push_back(float(x)); }
        }
        const std::vector<float> away = inside(not_, W, H);
        spread(zf, have, W, H);
        spread(zb, have, W, H);
        zf = blurred(std::move(zf), W, H, 2);
        zb = blurred(std::move(zb), W, H, 2);
        n = std::max(1.0, n);
        std::sort(xs.begin(), xs.end());
        const float mx = float(sx / n), half = xs.empty() ? W / 4.f : (xs[xs.size() * 95 / 100] - xs[xs.size() / 20]) / 2;
        out.centre = QVector3D((mx / W - 0.5f) * 2 * aspect, 1 - 2 * float(sy / n) / H, float(sz / n));
        out.reach = QVector3D(half / W * 2 * aspect, 1 - 2.f * top / H, 1 - 2.f * (foot + 1) / H);
        out.body.resize(size_t(kField) * kField * 4);
        for (int y = 0; y < kField; ++y) for (int x = 0; x < kField; ++x) {
            const int i = std::min(H - 1, y * H / kField) * W + std::min(W - 1, x * W / kField);
            float* b = &out.body[(size_t(y) * kField + x) * 4];
            b[0] = std::clamp((fg[i] ? 0.5f - deep[i] : away[i] - 0.5f) / (H / 2.f), -2.f, 2.f);
            const float rim = std::min({float(x) * W / kField, float(kField - 1 - x) * W / kField}) / (H / 2.f);
            b[0] = std::max({b[0], slope(1 - float(y) / kField) - rim, 0.08f - 2.f * y / kField});
            if (flat) b[0] = 2; // a picture is nothing to run into
            b[1] = zf[i]; b[2] = zb[i]; b[3] = 0;
        }
    }
    // Which way the surface faces, for the light that goes round it.
    std::vector<float> normal(N);
    {
        std::vector<float> s(z);
        for (int i = 0; i < N; ++i) if (!fg[i]) s[i] = mark ? 0.f : -0.5f;
        s = blurred(std::move(s), W, H, 2);
        const float per = H / 2.f * (mark ? 0.24f : 1.f); // the note is nearly flat: the light does not draw its edges
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
            const float gx = (s[size_t(y) * W + std::min(W - 1, x + 1)] - s[size_t(y) * W + std::max(0, x - 1)]) * per * 0.5f;
            const float gy = (s[size_t(std::max(0, y - 1)) * W + x] - s[size_t(std::min(H - 1, y + 1)) * W + x]) * per * 0.5f;
            const QVector3D v = QVector3D(-gx, -gy, 1.2f).normalized();
            normal[size_t(y) * W + x] = std::round((v.x() * 0.5f + 0.5f) * 31) * 32 + std::round((v.y() * 0.5f + 0.5f) * 31);
        }
    }

    // More particles where the picture is bright, each one dimmer by as much: the sum stays the picture.
    std::vector<float> weight(N), cdf(N), cdfBack(N);
    std::vector<float> plainly(N); // as bright places get more of them, in the whole picture
    double total = 0, totalBack = 0, lumSum = 0, lumN = 0, lumAll = 0;
    for (int i = 0; i < N; ++i) {
        float* c = &rgb[size_t(i) * 3];
        const float lum = 0.2126f * c[0] + 0.7152f * c[1] + 0.0722f * c[2];
        const float mx = std::max({c[0], c[1], c[2]});
        lumAll += lum / N;
        plainly[i] = std::clamp(0.3f + 1.6f * std::sqrt(lum) + 0.5f * mx, 0.3f, 2.f);
        weight[i] = plainly[i] * (fg[i] ? 1.f : keep[i] < 0.08f ? 0.f : keep[i]);
        if (mark) weight[i] = lum + 1e-4f; // it thins out evenly towards its ends, instead of ending at its outline
        total += weight[i];
        cdf[i] = float(total);
        totalBack += out.layered && fg[i] ? 1 : 0;
        cdfBack[i] = float(totalBack);
        if (fg[i]) { lumSum += lum; ++lumN; }
    }
    if (total <= 0) return out;
    const float meanW = float(total / N);
    // The subject is always lit about the same, whether the cover is dark or light.
    const float exposure = (mark ? 1.55f : 1.f) * std::clamp(0.17f / std::max(float(lumSum / std::max(1.0, lumN)), 1e-4f), 0.35f, 4.5f);

    const float shown = std::clamp(0.17f / std::max(float(lumAll), 1e-4f), 0.35f, 3.f); // the whole cover
    if (out.layered && !mark) out.plain = shown / exposure;

    count = std::max(256, count / 256 * 256);
    const int nWorld = int(count * 0.36) / 256 * 256, nDust = count / 60, nBack = totalBack > 0 ? count / 14 : 0, nFront = count - nWorld - nDust - nBack;
    out.world = nWorld;
    out.front = nFront;
    out.area = 4 * aspect;
    out.homes.assign(size_t(count) * 8, 0.f);
    std::mt19937 rng(seed * 2654435761u + 12345u);
    std::uniform_real_distribution<float> uni(0.f, 1.f);
    std::vector<int> order(count); // the world's first (drawn before the subject, which stands in front of it)
    std::iota(order.begin(), order.end(), 0);
    std::shuffle(order.begin() + nWorld, order.end(), rng);
    const float part = flat ? float(nFront) / (nFront + nWorld) : 1.f; // both kinds make the picture together
    if (mark) { // The picture behind, without the subject and the letters, over the whole window: beyond the
      // cover its edge goes on, mirrored and drawn out.
        std::vector<float> have(N), back[3];
        for (int i = 0; i < N; ++i) have[i] = !fg[i] && keep[i] < 0.2f ? 1.f : 0.f;
        have = blurred(std::move(have), W, H, 2);
        for (float& v : have) v = v > 0.97f ? 1.f : 0.f; // a little away from the edges
        for (int k = 0; k < 3; ++k) {
            back[k].resize(N);
            for (int i = 0; i < N; ++i) back[k][i] = std::pow(plane[k][i], 2.2f);
            spread(back[k], have, W, H);
        }
        std::vector<float> soft[3]; // out there it also loses its shapes
        for (int c = 0; c < 3; ++c) soft[c] = blurred(blurred(back[c], W, H, 36), W, H, 24);
        double lum = 0;
        for (int i = 0; i < N; ++i) lum += 0.2126 * back[0][i] + 0.7152 * back[1][i] + 0.0722 * back[2][i];
        constexpr float kBack = 1.7f, wide = 3.7f, tall = 2.15f; // how far behind, half its size
        const float k = (kCameraDistance + kBack) / kCameraDistance;
        const float each = 4 * wide * tall / (k * k) / out.area * float(nFront) / std::max(1, nWorld)
                         * std::clamp(0.022f / std::max(float(lum / N), 1e-4f), 0.12f, 1.4f);
        auto fold = [](float u) { // beyond the edge: back again, four times as slowly
            if (u < 0) return std::min(0.999f, -u * 0.25f);
            if (u > 1) return std::max(0.f, 1 - (u - 1) * 0.25f);
            return u;
        };
        for (int i = 0; i < nWorld; ++i) {
            // Evenly spread (not by chance, which leaves holes), in no order.
            const double at = double(i) + 0.5;
            const float x = float(std::fmod(at * 0.7548776662466927, 1.0) * 2 - 1) * wide + (uni(rng) - 0.5f) * 0.007f, y = float(std::fmod(at * 0.5698402909980532, 1.0) * 2 - 1) * tall + (uni(rng) - 0.5f) * 0.007f;
            const float u0 = x / k / (2 * aspect) + 0.5f, v0 = 0.5f - y / k / 2, u = fold(u0), v = fold(v0);
            const float out_ = smooth(-0.12f, 0.35f, std::max({-u0, u0 - 1, -v0, v0 - 1}));
            const int p = std::min(H - 1, int(v * H)) * W + std::min(W - 1, int(u * W));
            float* h = &out.homes[size_t(i) * 8];
            h[0] = x; h[1] = y; h[2] = -kBack + (uni(rng) - 0.5f) * 0.02f; // flat: any relief shows as scratches where it jumps
            h[3] = 1;
            for (int c = 0; c < 3; ++c) h[4 + c] = (back[c][p] + (soft[c][p] - back[c][p]) * out_) * each;
            h[7] = 5 * 1024;
        }
    }

    if (!mark) { // the rest of the cover: what lies around the subject, and a little of what may lie behind its edge
        std::vector<float> have(N), back[3], cdfRest(N), rest(N);
        for (int i = 0; i < N; ++i) have[i] = !fg[i];
        for (int k = 0; k < 3; ++k) {
            back[k].resize(N);
            for (int i = 0; i < N; ++i) back[k][i] = rgb[size_t(i) * 3 + k];
            if (out.layered) spread(back[k], have, W, H);
        }
        double sum = 0;
        for (int i = 0; i < N; ++i) { // the shapes behind the subject (code 1) give some of it already
            rest[i] = flat ? 1.f : fg[i] ? (deep[i] < 0.05f * H ? 0.8f : 0.f) : 1 - std::min(1.f, std::min(exposure, 1.f) * 0.55f * (keep[i] < 0.08f ? 0.f : keep[i]) / shown);
            sum += plainly[i] * rest[i];
            cdfRest[i] = float(sum);
        }
        const float each = float(sum / N) * shown * float(nFront) / std::max(1, nWorld) * (flat ? 1 - part : 1.f);
        for (int i = 0; i < nWorld && sum > 0; ++i) {
            const float r = float(std::fmod((i + 0.5) * 0.6180339887498949, 1.0) * sum); // evenly, and in no order
            const int p = int(std::min<size_t>(N - 1, std::lower_bound(cdfRest.begin(), cdfRest.end(), r) - cdfRest.begin()));
            const float u = (p % W + uni(rng)) / W, v = (p / W + uni(rng)) / H, in = std::clamp(std::min({u, 1 - u, v, 1 - v}) / 0.012f, 0.f, 1.f);
            const float zAt = flat ? z[p] - uni(rng) * 0.02f : -0.34f + (std::min(d[p], 0.8f) - 1) * 0.35f - 0.03f * uni(rng), k = (kCameraDistance - zAt) / kCameraDistance;
            float* h = &out.homes[size_t(i) * 8];
            h[0] = (u - 0.5f) * 2 * aspect * k; h[1] = (0.5f - v) * 2 * k; h[2] = zAt;
            h[3] = 1.25f;
            for (int c = 0; c < 3; ++c) h[4 + c] = back[c][p] / plainly[p] * each * (in * in * (3 - 2 * in));
            h[7] = 5 * 1024;
        }
    }

    auto place = [&](int slot, int pixel, float zAt, const float* c, float gain, int code, float way) {
        const int x = pixel % W, y = pixel / W;
        const float u = (x + uni(rng)) / W, v = (y + uni(rng)) / H;
        // Where the picture cuts the subject off, it frays instead of ending in a line.
        const float edge = std::min({u, 1 - u, v, 1 - v});
        const float in = std::clamp(edge / (code == 1 ? 0.012f : 0.10f), 0.f, 1.f), side = std::clamp(std::min({u, 1 - u, v}) / 0.10f, 0.f, 1.f), loose = code == 1 ? 0.f : (1 - side) * (1 - side) * 0.35f;
        gain *= in * in * (3 - 2 * in) * 0.95f + 0.05f;
        const float k = (kCameraDistance - zAt) / kCameraDistance; // so that from the front it is the flat cover
        float* h = &out.homes[size_t(slot) * 8];
        h[0] = (u - 0.5f) * 2 * aspect * k + (uni(rng) - 0.5f) * 0.4f * loose;
        h[1] = (0.5f - v) * 2 * k + (uni(rng) - 0.5f) * 0.4f * loose;
        h[2] = zAt + (uni(rng) - 0.5f) * 0.6f * loose;
        h[3] = (mark && noteLoose(x * 640.0 / W, y * 640.0 / H) > 0.25) || side < 0.75f || std::min(u, 1 - u) * 2 * aspect < slope(1 - v) ? 0.5f : in < 0.75f ? 0.25f : 0.f; // frayed: hides nothing (mask.vert); at the foot only in front of the background
        h[4] = c[0] * gain; h[5] = c[1] * gain; h[6] = c[2] * gain;
        h[7] = float(code * 1024) + way;
    };
    int n = nWorld;
    for (int i = 0; i < nFront; ++i, ++n) {
        const float r = (i + uni(rng)) / nFront * float(total);
        const int pixel = int(std::min<size_t>(N - 1, std::lower_bound(cdf.begin(), cdf.end(), r) - cdf.begin()));
        const float* c = &rgb[size_t(pixel) * 3];
        const float gain = meanW / weight[pixel] * exposure;
        if (flat) place(order[n], pixel, z[pixel] - uni(rng) * 0.02f, c, gain * part, 1, 16 * 32 + 16);
        else if (fg[pixel]) place(order[n], pixel, z[pixel] + (out.layered ? 0.f : uni(rng) * -0.12f), c, gain, deep[pixel] < 4 && !mark ? 4 : 2, normal[pixel]);
        else place(order[n], pixel, z[pixel] - 0.14f * uni(rng), c, mark ? gain : meanW / weight[pixel] * std::min(exposure, 1.f) * keep[pixel] * 0.55f, 1, 16 * 32 + 16); // with a thickness
    }
    for (int i = 0; i < nBack; ++i, ++n) {
        const float r = (i + uni(rng)) / nBack * float(totalBack);
        const int pixel = int(std::min<size_t>(N - 1, std::lower_bound(cdfBack.begin(), cdfBack.end(), r) - cdfBack.begin()));
        const float share = float(totalBack) / N * float(nFront) / nBack;
        place(order[n], pixel, z[pixel] - bulge[pixel] * 2.f, &rgb[size_t(pixel) * 3], 0.3f * share * exposure, 3, normal[pixel]);
    }
    for (; n < count; ++n) { // a few motes in the air, in the cover's colours
        float* h = &out.homes[size_t(order[n]) * 8];
        h[0] = (uni(rng) - 0.5f) * 7.f;
        h[1] = (uni(rng) - 0.5f) * 3.6f;
        h[2] = -2.6f + uni(rng) * 4.4f;
        h[3] = 2;
        const QVector3D c = out.palette[int(uni(rng) * 2.99f)] * (0.04f + 0.3f * uni(rng) * uni(rng));
        for (int k = 0; k < 3; ++k) h[4 + k] = c[k];
    }

    if (!dump.isEmpty()) {
        QDir().mkpath(dump);
        savePlane(d, W, H, dump + "/depth.png");
        std::vector<float> m(N);
        for (int i = 0; i < N; ++i) m[i] = fg[i] ? 1.f : 0.f;
        savePlane(m, W, H, dump + "/subject.png");
        for (int i = 0; i < N; ++i) m[i] = tried[i] ? 1.f : 0.f;
        savePlane(m, W, H, dump + "/tried.png");
        savePlane(keep, W, H, dump + "/shapes.png");
        img.save(dump + "/cover.png");
    }
    out.note = QStringLiteral("%1x%2, %3, %4").arg(W).arg(H).arg(out.realDepth ? "model depth" : "rough depth").arg(out.layered ? "subject found" : "no clear subject") + (gStands.isEmpty() ? QString() : QStringLiteral(" (") + gStands + ')');
    return out;
}

// What is shown before any song: the program's own mark (icon/), a solid note made of grains that comes apart at two ends.
QImage placeholderCover()
{
    const int N = 640;
    QImage img(N, N, QImage::Format_RGB888);
    img.fill(Qt::black);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    std::mt19937 rng(11);
    std::uniform_real_distribution<double> uni(0, 1);
    std::normal_distribution<double> bell(0, 1);
    const auto grain = [&](double x, double y, double r, int v) { p.setBrush(QColor(v, v, std::min(255, v + 5))); p.drawEllipse(QPointF(x, y), r, r); };
    // The solid part: even, with grains on it. all: its pixels; ends: those where it comes apart, upTo: how much of that so far.
    std::vector<int> all, ends;
    std::vector<double> upTo;
    double sum = 0;
    QImage whole(N, N, QImage::Format_ARGB32_Premultiplied);
    whole.fill(Qt::transparent);
    const std::vector<uchar> solid = noteSolid(N, N);
    for (int y = 0; y < N; ++y) for (int x = 0; x < N; ++x) { const int v = solid[size_t(y) * N + x]; reinterpret_cast<QRgb*>(whole.scanLine(y))[x] = qRgba(214 * v / 255, 214 * v / 255, 220 * v / 255, v); }
    for (int y = 0; y < N; ++y) {
        QRgb* row = reinterpret_cast<QRgb*>(whole.scanLine(y));
        for (int x = 0; x < N; ++x) if (qAlpha(row[x])) {
            const double loose = noteLoose(x, y), k = 1 - loose;
            if (qAlpha(row[x]) > 127) { all.push_back(y * N + x); if (loose > 0) { ends.push_back(y * N + x); upTo.push_back(sum += loose); } }
            row[x] = qRgba(int(qRed(row[x]) * k), int(qGreen(row[x]) * k), int(qBlue(row[x]) * k), int(qAlpha(row[x]) * k));
        }
    }
    p.drawImage(0, 0, whole);
    for (int k = 0; k < 16000; ++k) { const int i = all[size_t(uni(rng) * (all.size() - 1))]; const double x = i % N + uni(rng), y = i / N + uni(rng); if (uni(rng) > noteLoose(x, y)) grain(x, y, 0.6 + 1.1 * uni(rng) * uni(rng), int(165 + 90 * uni(rng))); }
    // The wind: grains leave the two ends, thick at first, along the same bending streams; far out they are single ones.
    for (int k = 0; k < 42000; ++k) {
        const int i = ends[std::min<size_t>(ends.size() - 1, std::lower_bound(upTo.begin(), upTo.end(), uni(rng) * sum) - upTo.begin())];
        double x = i % N + uni(rng), y = i / N + uni(rng);
        const double loose = noteLoose(x, y);
        // Upper right: the wind takes them along, they whirl, sink and thin out. Lower left, where the wind presses on: they only come loose
        // and drop, the more slowly blown aside the lighter they are.
        const bool blown = (x - 320) * 0.80 - (y - 320) * 0.60 > 0;
        const double far = blown ? std::pow(uni(rng), 2.0) * (40 + 330 * loose) : std::pow(uni(rng), 1.7) * (24 + 150 * loose), own = bell(rng) * (blown ? 0.30 : 0.42);
        for (int step = 0; step < 24; ++step) {
            const double way = far * step / 24, bend = 0.42 * std::sin(x * 0.021 + y * 0.013 + 1.3) + 0.34 * std::sin(y * 0.047 - x * 0.031) + own;
            const double at = blown ? -0.66 + way * 0.0062 + bend : 2.62 - way * 0.0052 + bend; // 0: to the right, pi / 2: down
            x += far / 24 * std::cos(at);
            y += far / 24 * std::sin(at);
        }
        x += bell(rng) * (0.6 + far * 0.05);
        y += bell(rng) * (0.6 + far * 0.05);
        const double room = std::min({x, y, N - x, N - y}) - 8; // it must not show where the picture ends
        if (room < 0 || uni(rng) * 85 > room) continue;
        const double thin = std::min(1.0, far / 260);
        grain(x, y, (0.42 + 1.0 * std::pow(uni(rng), 5)) * (1 - 0.25 * thin), int((120 + 135 * uni(rng)) * (1 - 0.35 * thin)));
    }
    p.end();
    img.setText(kMark, QStringLiteral("1"));
    return img;
}
