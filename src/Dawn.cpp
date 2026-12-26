#include "Dawn.h"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <random>

namespace {
struct P2 { float x, y; };
P2 along(const std::vector<P2>& way, float t) // a smooth line through the points
{
    const int n = int(way.size()); const float x = std::clamp(t, 0.f, 1.f) * float(n - 1); const int i = std::min(n - 2, int(x)); const float f = x - float(i);
    auto g = [&](int j) { return way[size_t(std::clamp(j, 0, n - 1))]; };
    auto c = [f](float a, float b, float c1, float d) { return b + .5f * f * (c1 - a + f * (2 * a - 5 * b + 4 * c1 - d + f * (3 * (b - c1) + d - a))); };
    const P2 a = g(i - 1), b = g(i), d = g(i + 1), e = g(i + 2);
    return {c(a.x, b.x, d.x, e.x), c(a.y, b.y, d.y, e.y)};
}
float mix1(float a, float b, float t) { return a + (b - a) * t; }
float smooth(float a, float b, float x) { x = std::clamp((x - a) / (b - a), 0.f, 1.f); return x * x * (3 - 2 * x); }
}

// The white wing's outline as the recording shows it (x to the right, y down, 577 to a figure's height); the dark one is its mirror image.
void Dawn::make()
{
    plume_.clear();
    const std::vector<P2> bone = {{632, 254}, {598, 243}, {578, 224}, {573, 187}, {580, 150}, {602, 124}, {605, 104}, {575, 96}, {527, 94}, {501, 104}, {436, 122}, {362, 150}, {297, 176}, {242, 201}, {191, 238}};
    const std::vector<P2> hem = {{640, 326}, {621, 331}, {589, 322}, {566, 315}, {547, 331}, {529, 342}, {503, 351}, {487, 345}, {482, 317}, {450, 317}, {431, 324}, {426, 308}, {404, 317}, {371, 326}, {343, 333}, {320, 335}, {306, 327}, {290, 326}, {279, 318}, {242, 335}, {205, 354}, {158, 373}, {117, 396}, {93, 384}, {54, 377}};
    std::mt19937 rng(11);
    std::uniform_real_distribution<float> uni(0.f, 1.f);
    auto put = [&](P2 a, P2 b, float z, float dz, float wide, float t, float bend, float row, float part) {
        for (int dark = 0; dark < 2; ++dark) {
            auto x = [&](float v) { return ((dark ? 1434.f - v : v) - 710.f) / 577.f; }; auto y = [](float v) { return -(v - 453.f) / 577.f; };
            const float d[3] = {x(b.x) - x(a.x), y(b.y) - y(a.y), dz}, l = std::max(1e-4f, std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]));
            plume_.push_back({{x(a.x), y(a.y), z - .10f, float(dark)}, {d[0] / l, d[1] / l, d[2] / l, l}, {part, 0, 0, wide / 577.f}, {uni(rng), t, dark ? -bend : bend, row}});
        }
    };
    const int longOnes = 74;
    for (int i = 0; i < longOnes; ++i) { // the long feathers, the innermost first; the last ones stand apart
        const float t = (float(i) + .5f) / float(longOnes), k = std::pow(t, .96f) * .955f;
        P2 a = along(bone, .10f + .90f * k), b = along(hem, k);
        b.x += 5.f * (uni(rng) - .5f); b.y += 6.f * (uni(rng) - .5f);
        put(a, b, .0008f * float(i), -.02f, 7.5f + 4.f * smooth(.6f, 1.f, t), t, .04f + .06f * t, 0, 1);
    }
    const P2 last[4][2] = {{{246, 200}, {117, 396}}, {{222, 215}, {100, 389}}, {{204, 228}, {80, 383}}, {{190, 239}, {54, 377}}};
    for (int i = 0; i < 4; ++i) put(last[i][0], last[i][1], .061f + .001f * float(i), -.02f, 10.f, .97f + .01f * float(i), .09f, 0, 1);
    const float part[6] = {.84f, .70f, .57f, .45f, .33f, .22f}, wide[6] = {8, 7.5f, 7, 6.5f, 6, 5.5f};
    for (int row = 0; row < 6; ++row) for (int i = 0, n = 84; i < n; ++i) { // over them shorter and shorter ones: soft, none stands out
        const float t = (float(i) + .5f + .8f * (uni(rng) - .5f)) / float(n);
        const P2 a = along(bone, .03f + .95f * t), e = along(hem, std::pow(t, .97f)); const float f = part[row] * (.80f + .40f * uni(rng)) * (1 - .30f * smooth(.55f, 1.f, t));
        put(a, {a.x + (e.x - a.x) * f, a.y + (e.y - a.y) * f}, .062f + .006f * float(row) + .003f * uni(rng), -.010f, wide[row] * (.8f + .4f * uni(rng)), t, .05f, float(row) + 1, f);
    }
    for (int row = 0; row < 3; ++row) for (int i = 0; i < 170; ++i) { // the down along its front edge, in rows
        const float t = (float(i) + uni(rng)) / 170.f; const P2 a = along(bone, t * .98f), b = along(bone, std::min(1.f, t * .98f + .02f)), e = along(hem, t);
        const float hx = b.x - a.x, hy = b.y - a.y, hl = std::max(1.f, std::hypot(hx, hy)), ex = e.x - a.x, ey = e.y - a.y, el = std::max(1.f, std::hypot(ex, ey)), l = (15.f + 10.f * uni(rng)) * (1 + .5f * smooth(.2f, .5f, t)), s = mix1(.55f, 1.05f, smooth(.42f, .60f, t)) * (1 - .6f * smooth(.24f, .36f, t) * (1 - smooth(.38f, .50f, t))) + .22f * uni(rng), in1 = 9.f * float(2 - row) * (1 - .5f * t);
        const P2 q{a.x + ex / el * in1 - 2.f * (uni(rng) - .5f), a.y + ey / el * in1 - 2.f * (uni(rng) - .5f)};
        put(q, {q.x + (hx / hl * s + ex / el * (1 - s * .6f)) * l, q.y + (hy / hl * s + ey / el * (1 - s * .6f)) * l}, .104f + .004f * float(row) + .002f * uni(rng), 0.f, 3.4f + 1.8f * uni(rng), t, .06f, 7.f + float(row), .1f);
    }
}

// Read off the online camera that stands still (t0tpH631JwQ): shares of its picture.
Dawn::Now Dawn::at(double t)
{
    static const double ring[][4] = {{-60, .515, .628, 1.11}, {-36, .515, .628, 1.11}, {-34, .516, .630, 1.075}, {-32, .517, .640, 1.035}, {-27, .520, .646, .985}, {-20, .522, .649, .95}, {-8, .524, .672, .935}, {-2.5, .522, .700, .90}, {-1.4, .550, .675, .84}, {-.8, .562, .656, .72}, {-.4, .543, .636, .61}, {0, .5375, .592, .451},
        {.3, .529, .580, .36}, {.6, .527, .572, .29}, {.9, .530, .553, .240}, {1.2, .503, .562, .215}, {1.5, .479, .573, .165}, {1.8, .468, .565, .126}, {2.0, .4906, .562, .0925}, {2.2, .5016, .553, .0655}, {2.4, .5164, .588, .0395}, {2.6, .5247, .625, .0245}, {2.9, .5236, .621, .0183}, {3.2, .5219, .598, .0150}, {3.4, .5211, .6045, .0139}, {3.9, .5150, .603, .0112}};
    static const double one[][4] = {{-60, .51, .536, .505}, {-33, .51, .536, .50}, {-20, .51, .538, .463}, {-8, .51, .557, .406}, {-2.5, .51, .560, .380}, {-1.4, .5125, .5525, .355}, {-.8, .5125, .553, .294}, {-.4, .511, .5535, .247}, {0, .510, .557, .198}, {.3, .5105, .557, .166}, {.6, .514, .560, .130}};
    auto curve = [](double y0, double y1, double y2, double y3, double x0, double x1, double x2, double x3, double t) {
        const double h = x2 - x1, x = std::clamp((t - x1) / h, 0.0, 1.0), d = (y2 - y1) / h, a = x1 > x0 ? (y1 - y0) / (x1 - x0) : d, b = x3 > x2 ? (y3 - y2) / (x3 - x2) : d, m1 = a * d <= 0 ? 0 : 2 * a * d / (a + d) * h, m2 = b * d <= 0 ? 0 : 2 * b * d / (b + d) * h;
        return y1 + x * (m1 + x * (3 * (y2 - y1) - 2 * m1 - m2 + x * (2 * (y1 - y2) + m1 + m2)));
    };
    auto read = [&](const double (*k)[4], int n, int m, bool log) {
        int i = 0; while (i + 2 < n && k[i + 1][0] <= t) ++i;
        auto g = [&](int j) { const double v = k[std::clamp(j, 0, n - 1)][m]; return log ? std::log(v) : v; }; auto s = [&](int j) { return k[std::clamp(j, 0, n - 1)][0]; };
        const double v = curve(g(i - 1), g(i), g(i + 1), g(i + 2), s(i - 1), s(i), s(i + 1), s(i + 2), t); return log ? std::exp(v) : v;
    };
    auto step = [](double a, double b, double x) { x = std::clamp((x - a) / (b - a), 0.0, 1.0); return x * x * (3 - 2 * x); };
    const int nr = int(std::size(ring)), no = int(std::size(one));
    Now n{};
    const double x = read(ring, nr, 1, false), y = read(ring, nr, 2, false), w = read(ring, nr, 3, true);
    n.ring = {t, x, y * .5625, w, 0};
    // They come out of the dark by themselves: slowly, the white wing first (it is the brightest), while we drift the last little way towards them.
    const double come = step(-58.36, -55.4, t), near = 1 - .045 * (1 - step(-58.36, -51.5, t));
    n.couple = {.495, .5325 * .5625, .485 * .5625 * near, come * (.35 + .65 * come) * (t < -37.05 ? 1.0 : 0.0)};
    if (t < .6) n.light = {read(one, no, 1, false), read(one, no, 2, false) * .5625, read(one, no, 3, true) * .5625 * 1.03, t < -37.05 ? 0.0 : 1.0};
    else n.light = {x - .045 * w, (y - .042 * w) * .5625, .4635 * w * .5625, 1 - step(2.7, 3.1, t)};
    n.open = step(-38.2, -36.3, t); n.curl = 1 - step(-36.5, -27.0, t);
    return n;
}
