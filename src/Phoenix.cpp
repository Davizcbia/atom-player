#include "Phoenix.h"
#include "Probe.h"
#include "Body.h"
#include <thread>
#include <QFile>
#include <QTextStream>
#include <QtEndian>
#include <qfloat16.h>
#include <cstring>
#include <algorithm>
#include <array>
#include <cmath>
#include <random>

namespace {
constexpr double kFrom = -70, kTo = 330, kRate = 60; // the table of the flight
constexpr double kFocal = 0.8;                       // the picture's width is 1 at this distance
constexpr double kD2R = 0.017453292519943295;
constexpr int kTexels = 12;                          // of the table, for every moment (ph_pose.glsl)
constexpr int kFeathers = 1342, kRibbons = 140 + 24 + 900; // the lines of light of the beginning: her wings, what flies round the two (dw_strand.vert)
// How each sculpture stands in the picture its rows (K) give: how large, moved (shares of its height), turned, tipped; its look; its lights.
struct Stand { float size, dx, dy, turn, tip, specks, soft, frays, fine, dense, cool, warm, rim, rimWarm, dim, drawn, green, covers, fire, under; };
constexpr Stand kStand[Sculpt::Many] = {
    {1.f, 0, 0, 0, 0, 0, .0095f, .150f, 9, .80f, 1.60f, 2.0f, 1.7f, 1.5f, .8f, .80f, 0.f, .86f, .45f}, {1.f, 0, 0, 0, 0, .10f, .0095f, .130f, 11, .70f, .92f, .92f, 1.8f, .8f, .6f, .7f, .15f, .74f, .35f}, {1.f, 0, 0, 0, 0, 0, .0080f, .085f, 9, 1.5f, 1.70f, 1.80f, .80f, .5f, .8f, 1.f, .65f, .92f, .5f},
    {1.f, 0, 0, .0f, 0, .0f, .0080f, .075f, 9, 1.3f, 1.80f, 1.55f, 1.0f, 1.0f, 1.4f, 1.f, .40f, .92f, .80f}, {1.f, 0, 0, 0, 0, .1f, .0080f, .125f, 11, .75f, .66f, .80f, 2.1f, 1.0f, .7f, 1.f, .0f, .70f}, {1.f, 0, 0, 0, 0, .2f, .0100f, .090f, 10, 1.0f, .92f, 1.95f, .9f, .6f, .6f, 1.f, .45f, .96f, 0.f, 1.f},
    {.276f, -.7185f, -.673f, 0, 0, 0, .0120f, .110f, 9, 1.1f, .8f, .5f, .5f, 0, .8f, .8f, 0.f, .97f}, // these two stand where the larger one's own lengths say, and nearer
    {.1165f, .0614f, .0997f, 0, 0, 0, .0130f, .060f, 9, 1.6f, .85f, .55f, 1.3f, .5f, 1.2f, 1.f, .9f, .88f}};
// The measured ones: specks, how much they drift, grain close by, breath round them | the lamps, what is thin shines (cool, warm) | how blue its light is, -, how much of the sky a dark place covers, specks white
// From the fixed-camera centre marks, in sculpture heights. Perspective is
// evaluated on the signed distance, including after the origin passes us.
struct Passage {
    double scale, crossing, vx, vy, dx, dy;
    void centre(double t, float* p) const {
        const double z = kFocal*(crossing-t)/(.405*scale);
        p[0]=float(dx/.5625 + (.472+(vx-.5)*.72-.5)*z/kFocal);
        p[1]=float(-dy - (.374+(vy-.5)*.405-.28125)*z/kFocal);
        p[2]=float(z); p[3]=1.f;
    }
};
constexpr Passage path3D[] = {
    {2.40233,161.56041,.568191,.641145,-.246310,-.124143},
    {2.76937,175.91011,.485960,.609443, .405471, .104255},
    {2.86951,189.01456,.472397,.629782,-.137881,-.086981},
    {2.206,  201.42,   .451,   .674,    .304,   -.222},
    {2.70759,215.04461,.552543,.637267,-.255288,-.048225},
    {1.74861,228.41436,.517790,.674757,-.006657,-.365120}
};
// Where we really fly past the real clouds, against the line they were measured from: aside (x, y down, in its lengths) and how much later. The one who filmed turned his camera up after the two and the
// angel; ours looks straight ahead, so she passes a little lower. The two pass overhead: their feet stay in the picture to the end, as there.
constexpr double kAside[6][3] = {{0, 0, 0}, {0, 0, 0}, {0, .07, 0}, {0, 0, 0}, {0, 0, 0}, {-.009, -.015, .12}};
Passage flown(int which) { Passage p = path3D[which]; p.dx += kAside[which][0]; p.dy += kAside[which][1]; p.crossing += kAside[which][2]; return p; }
constexpr float kScan[6][12] = {{1.f, .0045f, 1, 1.9f, 1.75f, 1.35f, .55f, .35f, .55f, 1, .92f, 0}, {.0f, .0035f, 1, 1.0f, 1.20f, 1.10f, .45f, .35f, .5f, 1, .84f, 1}, {.8f, .0022f, .5f, 1.4f, 1.60f, 1.30f, .25f, .20f, 0, 1, .95f, 1},
    {.0f, .0022f, .5f, 1.1f, 1.18f, 1.10f, .30f, .30f, .1f, 1, .96f, 1}, {.35f, .0040f, .8f, 1.6f, 1.75f, 1.45f, .60f, .45f, .7f, 1, .80f, 1}, {.5f, .0025f, .5f, 1.1f, 1.20f, 1.10f, .25f, .25f, 0, 1, .93f, 1}};
// The real clouds: the cool light, the warm one, all of it, how much it glows round about
constexpr float kVolume[6][4] = {{1.88f, 1.06f, 1.1f, 1.45f}, {1.50f, .92f, 1.15f, 1.20f}, {2.30f, 1.10f, 1.15f, .85f}, {2.05f, 1.12f, 1.12f, 1.25f}, {2.02f, 1.08f, 1.1f, 1.35f}, {1.85f, .86f, 1.1f, 1.35f}};
// The angel was measured from close by: how many of the sculpture's own lengths one of the path's is, where the path's middle lies in it. The light on her and on the two was measured at two seconds and
// wanders between them (late: it was made with the second one's). Where their parts stand in space is in their .dep files (2026-12-31): we fly past them, no picture of them is ever bent, stopped or enlarged.
struct Near { int which; double grow, dx, dy, from, to; bool late; };
constexpr Near kNear[] = {{Sculpt::Angel, 1.19789, -0.09933, 0.16977, 183.0, 187.4, true}, {Sculpt::Pair, 1, 0, 0, 225.5, 227.2, false}};
constexpr float kDeep[6] = {1.55f, 1.18f, 1.50f, 1.60f, 1.40f, 1.55f}; // how dark their shadows are
// After the last second they were measured at, how the turning ones slide out of the picture, read off the two cameras online: which, second, how much larger, where a place on it is (shares of the fixed camera's width)
constexpr double kGone[][5] = {
    {0, 160.5, 1, -0.016, 0.091}, {0, 160.8, 1.25, -0.135, 0.045}, {0, 161.1, 1.45, -0.258, 0.007}, {0, 161.4, 1.68, -0.434, -0.036}, {0, 161.75, 1.97, -0.686, -0.088}, {0, 162.15, 2.35, -1.024, -0.154},
    {4, 213.4, 1, 0.099, 0.327}, {4, 213.65, 1.21, 0.032, 0.321}, {4, 213.9, 1.53, -0.076, 0.317}, {4, 214.15, 2.05, -0.348, 0.317}, {4, 214.35, 2.53, -0.646, 0.318}, {4, 214.6, 3.14, -1.082, 0.328},
    {1, 174.6, 1, .62, .30}, {1, 174.85, 1.35, .70, .27}, {1, 175.1, 1.9, .81, .23}, {1, 175.35, 2.9, .97, .17}, {1, 175.75, 5.0, 1.35, .05},
    {3, 201, 1, .7625, .3375}, {3, 201.25, 1.12, .855, .335}, {3, 201.5, 1.30, .985, .33}, {3, 201.75, 1.55, 1.17, .325}, {3, 201.95, 1.85, 1.38, .32},
    {5, 228.2, 1, .883, .488}, {5, 228.35, 1.35, .96, .30}, {5, 228.5, 1.9, 1.06, .07}, {5, 228.7, 2.9, 1.24, -.32}, {5, 228.85, 4.0, 1.42, -.70}};
constexpr double kNearer[] = {2.4, 1.93}; // walker, sitter
using Quat = std::array<double, 4>; // x y z w
Quat times(const Quat& a, const Quat& b)
{
    return {a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1], a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0],
            a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3], a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2]};
}
Quat about(int axis, double degrees) { Quat q{0, 0, 0, std::cos(degrees * kD2R / 2)}; q[size_t(axis)] = std::sin(degrees * kD2R / 2); return q; }
double dot(const Quat& a, const Quat& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3]; }
void unit(Quat& q) { const double l = std::sqrt(dot(q, q)); for (double& x : q) x /= l; }
double wander(double x) { auto h = [](double n) { const double s = std::sin(n * 127.1 + 11.7) * 43758.5453; return 2 * (s - std::floor(s)) - 1; }; const double i = std::floor(x), f = x - i, w = f * f * f * (f * (f * 6 - 15) + 10); return h(i) + (h(i + 1) - h(i)) * w; } // slow chance, -1 .. 1
double sstep(double a, double b, double x) { x = std::clamp((x - a) / (b - a), 0.0, 1.0); return x * x * (3 - 2 * x); }
QShader shader(const char* name)
{
    QFile f(QStringLiteral(":/shaders/%1.qsb").arg(QLatin1String(name)));
    return f.open(QIODevice::ReadOnly) ? QShader::fromSerialized(f.readAll()) : QShader();
}
float* put4(float* to, double a, double b, double c, double d) { to[0] = float(a); to[1] = float(b); to[2] = float(c); to[3] = float(d); return to + 4; }
// A smooth curve through points that are not evenly spaced: slopes from the neighbours, none at a turning point.
double curve(double t0, double a, double t1, double b, double t2, double c, double t3, double d, double t)
{
    auto slope = [](double h0, double s0, double h1, double s1) { return s0 * s1 <= 0 ? 0.0 : (h0 + h1) * 3 / ((2 * h1 + h0) / s0 + (h1 + 2 * h0) / s1); };
    const double h = t2 - t1, s = (c - b) / h, m1 = t1 > t0 ? slope(t1 - t0, (b - a) / (t1 - t0), h, s) : 0, m2 = t3 > t2 ? slope(h, s, t3 - t2, (d - c) / (t3 - t2)) : 0;
    const double x = (t - t1) / h, x2 = x * x, x3 = x2 * x;
    return (2 * x3 - 3 * x2 + 1) * b + (x3 - 2 * x2 + x) * h * m1 + (-2 * x3 + 3 * x2) * c + (x3 - x2) * h * m2;
}
}

bool Phoenix::load(const QString& folder)
{
    folder_ = folder + QLatin1Char('/');
    discs.load(folder_); // without them there are none
    for (int k = 0; k < 2; ++k) song_[k].read(folder_ + QStringLiteral("song%1.bin").arg(k + 1)); // without it the player's word is taken
    QFile f(folder_ + QStringLiteral("flight.txt"));
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) { error = QStringLiteral("no ") + f.fileName(); return false; }
    QByteArray all = f.readAll(); // and the seconds read off again later (what is there already stays as it is: older programs read it too)
    for (const char* name : {"flight2.txt", "flight3.txt"}) if (QFile more(folder_ + QLatin1String(name)); more.open(QIODevice::ReadOnly | QIODevice::Text)) all += '\n' + more.readAll();
    rows_.clear(); down_.clear(); wings_.clear(); each_.clear(); swept_.clear(); legs_.clear(); heads_.clear(); look_.clear(); air_.clear(); statue_.clear(); embers_.rows.clear();
    QTextStream in(&all, QIODevice::ReadOnly);
    while (!in.atEnd()) {
        const QStringList v = in.readLine().simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
        if (v.isEmpty() || v[0].startsWith(QLatin1Char('#'))) continue;
        if (v[0] == QLatin1String("-") && v.size() >= 4) { // "- W 214 218.6": what was read before goes
            const double from = v[2].toDouble(), to = v[3].toDouble();
            auto drop = [&](auto& k, auto when) { k.erase(std::remove_if(k.begin(), k.end(), [&](const auto& r) { return when(r) >= from && when(r) <= to; }), k.end()); };
            if (v[1] == QLatin1String("P")) drop(rows_, [](const Row& r) { return r.t; });
            else if (v[1] == QLatin1String("W")) drop(wings_, [](const auto& r) { return r[0]; });
            else if (v[1] == QLatin1String("V")) drop(each_, [](const auto& r) { return r[0]; });
            else if (v[1] == QLatin1String("A")) drop(air_, [](const auto& r) { return r[0]; });
            else if (v[1] == QLatin1String("D")) drop(down_, [](double t) { return t; });
            else if (v[1] == QLatin1String("E")) drop(embers_.rows, [](const Embers::Row& r) { return r.t; });
        }
        else if (v[0] == QLatin1String("P") && v.size() >= 15) { Row r{}; r.t = v[1].toDouble(); for (int i = 0; i < 13; ++i) r.v[i] = v[i + 2].toDouble(); rows_.push_back(r); }
        else if (v[0] == QLatin1String("H") && v.size() >= 9) { std::array<double, 8> k{}; for (int i = 0; i < 8; ++i) k[size_t(i)] = v[i + 1].toDouble(); heads_.push_back(k); }
        else if (v[0] == QLatin1String("J") && v.size() >= 13) { std::array<double, 12> k{}; for (int i = 0; i < 12; ++i) k[size_t(i)] = v[i + 1].toDouble(); legs_.push_back(k); }
        else if (v[0] == QLatin1String("Y") && v.size() >= 4) swept_.push_back({v[1].toDouble(), v[2].toDouble(), v[3].toDouble(), 0, 0, 0});
        else if (v[0] == QLatin1String("D")) { for (int i = 1; i < v.size(); ++i) down_.push_back(v[i].toDouble()); }
        else if (v[0] == QLatin1String("W") && v.size() >= 7) { std::array<double, 6> k{}; for (int i = 0; i < 6; ++i) k[size_t(i)] = v[i + 1].toDouble(); wings_.push_back(k); }
        else if (v[0] == QLatin1String("V") && v.size() >= 6) { std::array<double, 6> k{}; for (int i = 0; i < 5; ++i) k[size_t(i)] = v[i + 1].toDouble(); each_.push_back(k); }
        else if (v[0] == QLatin1String("L") && v.size() >= 5) look_.push_back({v[1].toDouble(), v[2].toDouble(), v[3].toDouble(), v[4].toDouble()});
        else if (v[0] == QLatin1String("A") && v.size() >= 4) air_.push_back({v[1].toDouble(), v[2].toDouble(), v[3].toDouble(), v.size() > 4 ? v[4].toDouble() : 1.0});
        else if (v[0] == QLatin1String("E") && v.size() >= 2 + Embers::Many) { Embers::Row r{}; r.t = v[1].toDouble(); for (int i = 0; i < Embers::Many; ++i) r.v[size_t(i)] = v[i + 2].toFloat(); embers_.rows.push_back(r); }
        else if (v[0] == QLatin1String("S") && v.size() >= 3) statue_.push_back({v[1], v[2] == QLatin1String("1"), {}});
        else if (v[0] == QLatin1String("K") && v.size() >= 7 && !statue_.empty()) { std::array<double, 6> k{}; for (int i = 0; i < 6; ++i) k[size_t(i)] = v[i + 1].toDouble(); statue_.back().key.push_back(k); }
    }
    { // those read later are put among the others
        auto first = [](const auto& a, const auto& b) { return a[0] < b[0]; };
        auto early = [](const auto& a, const auto& b) { return a.t < b.t; };
        std::stable_sort(rows_.begin(), rows_.end(), early); std::stable_sort(embers_.rows.begin(), embers_.rows.end(), early); std::stable_sort(down_.begin(), down_.end());
        std::stable_sort(wings_.begin(), wings_.end(), first); std::stable_sort(each_.begin(), each_.end(), first); std::stable_sort(air_.begin(), air_.end(), first);
    }
    if (rows_.size() < 4 || down_.size() < 2) { error = QStringLiteral("the flight is cut short"); return false; }
    bird_.make();
    makeTable();
    dawn_.make();
    return true;
}

std::array<double, 13> Phoenix::flightAt(double t) const
{
    std::array<double, 13> o{};
    const int n = int(rows_.size());
    int i = 0;
    while (i + 2 < n && rows_[size_t(i) + 1].t <= t) ++i;
    const Row &b = rows_[size_t(i)], &c = rows_[size_t(i) + 1], &a = rows_[size_t(std::max(0, i - 1))], &d = rows_[size_t(std::min(n - 1, i + 2))];
    t = std::clamp(t, b.t, c.t);
    for (int k = 0; k < 13; ++k) {
        const bool log = k == 2;
        auto v = [&](const Row& r) { return log ? std::log(r.v[k]) : r.v[k]; };
        const double x = curve(a.t, v(a), b.t, v(b), c.t, v(c), d.t, v(d), t);
        o[size_t(k)] = log ? std::exp(x) : x;
    }
    return o;
}

// History of the fan must use its angle and length at emission.
static std::array<double,2> fanAt(double t)
{
    auto range = [t](double a,double b,double c,double end) {
        return sstep(a,b,t)*(1-sstep(c,end,t));
    };
    return {0.65 * (range(38, 39, 42, 43.5) + 1.2 * range(113.6, 115.6, 122.6, 124.4) + range(231.3, 231.6, 232.4, 232.8)) + range(50.4, 52.0, 55.0, 56.0) * (0.42 + 0.33 * sstep(53.0, 54.5, t)) + 0.35 * range(7.9, 8.2, 9.3, 9.6),
            1.2 * sstep(52.9, 53.8, t) * (1 - sstep(54.65, 55.15, t)) + 0.72 * range(49.4, 50.4, 52.9, 53.8) + 0.65 * (range(37.6, 38.8, 41.4, 43.0) + range(113.6, 114.8, 117.0, 118.4))};
}

// Where the bird is at every sixtieth of a second: place, size, how it lies, the wing beat, and how far the air has gone by.
void Phoenix::makeTable()
{
    const int n = int((kTo - kFrom) * kRate) + 1;
    std::vector<std::array<double, 13>> v(static_cast<size_t>(n));
    std::vector<Quat> q(static_cast<size_t>(n));
    size_t i = 0;
    for (int k = 0; k < n; ++k) {
        const double t = kFrom + k / kRate;
        v[size_t(k)] = flightAt(t);
        while (i + 2 < rows_.size() && rows_[i + 1].t <= t) ++i;
        auto lie = [](const Row& r) { return times(about(1, r.v[4]), times(about(0, r.v[3]), about(2, r.v[5]))); };
        Quat a = lie(rows_[i]), b = lie(rows_[i + 1]);
        double x = std::clamp((t - rows_[i].t) / (rows_[i + 1].t - rows_[i].t), 0.0, 1.0), c = dot(a, b);
        if (c < 0) { for (double& y : b) y = -y; c = -c; }
        const double w = std::acos(std::min(1.0, c)), s = std::sin(w), f0 = s < 1e-4 ? 1 - x : std::sin((1 - x) * w) / s, f1 = s < 1e-4 ? x : std::sin(x * w) / s;
        Quat r{};
        for (size_t j = 0; j < 4; ++j) r[j] = a[j] * f0 + b[j] * f1;
        if (k > 0 && dot(r, q[size_t(k) - 1]) < 0) for (double& y : r) y = -y;
        q[size_t(k)] = r;
    }
    { // no corners at the keys: a bell of about a quarter of a second
        const int R = 36;
        std::vector<double> bell;
        double sum = 0;
        for (int j = -R; j <= R; ++j) { bell.push_back(std::exp(-0.5 * j * j / (14.0 * 14.0))); sum += bell.back(); }
        auto from = q;
        for (int k = 0; k < n; ++k) {
            Quat r{};
            for (int j = -R; j <= R; ++j) { const Quat& s = from[size_t(std::clamp(k + j, 0, n - 1))]; for (size_t m = 0; m < 4; ++m) r[m] += s[m] * bell[size_t(j + R)] / sum; }
            unit(r);
            q[size_t(k)] = r;
        }
    }
    // The wing beats: whole numbers where they are all the way down. Between the known ones as many as fit at 2.75 s.
    std::vector<std::pair<double, double>> beat;
    beat.emplace_back(kFrom - 5, 0.0);
    for (double t : down_) { const double many = std::max(1.0, std::round((t - beat.back().first) / 2.75)); beat.emplace_back(t, beat.back().second + many); }
    beat.emplace_back(kTo + 5, beat.back().second + std::round((kTo + 5 - beat.back().first) / 2.75));
    const int rows = (n * kTexels + 2047) / 2048;
    // Append one texture row for the same 25 full-length feathers per
    // side used by the draw pass. Skip the shorter interleaved vanes.
    table_.assign(size_t(rows + 1) * 2048 * 4, 0.f);
    static_assert(sizeof(Bird::Feather) == 16 * sizeof(float));
    for (const auto& feather : bird_.feathers()) {
        if (feather.a[3] != float(Bird::Flight) || feather.d[2] != 1.f) continue;
        const int index = int(std::lround(feather.c[1] * 24.f));
        if (index < 0 || index >= 25) continue;
        const int slot = (feather.a[0] > 0.f ? 25 : 0) + index;
        std::memcpy(table_.data() + size_t(rows)*8192 + slot*16, &feather, sizeof feather);
    }
    const QStringList trial = qEnvironmentVariable("ATOM_BIRD").split(QLatin1Char(','), Qt::SkipEmptyParts);
    double D[3] = {}, last[3] = {}, at[3] = {}, flown = 0;
    size_t b = 0;
    for (int k = 0; k < n; ++k) {
        const double t = kFrom + k / kRate;
        const auto& x = v[size_t(k)];
        const Quat& r = q[size_t(k)];
        while (b + 2 < beat.size() && beat[b + 1].first <= t) ++b;
        const auto& p0 = beat[b > 0 ? b - 1 : 0]; const auto& p1 = beat[b]; const auto& p2 = beat[b + 1]; const auto& p3 = beat[std::min(beat.size() - 1, b + 2)];
        const double phase = curve(p0.first, p0.second, p1.first, p1.second, p2.first, p2.second, p3.first, p3.second, t);
        double Z = kFocal * 2 / std::max(0.01, x[2]), X = (x[0] - 0.5) * Z / kFocal, Y = -(x[1] - 0.28125) * Z / kFocal;
        if (t < 3.9 && trial.isEmpty()) { // while the camera draws back from its eye, the eye says where the bird is
            const auto e = eyeWay(std::max(0.0, t));
            const Head h = headAt(t, r);
            const auto l = Bird::eye(-1); // as neckPose in ph_pose.glsl, where the neck is quite turned
            auto spin = [&](const Quat& r, const double* w, double* out) { const double cx = r[1] * w[2] - r[2] * w[1] + r[3] * w[0], cy = r[2] * w[0] - r[0] * w[2] + r[3] * w[1], cz = r[0] * w[1] - r[1] * w[0] + r[3] * w[2]; out[0] = w[0] + 2 * (r[1] * cz - r[2] * cy); out[1] = w[1] + 2 * (r[2] * cx - r[0] * cz); out[2] = w[2] + 2 * (r[0] * cy - r[1] * cx); };
            const double p[3] = {l[0], l[1] - .004, l[2] - .066};
            double p2[3]; spin(h.turned, p, p2);
            const auto held = holds(t); const double big = held[3]; for (double& v2 : p2) v2 *= big;
            const double q3[3] = {p2[0], p2[1] + .004 + .030 * h.rise, p2[2] + .066 - .012 * h.rise};
            double off[3]; spin(r, q3, off); off[0] += held[4]; off[1] += held[5];
            const double wide = 2 * 0.0537 * double(Bird::kHeadLong) * big, Ze = kFocal * wide / (0.745 * e[3]), Xe = (e[1] - 0.5) * Ze / kFocal, Ye = -(e[2] - 0.28125) * Ze / kFocal, on = 1 - sstep(3.0, 3.9, t);
            const double lz = std::exp(std::log(Z) + (std::log(std::max(1e-3, Ze - off[2])) - std::log(Z)) * on);
            const double to[2] = {Xe - off[0], Ye - off[1]};
            X = X / Z + (to[0] / std::max(1e-3, Ze - off[2]) - X / Z) * on; Y = Y / Z + (to[1] / std::max(1e-3, Ze - off[2]) - Y / Z) * on; Z = lz; X *= Z; Y *= Z;
        }
        // forward, turned as the bird lies
        const double f[3] = {2 * (r[0] * r[2] + r[3] * r[1]), 2 * (r[1] * r[2] - r[3] * r[0]), 1 - 2 * (r[0] * r[0] + r[1] * r[1])};
        double g[3] = {f[0], f[1], f[2]}; // close by, what it leaves comes past us instead of rising
        if (f[2] > 0 && f[1] < 0) {
            const double l = std::sqrt(X * X + Y * Y + Z * Z), w = sstep(0.42, 0.72, x[2]), h[3] = {X / l, Y / l - 0.34, Z / l};
            for (int j = 0; j < 3; ++j) g[j] += (h[j] - g[j]) * w;
        }
        for (const auto& a : air_) if (t > a[0] - 0.2 && t < a[1] + 0.4) {
            const double w = sstep(a[0] - 0.2, a[0] + 0.1, t) * (1 - sstep(a[1] - 0.1, a[1] + 0.4, t)), l = std::max(1e-3, std::sqrt(f[0] * f[0] + f[2] * f[2])), h[3] = {f[0] / l * std::cos(a[2] * kD2R), -std::sin(a[2] * kD2R), f[2] / l * std::cos(a[2] * kD2R)};
            for (int j = 0; j < 3; ++j) g[j] += (h[j] * a[3] - g[j]) * w;
        }
        for (int j = 0; j < 3; ++j) { const double s = g[j] * x[8]; if (k) D[j] += (s + last[j]) / 2 / kRate; last[j] = s; }
        float* o = &table_[size_t(k) * kTexels * 4];
        // the body gives way a little when the wings push
        const double flies = sstep(8.6, 9.4, t);
        // Anticipate a change of heading. The outside wing supports the bank,
        // the wrist yields later and the chest rises after the power stroke.
        // Retain the measured hero poses, carry the lighter follow-through
        // across launch, gliding turns and the flight into the distance.
        const double hero = sstep(149.5, 151.3, t) * (1 - sstep(229., 230.5, t));
        const double pass = hero + (1.-hero)*.45*sstep(8.1,10.4,t)*(1.-sstep(.38,.80,x[2]));
        const double bank = pass * std::tanh(std::remainder(v[size_t(std::min(k+30,n-1))][4] - v[size_t(std::max(k-12,0))][4], 360.) / 8.);
        const double stroke = (phase + .065) * 6.283185307;
        const double nod = (-5.0 * x[6] * std::cos((phase - 0.42) * 6.283185307) + 1.5 * wander(t * 0.23 + 9)) * flies
                         + pass * x[6] * (2.5 * std::sin(stroke) - .9 * std::sin(2*stroke));
        const double lean = (2.6 * wander(t * 0.17) + 1.4 * wander(t * 0.41 + 31)) * flies + 6.5 * bank + pass * 1.9 * std::sin(stroke-.7);
        const double aside = 3.0 * wander(t * 0.13 + 57) * flies + 2.4 * bank;
        // Where it passes close over us it lies exactly as measured (P), with hardly anything of its own added.
        const double own2 = 1 - 0.85 * (sstep(41.6, 42.4, t) * (1 - sstep(51.0, 51.8, t)) + sstep(114.2, 114.9, t) * (1 - sstep(124.2, 125.0, t)));
        const Quat rr = times(r, times(about(1, aside * own2), times(about(0, nod * own2), about(2, lean * own2)))); // it gives way to its own beats and to the air
        o = put4(o, X + 0.03 * wander(t * 0.21 + 80) * flies * own2, Y + own2 * (pass * x[6] * .055 * std::cos(stroke - 1.08) + (0.030 * x[6] * std::cos((phase - 0.17) * 6.283185307) + 0.022 * wander(t * 0.27 + 120) * flies) * sstep(3.0, 5.0, t)), Z, x[6]);
        o = put4(o, rr[0], rr[1], rr[2], rr[3]);
        o = put4(o, phase, x[7], x[9], x[11]);
        o = put4(o, D[0], D[1], D[2], x[10]);
        { // its way through the air: what it flies and what it moves in the picture together
            const double now[3] = {X, Y, Z};
            double way = 0;
            for (int j = 0; j < 3; ++j) { const double step = now[j] - at[j] + f[j] * x[8] / kRate; way += step * step; at[j] = now[j]; }
            if (k) flown += std::min(std::sqrt(way), 0.2);
        }
        // The wings: the hand follows the arm a little later. Where the recording shows them close the angles are its own.
        // One beat, read off the fixed camera every fifth of a second (28.2 .. 31.6 s): the arm goes down first, the hand after it and nearly upright, the ends last, bent up by the air;
        // on the way up the arm leads, the hand hangs and comes in towards the body, the ends droop until it is all the way up.
        const double amp = x[6], arch = std::max(0.0, -x[7]), own = amp * (1 + 0.16 * wander(phase * 0.5 + 3.7)); // no two beats are quite alike
        constexpr double kLate = 0.065; // the camera it was read off runs .2 s behind the song
        static const double kArm[10] = {-33, -23, 0, 14, 25, 26, 20, 9, -6, -26}, kHand[10] = {-46, -58, -46, -14, 7, 21, 26, 17, -2, -21}, kEnd[10] = {16, -3, -20, -24, -15, -9, -4, 9, 16, 18}, kIn[10] = {3, 0, -9, -17, -15, -6, 2, 7, 9, 7}; // degrees, every tenth of a beat
        auto beatAt = [](const double* g, double p) { p = (p - std::floor(p)) * 10; const int i = int(p) % 10; const double f = p - int(p); auto n = [&](int j) { return g[(i + j + 10) % 10]; }; return kD2R * (n(0) + 0.5 * f * (n(1) - n(-1) + f * (2 * n(-1) - 5 * n(0) + 4 * n(1) - n(2) + f * (3 * (n(0) - n(1)) + n(2) - n(-1))))); };
        const double arm = beatAt(kArm, phase + kLate), hand = beatAt(kHand, phase + kLate), bent = beatAt(kEnd, phase + kLate), in = beatAt(kIn, phase + kLate);
        double wing[5] = {0.12 + own * (arm - 0.12) - arch * 0.10, -0.12 + own * (hand + 0.12) - arch * 0.50, std::clamp(-0.06 + own * (bent + 0.06), -0.80, 0.50), 0.12 + 0.17 * own * std::sin(phase * 6.283185307 + 0.5), std::clamp(std::max(arch * 1.25, x[7] * 1.1), 0.0, 1.0)};
        // Where the recording shows them close, the angles are read off it: smooth through the known moments, eased into the beat where these end.
        auto known = [t](const std::vector<std::array<double, 6>>& k, int many, double* to, bool alone) -> double {
            size_t i = 0;
            while (i + 1 < k.size() && k[i + 1][0] <= t) ++i;
            if (k.empty()) return 0;
            const double ease = 0.7, gap = 3.2; // rows farther apart than this belong to different scenes
            auto joined = [&](size_t a, size_t b) { return b < k.size() && k[b][0] - k[a][0] < gap; };
            double on = 1;
            std::array<double, 6> v = k[i];
            if (t < k[0][0]) on = 1 - sstep(0, ease, k[0][0] - t);
            else if (joined(i, i + 1)) {
                const auto &a = i && joined(i - 1, i) ? k[i - 1] : k[i], &c = k[i], &d = k[i + 1], &e = joined(i + 1, i + 2) ? k[i + 2] : k[i + 1];
                for (int m = 0; m < many; ++m) v[size_t(m) + 1] = curve(a[0], a[size_t(m) + 1], c[0], c[size_t(m) + 1], d[0], d[size_t(m) + 1], e[0], e[size_t(m) + 1], t);
            } else {
                on = 1 - sstep(0, ease, t - k[i][0]);
                if (i + 1 < k.size() && k[i + 1][0] - t < ease) { v = k[i + 1]; on = 1 - sstep(0, ease, k[i + 1][0] - t); }
            }
            for (int m = 0; m < many; ++m) to[m] = alone ? v[size_t(m) + 1] * on : to[m] + (v[size_t(m) + 1] - to[m]) * on;
            return on;
        };
        const double held = known(wings_, 5, wing, false);
        double apart[4] = {};
        known(each_, 4, apart, true);
        // At stroke reversal the hand folds under the elbow. Allow the outer
        // wing to open sooner while banking, respecting measured poses.
        const double load = pass * (1.-held) * amp;
        wing[1] -= .105 * load * std::sin(stroke-.63);
        wing[2] += .105 * load * std::sin(stroke-1.04);
        wing[3] += .095 * load * std::sin(stroke-.37);
        apart[3] -= .135 * load * std::max(0.,std::sin(stroke-.24));
        const double loose = own * in * (1 - held) * flies; apart[2] += loose * 0.45; apart[3] += loose * 1.5; // the wrist gives on the way up and reaches forward on the way down
        if (!trial.isEmpty()) { // for looking at the bird by itself: ATOM_BIRD=pitch,yaw,roll,span,x,y,arm,hand,legs
            auto g = [&](int i, double other) { return i < trial.size() ? trial[i].toDouble() : other; };
            const Quat s = times(about(1, g(1, 0)), times(about(0, g(0, 90)), about(2, g(2, 0))));
            const double Z2 = kFocal * 2 / g(3, .95);
            o = &table_[size_t(k) * kTexels * 4];
            o = put4(o, (g(4, .5) - .5) * Z2 / kFocal, -(g(5, .22) - .28125) * Z2 / kFocal, Z2, 0);
            o = put4(o, s[0], s[1], s[2], s[3]); o = put4(o, 0, 0, 0, 0); o = put4(o, 0, 0, 0, 0); o = put4(o, 0, g(6, 0), g(7, 0), 0); o = put4(o, 0, 0, g(8, 0), 0); o = put4(o, 0, 0, 0, 0); o = put4(o, 0, 0, 0, 0); o = put4(o, 0, 0, 0, 0); o = put4(o, 0, 0, 0, 0); o = put4(o, 0, 0, 0, 0); put4(o, 1, 0, 0, 1);
            continue;
        }
        o = put4(o, flown, wing[0], wing[1], wing[2]);
        o = put4(o, wing[3], wing[4], (1.-sstep(.94,1.10,x[7])) * sstep(7.62, 8.02, t), nod * kD2R);
        const double odd = 0.055 * wander(t * 0.31 + 200) * flies * amp * own2, odd2 = 0.075 * wander(t * 0.37 + 240) * flies * amp * own2; // nor both wings
        o = put4(o, apart[0] + odd - .060 * bank, apart[1] + odd2 - .085 * bank + pass * .044 * std::sin(stroke - .6), apart[2], apart[3]);
        // Its head goes first: it looks where it will be flying a moment from now. Its tail comes last: it still lies the way it flew a moment ago.
        double turned[2] = {};
        known(swept_, 2, turned, true);
        auto lieAt = [&](int j) -> const Quat& { return q[size_t(std::clamp(k + j, 0, n - 1))]; };
        auto forward = [](const Quat& a, double* f2) { f2[0] = 2 * (a[0] * a[2] + a[3] * a[1]); f2[1] = 2 * (a[1] * a[2] - a[3] * a[0]); f2[2] = 1 - 2 * (a[0] * a[0] + a[1] * a[1]); };
        const double right[3] = {1 - 2 * (r[1] * r[1] + r[2] * r[2]), 2 * (r[0] * r[1] + r[3] * r[2]), 2 * (r[0] * r[2] - r[3] * r[1])}, over[3] = {2 * (r[0] * r[1] - r[3] * r[2]), 1 - 2 * (r[0] * r[0] + r[2] * r[2]), 2 * (r[1] * r[2] + r[3] * r[0])};
        auto aim = [&](int j, const double* axis, double most) { double f2[3]; forward(lieAt(j), f2); return most * std::tanh(std::asin(std::clamp(f2[0] * axis[0] + f2[1] * axis[1] + f2[2] * axis[2], -1.0, 1.0)) / most); };
        o = put4(o, turned[0], turned[1] - .048*bank, (0.75 * aim(20, right, 0.55) + 0.05 * wander(t * 0.33 + 300)) * flies, (0.55 * aim(20, over, 0.40) + 0.035 * wander(t * 0.29 + 330)) * flies);
        const auto fan = fanAt(t);
        // Before it flies its legs dangle, each by itself, and its tail swings behind them: read off the recording (J in flight.txt).
        double limb[11] = {};
        if (!legs_.empty() && t < 9.0) {
            size_t i = 0;
            while (i + 1 < legs_.size() && legs_[i + 1][0] <= t) ++i;
            const auto &a = legs_[i ? i - 1 : 0], &c = legs_[i], &d = legs_[std::min(i + 1, legs_.size() - 1)], &e = legs_[std::min(i + 2, legs_.size() - 1)];
            for (size_t m = 0; m < 11; ++m) limb[m] = i + 1 < legs_.size() && t > c[0] ? curve(a[0], a[m + 1], c[0], c[m + 1], d[0], d[m + 1], e[0], e[m + 1], t) : c[m + 1];
            const double calm = 1 - sstep(8.2, 9.0, t);
            for (size_t m = 0; m < 8; ++m) limb[m] = (limb[m] + (m % 4 == 1 ? 0.018 : 0.045) * wander(t * 1.15 + 61.0 * double(m))) * calm;
            for (size_t m = 8; m < 11; ++m) limb[m] *= calm;
        }
        o = put4(o, (-.15*bank -0.95 * aim(-24, right, 0.60) + 0.07 * wander(t * 0.43 + 360)) * flies + limb[8], -0.85 * aim(-24, over, 0.45) * flies + limb[9], fan[0] + limb[10], fan[1]);
        o = put4(o, limb[0], limb[1], limb[2], limb[3]);
        o = put4(o, limb[4], limb[5], limb[6], limb[7]);
        const auto held2 = holds(t); const double stays = 1 - sstep(7.42, 7.85, t);
        put4(o, 1 + (held2[3] - 1) * stays, held2[4] * stays, held2[5] * stays, 1 + (held2[6] - 1) * stays);
    }
    // The fastest sampled hand sweeps reverse within 6-7 frames.
    // Smooth only the joint channels near these reversals. Symmetric
    // weights keep the stroke on the same beat and never move the body.
    const auto before = table_;
    for (int k=12; k<n-12; ++k) {
        const double t = kFrom + k / kRate;
        const double width = std::max({4.0*(1-sstep(.10,.38,std::abs(t-4.67))),
            4.6*(1-sstep(.14,.39,std::abs(t-7.35))),
            2.3*(1-sstep(.09,.29,std::abs(t-7.76))),
            2.6*(1-sstep(.10,.32,std::abs(t-64.46)))});
        if (width<.25) continue;
        for (int c : {17,18,19,20,24,25,26,27}) {
            double sum=0., weights=0.;
            for (int j=-12; j<=12; ++j) {
                const double w=std::exp(-.5*j*j/(width*width));
                weights+=w;
                sum+=w*before[size_t(k+j)*kTexels*4+c];
            }
            table_[size_t(k)*kTexels*4+c]=float(sum/weights);
        }
    }
}

// The ring in its eye: the middle (x, y), its width and the way to the crown. As large as in the recording from second 0 on; before it the song's own first part.
std::array<double, 5> Phoenix::eyeWay(double t)
{
    const auto n = Dawn::at(t);
    return {t, 0.475 + (n.ring[1] - 0.5) * 0.665, 0.347 + (n.ring[2] - 0.28125) * 0.665, n.ring[3] * 0.665, 0};
}

std::array<double, 7> Phoenix::holds(double t) const
{
    std::array<double, 7> v{180, 0, 0, 1, 0, 0, 1};
    if (heads_.empty()) return v;
    const int n = int(heads_.size()); int i = 0;
    while (i + 2 < n && heads_[size_t(i + 1)][0] <= t) ++i;
    auto at = [&](int j) -> const std::array<double, 8>& { return heads_[size_t(std::clamp(j, 0, n - 1))]; };
    const double x = std::clamp(t, at(0)[0], at(n - 1)[0]);
    for (size_t m = 0; m < 7; ++m) v[m] = curve(at(i - 1)[0], at(i - 1)[m + 1], at(i)[0], at(i)[m + 1], at(i + 1)[0], at(i + 1)[m + 1], at(i + 2)[0], at(i + 2)[m + 1], x);
    return v;
}
Phoenix::Head Phoenix::headAt(double t, const std::array<double, 4>& body) const
{
    // Which way it looks (degrees; 180 at us, 270 to the left), how far down and how far to the side it leans, while it stands; in flight the head goes where the body goes.
    const auto h = holds(t); const double stands = 1 - sstep(7.42, 7.85, t);
    Quat q = times({-body[0], -body[1], -body[2], body[3]}, times(about(2, h[2]), times(about(1, h[0]), about(0, h[1]))));
    if (q[3] < 0) for (double& y : q) y = -y;
    for (size_t k = 0; k < 4; ++k) q[k] = q[k] * stands + (k == 3 ? 1 - stands : 0);
    unit(q);
    return {q, (0.8 + 1.35 * sstep(1.2, 2.1, t)) * (1 - sstep(4.9, 6.4, t)) * stands, stands}; // it lifts its head clear of the shoulders
}

std::array<double, 3> Phoenix::lookAt(double t) const
{
    std::array<double, 3> v{.5, .28125, 1};
    if (look_.size() < 2) return v;
    t = std::max(t, look_.front()[0]);
    size_t i = 0;
    while (i + 2 < look_.size() && look_[i + 1][0] <= t) ++i;
    const auto &a = look_[i ? i - 1 : 0], &b = look_[i], &c = look_[i + 1], &d = look_[std::min(look_.size() - 1, i + 2)];
    t = std::min(t, c[0]);
    for (size_t m = 0; m < 3; ++m) v[m] = curve(a[0], a[m + 1], b[0], b[m + 1], c[0], c[m + 1], d[0], d[m + 1], t);
    return v;
}

bool Phoenix::init(QRhi* rhi, QRhiRenderPassDescriptor* finalPass)
{
    rhi_ = rhi;
    finalPass_ = finalPass;
    u_.reset(rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, 192)); u_->create();
    finalU_.reset(rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, 48)); finalU_->create();
    featherB_.reset(rhi->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer, quint32(bird_.feathers().size() * sizeof(Bird::Feather)))); featherB_->create();
    featherI_.reset(rhi->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::IndexBuffer, 144 * 2)); featherI_->create();
    skinB_.reset(rhi->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer, quint32(bird_.skin().size() * sizeof(Bird::Skin)))); skinB_->create();
    skinI_.reset(rhi->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::IndexBuffer, quint32(bird_.index().size() * 4))); skinI_->create();
    plumeB_.reset(rhi->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer, quint32(dawn_.plumes().size() * sizeof(Dawn::Plume)))); plumeB_->create();
    for (auto& b : dawnU_) { b.reset(rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, 64)); b->create(); }
    linear_.reset(rhi->newSampler(QRhiSampler::Linear, QRhiSampler::Linear, QRhiSampler::None, QRhiSampler::ClampToEdge, QRhiSampler::ClampToEdge)); linear_->create();
    mips_.reset(rhi->newSampler(QRhiSampler::Linear, QRhiSampler::Linear, QRhiSampler::Linear, QRhiSampler::ClampToEdge, QRhiSampler::ClampToEdge)); mips_->create();
    near_.reset(rhi->newSampler(QRhiSampler::Nearest, QRhiSampler::Nearest, QRhiSampler::None, QRhiSampler::ClampToEdge, QRhiSampler::ClampToEdge)); near_->create();
    pose_.reset(rhi->newTexture(QRhiTexture::RGBA32F, QSize(2048, int(table_.size() / 8192)))); pose_->create();
    using B = QRhiShaderResourceBinding;
    const auto both = B::VertexStage | B::FragmentStage;
    flySrb_.reset(rhi->newShaderResourceBindings());
    flySrb_->setBindings({B::uniformBuffer(0, both, u_.get()), B::sampledTexture(1, both, pose_.get(), near_.get())});
    dawnSrb_.reset(rhi->newShaderResourceBindings());
    dawnSrb_->setBindings({B::uniformBuffer(0, both, u_.get()), B::sampledTexture(1, both, pose_.get(), near_.get()), B::uniformBuffer(2, both, dawnU_[0].get())});
    dawnSrb_->create();
    if (!flySrb_->create()) return false;
    if (!embers_.init(rhi, u_.get(), pose_.get(), near_.get())) { error = embers_.error; return false; }
    return true;
}

// The sculptures of cloud: worked out by a thread when they are first needed, then given to the graphics card.
// How much of either lamp every place gets, worked out from the shape: which way the fine relief faces there, and how far the lamp reaches. Done here at full fineness, so
// that seen from far it stays as bright as it is. fine: heights, each as the step from the one before it; reach: a coarse grid for each lamp; L: towards both.
static uint16_t halfOf(float v) { const qfloat16 h(v); uint16_t b; std::memcpy(&b, &h, 2); return b; }
static std::vector<uint16_t> lampLight(const uchar* from, const uchar* reach, int W, int H, int gw, int gh, float most, const float* L6, float deep)
{
    const size_t N = size_t(W) * size_t(H), G = size_t(gw) * size_t(gh);
    std::vector<float> fine(N), wx(size_t(W) * 4), wy(size_t(H) * 4); std::vector<int> ix(static_cast<size_t>(W)), iy(static_cast<size_t>(H));
    for (int y = 0; y < H; ++y) { qint16 v = 0; for (int x = 0; x < W; ++x) { const size_t j = size_t(y) * size_t(W) + size_t(x); v = qint16(v + qFromLittleEndian<qint16>(from + j * 2)); fine[j] = float(v) / 32767.f * most * float(H); } }
    auto spline = [](int n, int g, std::vector<float>& w, std::vector<int>& at) { for (int i = 0; i < n; ++i) { const float x = std::clamp((float(i) + .5f) / float(n) * float(g) - .5f, 0.f, float(g - 1)); const int k = std::min(int(x), g - 1); const float t = x - float(k); float* o = &w[size_t(i) * 4]; at[size_t(i)] = k; o[0] = (1 - t) * (1 - t) * (1 - t) / 6; o[1] = (4 - 6 * t * t + 3 * t * t * t) / 6; o[2] = (1 + 3 * t + 3 * t * t - 3 * t * t * t) / 6; o[3] = t * t * t / 6; } };
    spline(W, gw, wx, ix); spline(H, gh, wy, iy);
    std::vector<uint16_t> light(N * 2);
    std::vector<float> row(static_cast<size_t>(gw));
    for (int k = 0; k < 2; ++k) {
        const float* L = L6 + 3 * k;
        for (int y = 0; y < H; ++y) {
            for (int g = 0; g < gw; ++g) { float a = 0; for (int m = 0; m < 4; ++m) a += wy[size_t(y) * 4 + size_t(m)] * float(reach[size_t(k) * G + size_t(std::clamp(iy[size_t(y)] + m - 1, 0, gh - 1)) * size_t(gw) + size_t(g)]); row[size_t(g)] = a / 255.f * 1.6f; }
            for (int x = 0; x < W; ++x) {
                auto at = [&](int X, int Y) { return fine[size_t(std::clamp(Y, 0, H - 1)) * size_t(W) + size_t(std::clamp(X, 0, W - 1))]; };
                const float gx = .5f * (at(x + 1, y) - at(x - 1, y)), gy = .5f * (at(x, y + 1) - at(x, y - 1)), l = 1 / std::sqrt(1 + gx * gx + gy * gy), c = std::max(1e-3f, (1 + (-gx * L[0] + gy * L[1] + L[2]) * l) / (1 + L[2]));
                float a = 0; for (int n = 0; n < 4; ++n) a += wx[size_t(x) * 4 + size_t(n)] * row[size_t(std::clamp(ix[size_t(x)] + n - 1, 0, gw - 1))];
                light[(size_t(y) * size_t(W) + size_t(x)) * 2 + size_t(k)] = halfOf(std::pow(std::max(0.f, std::min(9.f, c * c * c * c * c) * a), deep));
            }
        }
    }
    return light;
}

// Beyond the outline nothing was measured: the light there goes on from what lies next to it, ever softer (each half as fine a picture fills the holes of the one before).
static void lightOn(std::vector<uint16_t>& at, int W, int H)
{
    struct Level { int w, h; std::vector<float> v; }; // two lights, how much is known
    std::vector<Level> all(1);
    all[0] = {W, H, std::vector<float>(size_t(W) * size_t(H) * 3)};
    auto value = [](uint16_t b) { qfloat16 f; std::memcpy(&f, &b, 2); return float(f); };
    for (size_t j = 0; j < size_t(W) * size_t(H); ++j) { const float a = value(at[j * 4 + 2]), k = std::clamp((a - .55f) / .35f, 0.f, 1.f); all[0].v[j * 3] = std::min(1.6f, value(at[j * 4 + 1])) * k; all[0].v[j * 3 + 1] = std::min(1.6f, value(at[j * 4 + 3])) * k; all[0].v[j * 3 + 2] = k; }
    while (std::min(all.back().w, all.back().h) > 3) {
        const Level& f = all.back();
        Level n{(f.w + 1) / 2, (f.h + 1) / 2, {}};
        n.v.assign(size_t(n.w) * size_t(n.h) * 3, 0);
        for (int y = 0; y < f.h; ++y) for (int x = 0; x < f.w; ++x) for (size_t c = 0; c < 3; ++c) n.v[(size_t(y / 2) * size_t(n.w) + size_t(x / 2)) * 3 + c] += .25f * f.v[(size_t(y) * size_t(f.w) + size_t(x)) * 3 + c];
        for (size_t j = 0; j < n.v.size(); j += 3) if (n.v[j + 2] > 0) { const float k = std::min(1.f, n.v[j + 2] * 2.5f) / n.v[j + 2]; for (size_t c = 0; c < 3; ++c) n.v[j + c] *= k; }
        all.push_back(std::move(n));
    }
    for (size_t l = all.size() - 1; l-- > 0;) {
        Level& f = all[l];
        const Level& n = all[l + 1];
        for (int y = 0; y < f.h; ++y) for (int x = 0; x < f.w; ++x) {
            float* o = &f.v[(size_t(y) * size_t(f.w) + size_t(x)) * 3];
            if (o[2] >= 1) continue;
            const float X = std::clamp((float(x) + .5f) / 2 - .5f, 0.f, float(n.w - 1)), Y = std::clamp((float(y) + .5f) / 2 - .5f, 0.f, float(n.h - 1));
            const int x0 = std::min(int(X), n.w - 2), y0 = std::min(int(Y), n.h - 2);
            const float a = X - float(x0), b = Y - float(y0);
            for (size_t c = 0; c < 2; ++c) { auto g = [&](int i, int j) { return n.v[(size_t(y0 + j) * size_t(n.w) + size_t(x0 + i)) * 3 + c]; }; o[c] += (1 - o[2]) * ((g(0, 0) * (1 - a) + g(1, 0) * a) * (1 - b) + (g(0, 1) * (1 - a) + g(1, 1) * a) * b); }
            o[2] = 1;
        }
    }
    for (size_t j = 0; j < size_t(W) * size_t(H); ++j) { const float k = std::clamp((value(at[j * 4 + 2]) - .55f) / .35f, 0.f, 1.f); if (k < 1) { at[j * 4 + 1] = halfOf(all[0].v[j * 3]); at[j * 4 + 3] = halfOf(all[0].v[j * 3 + 1]); } }
}

std::vector<Phoenix::Turn> Phoenix::readTurns(const QString& folder)
{
    std::vector<Turn> all;
    for (int i = 0; i < 6; ++i) {
        QFile f(folder + QStringLiteral("scan/%1.trn").arg(QLatin1String(Sculpt::name(i))));
        if (!f.open(QIODevice::ReadOnly)) continue;
        const QByteArray b = f.readAll();
        qsizetype at = 4;
        bool good = b.startsWith("TRN1");
        auto take = [&](void* to, qsizetype n) { if (!good || n < 0 || b.size() - at < n) { good = false; return; } std::memcpy(to, b.constData() + at, size_t(n)); at += n; };
        Turn r;
        r.which = i;
        qint32 many = 0;
        take(&many, 4);
        good = good && many >= 2 && many <= 12;
        for (int q = 0; good && q < many; ++q) {
            qint32 n[4] = {}, bytes = 0; float g[12] = {};
            take(n, 16); take(g, 48); take(&bytes, 4);
            if (!good || n[0] < 8 || n[1] < 8 || n[0] > 4096 || n[1] > 4096 || n[2] < 2 || n[3] < 2 || n[2] > 64 || n[3] > 64 || bytes < 0 || b.size() - at < bytes) { good = false; break; }
            Look k;
            k.w = n[0]; k.h = n[1]; k.t = double(g[0]);
            std::copy(g + 1, g + 5, k.box);
            const size_t N = size_t(k.w) * size_t(k.h), G = size_t(n[2]) * size_t(n[3]), tw = size_t(k.w / 2), th = size_t(k.h / 2), M = tw * th, want = N * 3 + M + G * 2;
            QByteArray z(4, 0); qToBigEndian(quint32(want), z.data()); z.append(b.constData() + at, bytes); at += bytes;
            const QByteArray d = qUncompress(z);
            if (size_t(d.size()) != want) { good = false; break; }
            const auto* p = reinterpret_cast<const uchar*>(d.constData());
            const auto light = lampLight(p, p + N * 3 + M, k.w, k.h, n[2], n[3], g[5], g + 6, kDeep[i]);
            k.at.resize(N * 4);
            for (size_t j = 0; j < N; ++j) { k.at[j * 4] = light[j * 2]; k.at[j * 4 + 1] = light[j * 2 + 1]; k.at[j * 4 + 2] = halfOf(float(p[N * 2 + j]) / 255.f); k.at[j * 4 + 3] = halfOf(float(p[N * 3 + std::min(th - 1, j / size_t(k.w) / 2) * tw + std::min(tw - 1, j % size_t(k.w) / 2)]) / 255.f); }
            if (q + 1 < many) {
                qint32 grid = 0; take(&grid, 4); take(k.to, 24);
                if (!good || grid != kWay) { good = false; break; }
                std::vector<uint16_t> two(size_t(kWay * kWay * 2)); take(two.data(), qsizetype(two.size() * 2));
                k.way.resize(size_t(kWay * kWay * 4));
                for (size_t j = 0; j < size_t(kWay * kWay); ++j) { k.way[j * 4] = two[j * 2]; k.way[j * 4 + 1] = two[j * 2 + 1]; }
            }
            r.look.push_back(std::move(k));
        }
        take(r.when, 12); take(&many, 4);
        for (int q = 0; good && q < many && q < 64; ++q) { float g[6]; take(g, 24); std::array<double, 6> a; for (size_t m = 0; m < 6; ++m) a[m] = double(g[m]); r.before.push_back(a); }
        if (good) all.push_back(std::move(r));
    }
    return all;
}

void Phoenix::Volume::stood(double* c, double* grow) const // where the camera stood that measured it, in its own lengths, and how many of those one of the path's is
{
    float p[4]; path3D[which].centre(double(when), p);
    c[0] = -double(p[0]); c[1] = -double(p[1]); c[2] = double(p[2]); *grow = 1;
    for (const Near& e : kNear) if (e.which == which) { *grow = e.grow; c[0] = e.grow * c[0] + e.dx; c[1] = e.grow * c[1] + e.dy; c[2] *= e.grow; }
}

constexpr int kBillows = 128;
// The heads of a cloud, one on the other, four sizes: how far each place bulges out, and which way it slopes there (so that every head has its own lit and its own dark side for one look at the picture). Goes on without a seam.
static std::vector<uchar> billowed()
{
    const int P = kBillows;
    std::vector<float> h(size_t(P) * P * P);
    struct Size { int cells; float much; };
    const Size sizes[] = {{4, .46f}, {8, .28f}, {16, .17f}, {32, .09f}};
    std::vector<std::vector<std::array<float, 3>>> at;
    std::mt19937 rng(29);
    for (const Size& s : sizes) { at.emplace_back(size_t(s.cells) * s.cells * s.cells); for (auto& a : at.back()) for (float& c : a) c = float(rng() >> 8) / 16777216.f; }
    auto each = [&](auto f) { std::vector<std::thread> w; const int k = std::clamp(int(std::thread::hardware_concurrency()) / 2, 1, 8); for (int i = 0; i < k; ++i) w.emplace_back([=] { for (int z = i; z < P; z += k) f(z); }); for (auto& t : w) t.join(); };
    each([&](int z) {
        for (int y = 0; y < P; ++y) for (int x = 0; x < P; ++x) {
            float sum = 0;
            for (size_t o = 0; o < 4; ++o) {
                const int C = sizes[o].cells; const float p[3] = {(float(x) + .5f) * C / P, (float(y) + .5f) * C / P, (float(z) + .5f) * C / P}; const int X = int(p[0]), Y = int(p[1]), Z = int(p[2]);
                float best = 9;
                for (int k = -1; k < 2; ++k) for (int j = -1; j < 2; ++j) for (int i = -1; i < 2; ++i) { const auto& a = at[o][size_t((Z + k + C) % C) * C * C + size_t((Y + j + C) % C) * C + size_t((X + i + C) % C)]; const float q[3] = {X + i + a[0] - p[0], Y + j + a[1] - p[1], Z + k + a[2] - p[2]}; best = std::min(best, q[0] * q[0] + q[1] * q[1] + q[2] * q[2]); }
                sum += sizes[o].much * std::max(0.f, 1 - best * 1.05f); // round on top, creased where two of them meet
            }
            h[size_t(z) * P * P + size_t(y) * P + size_t(x)] = sum;
        }
    });
    std::vector<uchar> r(h.size() * 4);
    each([&](int z) {
        auto of = [&](int x, int y, int k) { return h[size_t((k + P) % P) * P * P + size_t((y + P) % P) * P + size_t((x + P) % P)]; };
        for (int y = 0; y < P; ++y) for (int x = 0; x < P; ++x) {
            const float v[4] = {of(x, y, z), (of(x + 1, y, z) - of(x - 1, y, z)) * P / 48 + .5f, (of(x, y + 1, z) - of(x, y - 1, z)) * P / 48 + .5f, (of(x, y, z + 1) - of(x, y, z - 1)) * P / 48 + .5f}; // the slopes from -12 to 12
            for (size_t c = 0; c < 4; ++c) r[(size_t(z) * P * P + size_t(y) * P + size_t(x)) * 4 + c] = uchar(std::clamp(v[c], 0.f, 1.f) * 255 + .5f);
        }
    });
    return r;
}

constexpr int kPuffs = 96; // cells of the fine billows, across
Phoenix::Blocks Phoenix::readBlocks(const QString& folder)
{
    Blocks r;
    for (int i = 0; i < 6; ++i) {
        const QString own = folder + QStringLiteral("cloud/%1.").arg(QLatin1String(Sculpt::name(i)));
        QFile f(QFile::exists(own + QStringLiteral("body")) ? own + QStringLiteral("body") : own + QStringLiteral("cld")), g(own + QStringLiteral("dep"));
        if (!f.open(QIODevice::ReadOnly) || !g.open(QIODevice::ReadOnly)) continue;
        const QByteArray b = f.readAll();
        const int head = 4 + 12 + 40;
        if (b.size() < head || !b.startsWith("CLD2")) continue;
        Block k;
        k.which = i;
        qint32 n[3]; std::memcpy(n, b.constData() + 4, 12); std::memcpy(k.lo, b.constData() + 16, 12); std::memcpy(k.hi, b.constData() + 28, 12); std::memcpy(k.look, b.constData() + 40, 16);
        if (std::min({n[0], n[1], n[2]}) < 8 || std::max({n[0], n[1], n[2]}) > 512) continue;
        std::copy(n, n + 3, k.n);
        const size_t N = size_t(n[0]) * size_t(n[1]) * size_t(n[2]);
        QByteArray z(4, 0); qToBigEndian(quint32(N * 4), z.data()); z.append(b.constData() + head, b.size() - head); // as qUncompress wants it
        const QByteArray d = qUncompress(z);
        if (size_t(d.size()) != N * 4) continue;
        k.at.resize(N * 4);
        for (size_t c = 0; c < 4; ++c) { const auto* p = reinterpret_cast<const uchar*>(d.constData()) + c * N; uchar v = 0; for (size_t j = 0; j < N; ++j) { v = j % size_t(n[0]) ? uchar(v + p[j]) : p[j]; k.at[j * 4 + c] = v; } }
        const QByteArray far = g.readAll();
        qint32 m[2] = {}; if (far.size() > 12) std::memcpy(m, far.constData() + 4, 8);
        if (!far.startsWith("DEP1") || std::min(m[0], m[1]) < 8 || std::max(m[0], m[1]) > 1024) continue;
        const size_t D = size_t(m[0]) * size_t(m[1]);
        QByteArray y(4, 0); qToBigEndian(quint32(D * 8), y.data()); y.append(far.constData() + 12, far.size() - 12);
        const QByteArray e = qUncompress(y);
        if (size_t(e.size()) != D * 8) continue;
        k.dw = m[0]; k.dh = m[1]; k.deep.resize(D * 4);
        for (size_t c = 0; c < 4; ++c) for (size_t j = 0; j < D; ++j) std::memcpy(&k.deep[j * 4 + c], e.constData() + (c * D + j) * 2, 2);
        r.all.push_back(std::move(k));
    }
    if (r.all.empty()) return r;
    // The fine billows: how far to the nearest of points strewn about, for three sizes, and smooth noise; it goes on without a seam.
    r.billows = billowed();
    r.pw = r.ph = 1; r.plumes = {128, 128, 128, 0}; // none, if the file is not there
    if (QFile f(folder + QStringLiteral("cloud/relief.plu")); f.open(QIODevice::ReadOnly)) {
        const QByteArray b = f.readAll();
        qint32 n[2] = {}; if (b.size() > 12) std::memcpy(n, b.constData() + 4, 8);
        if (b.startsWith("PLU1") && std::min(n[0], n[1]) > 8 && std::max(n[0], n[1]) <= 2048) {
            const size_t N = size_t(n[0]) * size_t(n[1]);
            QByteArray z(4, 0); qToBigEndian(quint32(N * 4), z.data()); z.append(b.constData() + 12, b.size() - 12);
            const QByteArray d = qUncompress(z);
            if (size_t(d.size()) == N * 4) { r.pw = n[0]; r.ph = n[1]; r.plumes.resize(N * 4); for (size_t c = 0; c < 4; ++c) { uchar v = 0; for (size_t j = 0; j < N; ++j) { const uchar p = uchar(d[qsizetype(c * N + j)]); v = j % size_t(n[0]) ? uchar(v + p) : p; r.plumes[j * 4 + c] = v; } } }
        }
    }
    const int P = kPuffs;
    r.puffs.resize(size_t(P) * P * P * 4);
    std::mt19937 rng(11);
    auto chance = [&] { return float(rng() >> 8) / 16777216.f; };
    const int cells[4] = {5, 10, 20, 12};
    for (size_t c = 0; c < 4; ++c) {
        const int C = cells[c];
        std::vector<std::array<float, 3>> at(size_t(C) * C * C);
        for (auto& a : at) a = {chance(), chance(), chance()};
        auto of = [&](int x, int y, int z) -> const std::array<float, 3>& { return at[size_t((z + C) % C) * C * C + size_t((y + C) % C) * C + size_t((x + C) % C)]; };
        for (int z = 0; z < P; ++z) for (int y = 0; y < P; ++y) for (int x = 0; x < P; ++x) {
            const float p[3] = {(float(x) + .5f) * C / P, (float(y) + .5f) * C / P, (float(z) + .5f) * C / P};
            const int X = int(p[0]), Y = int(p[1]), Z = int(p[2]);
            float v = 0;
            if (c < 3) {
                float best = 9;
                for (int k = -1; k < 2; ++k) for (int j = -1; j < 2; ++j) for (int i = -1; i < 2; ++i) { const auto& a = of(X + i, Y + j, Z + k); const float q[3] = {X + i + a[0] - p[0], Y + j + a[1] - p[1], Z + k + a[2] - p[2]}; best = std::min(best, q[0] * q[0] + q[1] * q[1] + q[2] * q[2]); }
                v = std::sqrt(best);
            } else {
                float f[3] = {p[0] - X, p[1] - Y, p[2] - Z}; for (float& a : f) a = a * a * (3 - 2 * a);
                for (int k = 0; k < 8; ++k) v += of(X + (k & 1), Y + (k >> 1 & 1), Z + (k >> 2))[0] * (k & 1 ? f[0] : 1 - f[0]) * (k & 2 ? f[1] : 1 - f[1]) * (k & 4 ? f[2] : 1 - f[2]);
            }
            r.puffs[(size_t(z) * P * P + size_t(y) * P + size_t(x)) * 4 + c] = uchar(std::clamp(v, 0.f, 1.f) * 255 + .5f);
        }
    }
    return r;
}

std::vector<Phoenix::Relief> Phoenix::readScans(const QString& folder)
{
    auto half = [](float v) { const qfloat16 h(v); uint16_t b; std::memcpy(&b, &h, 2); return b; };
    std::vector<Relief> all;
    for (int i = 0; i < 6; ++i) for (const char* more : {"", "2", "3"}) {
        const QString own = folder + QStringLiteral("cloud/%1%2.scn").arg(QLatin1String(Sculpt::name(i)), QLatin1String(more)); // measured again, finer, for the real clouds; those in scan/ belong to the versions before
        const QString again = folder + QStringLiteral("cloud/%1%2.front").arg(QLatin1String(Sculpt::name(i)), QLatin1String(more)); // formed again since (tools/nebula/cloud/legs6.py)
        QFile f(QFile::exists(again) ? again : QFile::exists(own) ? own : folder + QStringLiteral("scan/%1%2.scn").arg(QLatin1String(Sculpt::name(i)), QLatin1String(more)));
        if (!f.open(QIODevice::ReadOnly)) continue;
        const QByteArray b = f.readAll();
        const int head = 4 + 16 + 72;
        if (b.size() < head || !b.startsWith("SCN3")) continue;
        Relief r;
        r.which = i;
        qint32 n[4]; std::memcpy(n, b.constData() + 4, 16); std::memcpy(r.f, b.constData() + 20, 68); std::memcpy(&r.when, b.constData() + 88, 4);
        r.w = n[0]; r.h = n[1]; r.gw = n[2]; r.gh = n[3];
        if (r.w < 8 || r.h < 8 || r.w > 4096 || r.h > 4096 || r.gw < 2 || r.gh < 2 || r.gw > 64 || r.gh > 64) continue;
        const size_t N = size_t(r.w) * size_t(r.h), G = size_t(r.gw) * size_t(r.gh), tw = size_t(r.w / 2), th = size_t(r.h / 2), M = tw * th, want = N * 5 + M + G * 2;
        QByteArray z(4, 0); qToBigEndian(quint32(want), z.data()); z.append(b.constData() + head, b.size() - head); // as qUncompress wants it
        const QByteArray d = qUncompress(z);
        if (size_t(d.size()) != want) continue;
        const auto* p = reinterpret_cast<const uchar*>(d.constData());
        r.at.resize(N * 4);
        r.lo = 1e9f; r.hi = -1e9f;
        std::vector<float> sum(N);
        for (int k = 0; k < 2; ++k) for (int y = 0; y < r.h; ++y) {
            qint16 v = 0;
            for (int x = 0; x < r.w; ++x) { const size_t j = size_t(y) * size_t(r.w) + size_t(x); v = qint16(v + qFromLittleEndian<qint16>(p + (size_t(k) * N + j) * 2)); const float e = float(v) / 32767.f * r.f[k]; r.at[j * 4 + size_t(k)] = half(e); sum[j] += e; }
        }
        const std::vector<uint16_t> light = lampLight(p + N * 2, p + N * 5 + M, r.w, r.h, r.gw, r.gh, r.f[1], &r.f[5], kDeep[i]);
        for (size_t j = 0; j < N; ++j) { const uchar a = p[N * 4 + j]; r.at[j * 4] = half(sum[j]); r.at[j * 4 + 1] = light[j * 2]; r.at[j * 4 + 2] = half(float(a) / 255.f); r.at[j * 4 + 3] = light[j * 2 + 1]; if (a > 4) { r.lo = std::min(r.lo, sum[j]); r.hi = std::max(r.hi, sum[j]); } }
        if (QFile::exists(own)) lightOn(r.at, r.w, r.h);
        r.gw = int(tw); r.gh = int(th);
        r.lamps.resize(M * 4);
        for (size_t j = 0; j < M; ++j) { r.lamps[j * 4] = p[N * 5 + j]; r.lamps[j * 4 + 3] = 0; }
        const QString lit2 = folder + QStringLiteral("cloud/%1.light").arg(QLatin1String(Sculpt::name(i))); // the same, and where it holds the whole way (legs6.py)
        QFile g(QFile::exists(lit2) ? lit2 : folder + QStringLiteral("cloud/%1.lit").arg(QLatin1String(Sculpt::name(i)))); // how it was lit at the other of the two times (whole.py, light_pair.py): half as many points, each as the step from the one before it
        if (g.open(QIODevice::ReadOnly)) {
            const QByteArray l = g.readAll();
            qint32 s[2] = {}; if (l.size() > 12) std::memcpy(s, l.constData() + 4, 8);
            QByteArray q(4, 0); const size_t planes = l.startsWith("LIT2") ? 3 : 2; qToBigEndian(quint32(M * planes), q.data()); q.append(l.constData() + 12, std::max<qsizetype>(0, l.size() - 12));
            const QByteArray e = l.startsWith("LIT") && size_t(s[0]) == tw && size_t(s[1]) == th ? qUncompress(q) : QByteArray();
            if (size_t(e.size()) == M * 3) for (size_t y = 0; y < th; ++y) { uchar v = 0; for (size_t x = 0; x < tw; ++x) { v = uchar(v + uchar(e[qsizetype((2 * th + y) * tw + x)])); r.hold.push_back(v); } }
            if (size_t(e.size()) == M * planes) for (int k = 0; k < 2; ++k) for (size_t y = 0; y < th; ++y) {
                uchar v = 0;
                for (size_t x = 0; x < tw; ++x) { v = uchar(v + uchar(e[qsizetype((size_t(k) * th + y) * tw + x)])); const size_t j = (y * tw + x) * 4; r.lamps[j + 1 + size_t(k)] = uchar(std::clamp(std::pow(float(v) / 127.5f, kDeep[i]) * 127.5f + .5f, 0.f, 255.f)); r.lamps[j + 3] = uchar(r.hold.empty() ? 128 : 128 + r.hold[y * tw + x] * 127 / 255); }
            }
        }
        all.push_back(std::move(r));
    }
    return all;
}

bool Phoenix::pictures(QRhiResourceUpdateBatch* u)
{
    using B = QRhiShaderResourceBinding;
    const auto both = B::VertexStage | B::FragmentStage;
    if (state_ == 0) {
        state_ = 1;
        embers_.load(); embers_.waits = waits;
        if (!Body::load((folder_ + QStringLiteral("body.bin")).toLocal8Bit().toStdString())) { error = QStringLiteral("no ") + folder_ + QStringLiteral("body.bin"); state_ = 3; }
    }
    if (state_ == 3) return false;
    if (state_ == 1) {
        state_ = 2;
        bodies_ = std::async(std::launch::async, [] { return std::array<Figures::Mesh, 2>{Figures::couple(), Figures::light()}; });
        std::vector<std::promise<Sculpt>> each(Sculpt::Many);
        for (auto& p : each) coming_.push_back(p.get_future());
        for (int i = 0; i < Sculpt::Many; ++i) if (QFile::exists(folder_ + QStringLiteral("scan/%1.scn").arg(QLatin1String(Sculpt::name(i))))) scanned_ |= 1u << i;
        for (int i = 0; i < 6; ++i) if (QFile::exists(folder_ + QStringLiteral("cloud/%1.cld").arg(QLatin1String(Sculpt::name(i))))) scanned_ |= 1u << i;
        if (scanned_ & (1u << Sculpt::Gate)) scanned_ |= 1u << Sculpt::Sitter; // measured together with the gate
        for (int i = 0; i < 6; ++i) if (QFile::exists(folder_ + QStringLiteral("scan/%1.trn").arg(QLatin1String(Sculpt::name(i))))) turning_ |= 1u << i;
        scanned_ |= turning_;
        if (turning_ & (1u << Sculpt::Gate)) scanned_ |= 1u << Sculpt::Sitter;
        reading_ = std::async(std::launch::async, [folder = folder_] { return readScans(folder); });
        blocksComing_ = std::async(std::launch::async, [folder = folder_] { return readBlocks(folder); });
        turnsComing_ = std::async(std::launch::async, [folder = folder_] { return readTurns(folder); });
        std::thread([each = std::move(each), done = scanned_]() mutable { const QByteArray only = qgetenv("ATOM_STATUE"); for (int i = 0; i < Sculpt::Many; ++i) each[size_t(i)].set_value(!(done & (1u << i)) && (only.isEmpty() || i == only.toInt() || i == Sculpt::with(only.toInt())) ? Sculpt::make(i) : Sculpt::make(Sculpt::Sitter, 3e4f)); }).detach();
        block_.resize(Sculpt::Many); cutSrb_.resize(Sculpt::Many); pic_.resize(Sculpt::Many * 2);
        eyeU_.reset(rhi_->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, 48)); eyeU_->create();
        eyeSrb_.reset(rhi_->newShaderResourceBindings());
        eyeSrb_->setBindings({B::uniformBuffer(0, both, u_.get()), B::sampledTexture(1, both, pose_.get(), near_.get()), B::uniformBuffer(2, B::FragmentStage, eyeU_.get())});
        eyeSrb_->create();
        for (auto& c : cutU_) { c.reset(rhi_->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, 144)); c->create(); }
        wispB_.resize(Sculpt::Many); wispN_.resize(Sculpt::Many);
        round_.reset(rhi_->newSampler(QRhiSampler::Linear, QRhiSampler::Linear, QRhiSampler::None, QRhiSampler::Repeat, QRhiSampler::Repeat, QRhiSampler::Repeat)); round_->create();
        // Between its points, which are pure chance, this is smooth noise.
        const int N = 64;
        noise_.reset(rhi_->newTexture(QRhiTexture::RGBA8, N, N, N, 1, QRhiTexture::ThreeDimensional)); noise_->create();
        std::mt19937 rng(5);
        std::vector<QRhiTextureUploadEntry> slices;
        for (int z = 0; z < N; ++z) { QByteArray b(N * N * 4, 0); for (char& c : b) c = char(rng() >> 24); QRhiTextureSubresourceUploadDescription d(b); d.setDataStride(N * 4); slices.push_back({z, 0, d}); }
        QRhiTextureUploadDescription d; d.setEntries(slices.begin(), slices.end());
        u->uploadTexture(noise_.get(), d);
    }
    if (!bodiesThere_ && bodies_.valid() && (waits || bodies_.wait_for(std::chrono::seconds(0)) == std::future_status::ready)) {
        const auto two = bodies_.get();
        for (size_t i = 0; i < 2; ++i) {
            const auto& m = two[i];
            bodyB_[i].reset(rhi_->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer, quint32(m.corner.size() * sizeof(Figures::Corner))));
            bodyI_[i].reset(rhi_->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::IndexBuffer, quint32(m.index.size() * 4)));
            if (!bodyB_[i]->create() || !bodyI_[i]->create()) { error = QStringLiteral("no room for the phoenix's beginning"); return false; }
            u->uploadStaticBuffer(bodyB_[i].get(), m.corner.data());
            u->uploadStaticBuffer(bodyI_[i].get(), m.index.data());
            bodyN_[i] = quint32(m.index.size());
            if (!m.before.empty()) {
                beforeB_.reset(rhi_->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer, quint32(m.before.size() * sizeof(Figures::Corner))));
                if (!beforeB_->create()) { error = QStringLiteral("no room for the phoenix's beginning"); return false; }
                u->uploadStaticBuffer(beforeB_.get(), m.before.data());
            }
            bodySrb_[i].reset(rhi_->newShaderResourceBindings());
            bodySrb_[i]->setBindings({B::uniformBuffer(0, both, u_.get()), B::sampledTexture(1, both, pose_.get(), near_.get()), B::uniformBuffer(2, both, dawnU_[i].get())});
            bodySrb_[i]->create();
        }
        bodiesThere_ = true;
    }
    if (turnsComing_.valid() && (waits || turnsComing_.wait_for(std::chrono::seconds(0)) == std::future_status::ready)) for (Turn& t : turnsComing_.get()) { turns_.emplace_back(); turns_.back().d = std::move(t); }
    for (Turning& s : turns_) while (!s.ready) { // one second of one of them in a picture: each is some 13 MB
        const size_t i = s.pic.size(), many = s.d.look.size();
        if (i < many) {
            Look& k = s.d.look[i];
            Own<QRhiTexture> p(rhi_->newTexture(QRhiTexture::RGBA16F, QSize(k.w, k.h), 1, QRhiTexture::MipMapped | QRhiTexture::UsedWithGenerateMips));
            if (!p->create()) { error = QStringLiteral("no room for the phoenix's sculptures"); return false; }
            u->uploadTexture(p.get(), QRhiTextureUploadDescription({0, 0, QRhiTextureSubresourceUploadDescription(k.at.data(), quint32(k.at.size() * 2))}));
            u->generateMips(p.get());
            s.pic.push_back(std::move(p));
            if (i + 1 < many) {
                Own<QRhiTexture> w(rhi_->newTexture(QRhiTexture::RGBA16F, QSize(kWay, kWay)));
                if (!w->create()) { error = QStringLiteral("no room for the phoenix's sculptures"); return false; }
                u->uploadTexture(w.get(), QRhiTextureUploadDescription({0, 0, QRhiTextureSubresourceUploadDescription(k.way.data(), quint32(k.way.size() * 2))}));
                s.way.push_back(std::move(w));
            }
            k.at = {}; k.way = {};
        } else {
            s.u.reset(rhi_->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, 208));
            if (!s.u->create()) { error = QStringLiteral("no room for the phoenix's sculptures"); return false; }
            for (size_t j = 0; j + 1 < many; ++j) {
                Own<QRhiShaderResourceBindings> b(rhi_->newShaderResourceBindings());
                b->setBindings({B::uniformBuffer(0, both, u_.get()), B::sampledTexture(1, both, pose_.get(), near_.get()), B::uniformBuffer(2, both, s.u.get()), B::sampledTexture(3, B::FragmentStage, s.pic[j].get(), mips_.get()), B::sampledTexture(4, B::FragmentStage, s.pic[j + 1].get(), mips_.get()), B::sampledTexture(5, B::FragmentStage, noise_.get(), round_.get()), B::sampledTexture(6, B::FragmentStage, s.way[j].get(), linear_.get())});
                b->create();
                s.srb.push_back(std::move(b));
            }
            s.ready = true;
        }
        if (!waits) return true;
    }
    if (reading_.valid() && (waits || reading_.wait_for(std::chrono::seconds(0)) == std::future_status::ready)) read_ = reading_.get();
    {
        while (!read_.empty()) { // each is some 25 MB
            const Relief r = std::move(read_.front());
            read_.erase(read_.begin()); // in their order: a second look lies over the first
            Scan s;
            s.which = r.which; s.h = r.h; s.aspect = float(r.w) / float(r.h); s.lo = r.lo; s.hi = r.hi; s.when = r.when; std::copy(std::begin(r.f), std::end(r.f), s.f);
            s.pic.reset(rhi_->newTexture(QRhiTexture::RGBA16F, QSize(r.w, r.h), 1, QRhiTexture::MipMapped | QRhiTexture::UsedWithGenerateMips));
            s.lamps.reset(rhi_->newTexture(QRhiTexture::RGBA8, QSize(r.gw, r.gh), 1, QRhiTexture::MipMapped | QRhiTexture::UsedWithGenerateMips));
            s.u.reset(rhi_->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, 144));
            if (!s.pic->create() || !s.lamps->create() || !s.u->create()) { error = QStringLiteral("no room for the phoenix's sculptures"); return false; }
            u->uploadTexture(s.pic.get(), QRhiTextureUploadDescription({0, 0, QRhiTextureSubresourceUploadDescription(r.at.data(), quint32(r.at.size() * 2))}));
            u->generateMips(s.pic.get());
            u->uploadTexture(s.lamps.get(), QRhiTextureUploadDescription({0, 0, QRhiTextureSubresourceUploadDescription(r.lamps.data(), quint32(r.lamps.size()))}));
            u->generateMips(s.lamps.get());
            s.srb.reset(rhi_->newShaderResourceBindings());
            s.srb->setBindings({B::uniformBuffer(0, both, u_.get()), B::sampledTexture(1, both, pose_.get(), near_.get()), B::uniformBuffer(2, both, s.u.get()), B::sampledTexture(3, B::FragmentStage, s.pic.get(), mips_.get()), B::sampledTexture(4, B::FragmentStage, s.lamps.get(), mips_.get()), B::sampledTexture(5, B::FragmentStage, noise_.get(), round_.get())});
            s.srb->create();
            scans_.push_back(std::move(s));
            if (!waits) return true;
        }
    }
    if (!reading_.valid() && read_.empty() && blocksComing_.valid() && (waits || blocksComing_.wait_for(std::chrono::seconds(0)) == std::future_status::ready)) {
        blocks_ = blocksComing_.get();
        std::reverse(blocks_.all.begin(), blocks_.all.end()); // the first is taken from the end
        if (!blocks_.all.empty()) {
            puffs_.reset(rhi_->newTexture(QRhiTexture::RGBA8, kPuffs, kPuffs, kPuffs, 1, QRhiTexture::ThreeDimensional));
            if (!puffs_->create()) { error = QStringLiteral("no room for the phoenix's clouds"); return false; }
            std::vector<QRhiTextureUploadEntry> slices;
            const int one = kPuffs * kPuffs * 4;
            for (int z = 0; z < kPuffs; ++z) { QRhiTextureSubresourceUploadDescription d(blocks_.puffs.data() + size_t(z) * size_t(one), quint32(one)); d.setDataStride(kPuffs * 4); slices.push_back({z, 0, d}); }
            QRhiTextureUploadDescription d; d.setEntries(slices.begin(), slices.end());
            u->uploadTexture(puffs_.get(), d);
            blocks_.puffs = {};
            {
                const int B2 = kBillows, layer = B2 * B2 * 4;
                billows_.reset(rhi_->newTexture(QRhiTexture::RGBA8, B2, B2, B2, 1, QRhiTexture::ThreeDimensional | QRhiTexture::MipMapped | QRhiTexture::UsedWithGenerateMips));
                tiled_.reset(rhi_->newSampler(QRhiSampler::Linear, QRhiSampler::Linear, QRhiSampler::Linear, QRhiSampler::Repeat, QRhiSampler::Repeat, QRhiSampler::Repeat));
                if (!billows_->create() || !tiled_->create()) { error = QStringLiteral("no room for the phoenix's clouds"); return false; }
                std::vector<QRhiTextureUploadEntry> parts;
                for (int z = 0; z < B2; ++z) { QRhiTextureSubresourceUploadDescription q(blocks_.billows.data() + size_t(z) * size_t(layer), quint32(layer)); q.setDataStride(B2 * 4); parts.push_back({z, 0, q}); }
                QRhiTextureUploadDescription all; all.setEntries(parts.begin(), parts.end());
                u->uploadTexture(billows_.get(), all);
                u->generateMips(billows_.get());
                blocks_.billows = {};
                plumes_.reset(rhi_->newTexture(QRhiTexture::RGBA8, QSize(blocks_.pw, blocks_.ph), 1, QRhiTexture::MipMapped | QRhiTexture::UsedWithGenerateMips));
                if (!plumes_->create()) { error = QStringLiteral("no room for the phoenix's clouds"); return false; }
                QRhiTextureSubresourceUploadDescription q(blocks_.plumes.data(), quint32(blocks_.plumes.size())); q.setDataStride(quint32(blocks_.pw) * 4);
                u->uploadTexture(plumes_.get(), QRhiTextureUploadDescription({0, 0, q}));
                u->generateMips(plumes_.get());
                blocks_.plumes = {};
            }
            if (!waits) return true;
        }
    }
    while (!blocks_.all.empty()) { // each is some 25 MB: one in a picture
        const Block b = std::move(blocks_.all.back());
        blocks_.all.pop_back();
        Volume v;
        v.which = b.which;  v.cell = (b.hi[1] - b.lo[1]) / float(b.n[1]); std::copy(b.lo, b.lo + 3, v.lo); std::copy(b.hi, b.hi + 3, v.hi); std::copy(b.look, b.look + 4, v.look);
        v.pic.reset(rhi_->newTexture(QRhiTexture::RGBA8, b.n[0], b.n[1], b.n[2], 1, QRhiTexture::ThreeDimensional));
        v.u.reset(rhi_->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, 192));
        v.deep.reset(rhi_->newTexture(QRhiTexture::RGBA16F, QSize(b.dw, b.dh)));
        if (!v.pic->create() || !v.u->create() || !v.deep->create()) { error = QStringLiteral("no room for the phoenix's clouds"); return false; }
        std::vector<QRhiTextureUploadEntry> slices;
        const int one = b.n[0] * b.n[1] * 4;
        for (int z = 0; z < b.n[2]; ++z) { QRhiTextureSubresourceUploadDescription d(b.at.data() + size_t(z) * size_t(one), quint32(one)); d.setDataStride(quint32(b.n[0]) * 4); slices.push_back({z, 0, d}); }
        QRhiTextureUploadDescription d; d.setEntries(slices.begin(), slices.end());
        u->uploadTexture(v.pic.get(), d);
        { QRhiTextureSubresourceUploadDescription e(b.deep.data(), quint32(b.deep.size() * 2)); e.setDataStride(quint32(b.dw) * 8); u->uploadTexture(v.deep.get(), QRhiTextureUploadDescription({0, 0, e})); }
        const Scan* front = nullptr;
        for (const Scan& s : scans_) if (s.which == b.which && !front) front = &s;
        if (!front) continue; // its body without its face is nothing
        v.high = front->h; v.when = front->when; v.aspect = front->aspect;
        { // the room it fills, and when we have passed the last of it
            double c[3], grow; v.stood(c, &grow);
            float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
            const int h = b.dh;
            for (int y = 0; y < h; ++y) for (int x = 0; x < b.dw; ++x) {
                const double X = ((x + .5) / b.dw - .5) * double(v.aspect), Y = .5 - (y + .5) / h, m = .05;
                if (X < double(b.lo[0]) - m || X > double(b.hi[0]) + m || Y < double(b.lo[1]) - m || Y > double(b.hi[1]) + m) continue;
                qfloat16 e; std::memcpy(&e, &b.deep[size_t(y * b.dw + x) * 4], 2); const double far = double(float(e)), large = 1 - far / c[2];
                for (const float w : {b.lo[2], b.hi[2]}) for (const double side : {-m, m}) { const double z = far + large * double(w), k = (c[2] - z) / c[2], p[3] = {c[0] + (X + side - c[0]) * k, c[1] + (Y + side - c[1]) * k, z}; for (int i = 0; i < 3; ++i) { lo[i] = std::min(lo[i], float(p[i])); hi[i] = std::max(hi[i], float(p[i])); } }
            }
            std::copy(lo, lo + 3, v.all); std::copy(hi, hi + 3, v.all + 3);
            v.until = flown(v.which).crossing - double(lo[2]) / (grow * kFocal / (.405 * path3D[v.which].scale));
        }
        v.srb.reset(rhi_->newShaderResourceBindings());
        v.srb->setBindings({B::uniformBuffer(0, both, u_.get()), B::sampledTexture(1, both, pose_.get(), near_.get()), B::uniformBuffer(2, both, v.u.get()), B::sampledTexture(3, B::FragmentStage, v.pic.get(), linear_.get()), B::sampledTexture(4, B::FragmentStage, puffs_.get(), round_.get()), B::sampledTexture(5, B::FragmentStage, front->pic.get(), mips_.get()), B::sampledTexture(6, B::FragmentStage, front->lamps.get(), mips_.get()), B::sampledTexture(7, B::FragmentStage, v.deep.get(), linear_.get()), B::sampledTexture(8, B::FragmentStage, billows_.get(), tiled_.get()), B::sampledTexture(9, B::FragmentStage, plumes_.get(), mips_.get())});
        v.srb->create();
        volumes_.push_back(std::move(v));
        if (!waits) return true;
    }
    for (size_t i = 0; i < coming_.size(); ++i) {
        if (!coming_[i].valid() || (!waits && coming_[i].wait_for(std::chrono::seconds(0)) != std::future_status::ready)) continue;
        const Sculpt s = coming_[i].get();
        if (qEnvironmentVariableIsSet("ATOM_SCULPTS")) { int kinds[6] = {}; for (const auto& w : s.wisp) ++kinds[std::min(5, int(w.h[3] + .5f))]; qInfo("sculpture %d: %d x %d x %d, light %d x %d x %d, box %.2f %.2f %.2f .. %.2f %.2f %.2f, threads %d heads %d sparks %d fleece %d bands %d+%d", int(i), s.n[0], s.n[1], s.n[2], s.m[0], s.m[1], s.m[2], s.lo[0], s.lo[1], s.lo[2], s.hi[0], s.hi[1], s.hi[2], kinds[0], kinds[1], kinds[2], kinds[3], kinds[4], kinds[5]); }
        auto block = [&](QRhiTexture::Format f, const int* n, const void* from, int bytes) {
            Own<QRhiTexture> t(rhi_->newTexture(f, n[0], n[1], n[2], 1, QRhiTexture::ThreeDimensional));
            if (!t->create()) { error = QStringLiteral("no room for the phoenix's sculptures"); return t; }
            std::vector<QRhiTextureUploadEntry> slices;
            const quint32 one = quint32(n[0] * n[1] * bytes);
            for (int z = 0; z < n[2]; ++z) { QRhiTextureSubresourceUploadDescription d(static_cast<const char*>(from) + size_t(z) * one, one); d.setDataStride(quint32(n[0] * bytes)); slices.push_back({z, 0, d}); }
            QRhiTextureUploadDescription d; d.setEntries(slices.begin(), slices.end());
            u->uploadTexture(t.get(), d);
            return t;
        };
        pic_[i * 2] = block(QRhiTexture::R16F, s.n, s.away.data(), 2);
        pic_[i * 2 + 1] = block(QRhiTexture::RGBA8, s.m, s.light.data(), 4);
        block_[i] = {s.lo[0], s.lo[1], s.lo[2], s.hi[0], s.hi[1], s.hi[2]};
        if (!s.wisp.empty()) {
            const quint32 bytes = quint32(s.wisp.size() * sizeof(Sculpt::Wisp));
            wispB_[i].reset(rhi_->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer, bytes)); wispB_[i]->create();
            u->uploadStaticBuffer(wispB_[i].get(), 0, bytes, s.wisp.data());
            wispN_[i] = {quint32(s.behind), quint32(s.wisp.size())};
        }
        auto& b = cutSrb_[i];
        b.reset(rhi_->newShaderResourceBindings());
        b->setBindings({B::uniformBuffer(0, both, u_.get()), B::sampledTexture(1, both, pose_.get(), near_.get()), B::uniformBuffer(2, both, cutU_[i >= Sculpt::Walker].get()), B::sampledTexture(3, B::FragmentStage, pic_[i * 2].get(), linear_.get()), B::sampledTexture(4, B::FragmentStage, pic_[i * 2 + 1].get(), linear_.get()), B::sampledTexture(5, B::FragmentStage, noise_.get(), round_.get())});
        b->create();
        if (!waits) break; // one in a picture: each is some 30 MB
    }
    return true;
}

void Phoenix::resize(const QSize& inner, const QSize& out)
{
    out_ = out;
    if (!rhi_ || !flySrb_ || inner.isEmpty() || (inner == inner_ && hdrRt_)) return;
    inner_ = inner;
    hdrRt_.reset(); // made again when it is needed (prepare): nobody pays for it while other songs play
}

void Phoenix::prepare(QRhiCommandBuffer* cb, QRhiResourceUpdateBatch*& u, double t, float fade, const Output& out, float alpha)
{
    drawn_ = false;
    if (!rhi_ || !flySrb_ || inner_.isEmpty()) return;
    if (!u) u = rhi_->nextResourceUpdateBatch();
    if (!uploaded_) {
        uploaded_ = true;
        u->uploadStaticBuffer(featherB_.get(), bird_.feathers().data());
        quint16 piece[144]; // the corners of a feather's 24 pieces (6 to each, ph_feather.vert): those two pieces share are worked out once
        for (int k = 0; k < 24; ++k) { const int own[6] = {0, 6, 11, 0, 11, 5}; for (int c = 0; c < 6; ++c) piece[k * 6 + c] = quint16(k * 6 + own[c]); }
        u->uploadStaticBuffer(featherI_.get(), piece);
        u->uploadStaticBuffer(skinB_.get(), bird_.skin().data());
        u->uploadStaticBuffer(plumeB_.get(), dawn_.plumes().data());
        u->uploadStaticBuffer(skinI_.get(), bird_.index().data());
        QRhiTextureSubresourceUploadDescription d(table_.data(), quint32(table_.size() * 4));
        u->uploadTexture(pose_.get(), QRhiTextureUploadDescription({0, 0, d}));
    }
    if (!pictures(u)) return;
    using B = QRhiShaderResourceBinding;
    if (!hdrRt_) {
        const int want = wanted_ > 0 ? wanted_ : inner_.width() * inner_.height() < 4500000 ? 4 : 2;
        int samples = 1;
        for (int n : rhi_->supportedSampleCounts()) if (n <= want) samples = std::max(samples, n);
        depth_.reset(rhi_->newRenderBuffer(QRhiRenderBuffer::DepthStencil, inner_, samples)); depth_->create();
        hdr_.reset(rhi_->newTexture(QRhiTexture::RGBA16F, inner_, 1, QRhiTexture::RenderTarget)); hdr_->create();
        QRhiColorAttachment colour(hdr_.get());
        many_.reset();
        if (samples > 1) {
            many_.reset(rhi_->newRenderBuffer(QRhiRenderBuffer::Color, inner_, samples, {}, QRhiTexture::RGBA16F)); many_->create();
            colour = QRhiColorAttachment(many_.get());
            colour.setResolveTexture(hdr_.get());
        }
        QRhiTextureRenderTargetDescription d(colour);
        d.setDepthStencilBuffer(depth_.get());
        hdrRt_.reset(rhi_->newTextureRenderTarget(d));
        hdrRp_.reset(hdrRt_->newCompatibleRenderPassDescriptor());
        hdrRt_->setRenderPassDescriptor(hdrRp_.get());
        if (!hdrRt_->create()) { error = QStringLiteral("no room for the phoenix's picture"); return; }
        birdRt_.reset(); flatRt_.reset(); bird1_.reset(); overP_.reset();
        if (samples > 1) {
            bird1_.reset(rhi_->newTexture(QRhiTexture::RGBA16F, inner_, 1, QRhiTexture::RenderTarget)); bird1_->create();
            QRhiColorAttachment alone(many_.get()); alone.setResolveTexture(bird1_.get());
            QRhiTextureRenderTargetDescription a(alone); a.setDepthStencilBuffer(depth_.get());
            birdRt_.reset(rhi_->newTextureRenderTarget(a)); birdRt_->setRenderPassDescriptor(hdrRp_.get());
            flatRt_.reset(rhi_->newTextureRenderTarget(QRhiTextureRenderTargetDescription(QRhiColorAttachment(hdr_.get()))));
            flatRp_.reset(flatRt_->newCompatibleRenderPassDescriptor()); flatRt_->setRenderPassDescriptor(flatRp_.get());
            if (!birdRt_->create() || !flatRt_->create()) { error = QStringLiteral("no room for the phoenix's picture"); return; }
        }
        discs.make(rhi_, hdrRp_.get(), samples, flatRt_ ? flatRp_.get() : nullptr);
        heaven_.reset(rhi_->newTexture(QRhiTexture::RGBA16F, inner_, 1, QRhiTexture::RenderTarget)); heaven_->create();
        heavenRt_.reset(rhi_->newTextureRenderTarget(QRhiTextureRenderTargetDescription(QRhiColorAttachment(heaven_.get()))));
        heavenRp_.reset(heavenRt_->newCompatibleRenderPassDescriptor());
        heavenRt_->setRenderPassDescriptor(heavenRp_.get());
        if (!heavenRt_->create()) { error = QStringLiteral("no room for the phoenix's sky"); return; }
        heavenFor_ = {};
        {
            const int rows = std::min(1080, inner_.height());
            const QSize size(std::max(2, rows * inner_.width() / std::max(1, inner_.height())), rows);
            far_.reset(rhi_->newTexture(QRhiTexture::R32F, size, 1, QRhiTexture::RenderTarget)); far_->create();
            farDepth_.reset(rhi_->newRenderBuffer(QRhiRenderBuffer::DepthStencil, size)); farDepth_->create();
            QRhiTextureRenderTargetDescription fd(QRhiColorAttachment(far_.get()));
            fd.setDepthStencilBuffer(farDepth_.get());
            farRt_.reset(rhi_->newTextureRenderTarget(fd));
            farRp_.reset(farRt_->newCompatibleRenderPassDescriptor());
            farRt_->setRenderPassDescriptor(farRp_.get());
            if (!farRt_->create()) { error = QStringLiteral("no room for how far the phoenix is"); return; }
            if (!embers_.resize(inner_, far_.get())) { error = embers_.error; return; }
        }
        skySrb_.reset(rhi_->newShaderResourceBindings());
        skySrb_->setBindings({B::uniformBuffer(0, B::VertexStage | B::FragmentStage, u_.get()), B::sampledTexture(1, B::VertexStage | B::FragmentStage, pose_.get(), near_.get()), B::sampledTexture(2, B::FragmentStage, heaven_.get(), near_.get()), B::sampledTexture(3, B::FragmentStage, embers_.stars(), linear_.get())});
        skySrb_->create();
        const int tall = scanned_ ? std::min(1728, inner_.height() * 4 / 5) : std::min(1080, std::max(720, inner_.height() / 2)); // the clouds are soft: at this size nothing of them is lost (2026-12-31)
        cloud_.reset(rhi_->newTexture(QRhiTexture::RGBA16F, QSize(std::max(2, tall * inner_.width() / std::max(1, inner_.height())), tall), 1, QRhiTexture::RenderTarget | QRhiTexture::MipMapped | QRhiTexture::UsedWithGenerateMips)); cloud_->create();
        cloudRt_.reset(rhi_->newTextureRenderTarget(QRhiTextureRenderTargetDescription(QRhiColorAttachment(cloud_.get()))));
        cloudRp_.reset(cloudRt_->newCompatibleRenderPassDescriptor());
        cloudRt_->setRenderPassDescriptor(cloudRp_.get());
        if (!cloudRt_->create()) { error = QStringLiteral("no room for the phoenix's sculptures"); return; }
        laySrb_.reset(rhi_->newShaderResourceBindings());
        laySrb_->setBindings({B::uniformBuffer(0, B::VertexStage | B::FragmentStage, u_.get()), B::sampledTexture(1, B::VertexStage | B::FragmentStage, pose_.get(), near_.get()), B::sampledTexture(2, B::FragmentStage, cloud_.get(), mips_.get()), B::uniformBuffer(3, B::FragmentStage, cutU_[0].get())});
        laySrb_->create();
        roughSrb_.reset(rhi_->newShaderResourceBindings()); // what the pipeline is made for; the textures come with each sculpture
        roughSrb_->setBindings({B::uniformBuffer(0, B::VertexStage | B::FragmentStage, u_.get()), B::sampledTexture(1, B::VertexStage | B::FragmentStage, pose_.get(), near_.get()), B::uniformBuffer(2, B::VertexStage | B::FragmentStage, cutU_[0].get()), B::sampledTexture(3, B::FragmentStage, noise_.get(), linear_.get()), B::sampledTexture(4, B::FragmentStage, noise_.get(), linear_.get()), B::sampledTexture(5, B::FragmentStage, noise_.get(), round_.get())});
        roughSrb_->create();
        mip_.clear(); mipRt_.clear(); downU_.clear(); upU_.clear(); downSrb_.clear(); upSrb_.clear();
        int a = inner_.width(), b = inner_.height();
        for (int i = 0; i < 8 && b > 12; ++i) {
            a = std::max(2, a >> 1); b = std::max(2, b >> 1);
            mip_.emplace_back(rhi_->newTexture(QRhiTexture::RGBA16F, QSize(a, b), 1, QRhiTexture::RenderTarget)); mip_.back()->create();
            mipRt_.emplace_back(rhi_->newTextureRenderTarget(QRhiTextureRenderTargetDescription(QRhiColorAttachment(mip_.back().get())), QRhiTextureRenderTarget::PreserveColorContents));
            if (!mipRp_) mipRp_.reset(mipRt_.back()->newCompatibleRenderPassDescriptor());
            mipRt_.back()->setRenderPassDescriptor(mipRp_.get());
            mipRt_.back()->create();
        }
        for (size_t i = 0; i < mip_.size(); ++i) {
            downU_.emplace_back(rhi_->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, 16)); downU_.back()->create();
            upU_.emplace_back(rhi_->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, 16)); upU_.back()->create();
            downSrb_.emplace_back(rhi_->newShaderResourceBindings());
            downSrb_.back()->setBindings({B::uniformBuffer(0, B::FragmentStage, downU_.back().get()), B::sampledTexture(1, B::FragmentStage, i == 0 ? hdr_.get() : mip_[i - 1].get(), linear_.get())});
            downSrb_.back()->create();
            upSrb_.emplace_back(rhi_->newShaderResourceBindings());
            upSrb_.back()->setBindings({B::uniformBuffer(0, B::FragmentStage, upU_.back().get()), B::sampledTexture(1, B::FragmentStage, mip_[i].get(), linear_.get())});
            upSrb_.back()->create();
        }
        finalSrb_.reset(rhi_->newShaderResourceBindings());
        finalSrb_->setBindings({B::uniformBuffer(0, B::FragmentStage, finalU_.get()), B::sampledTexture(1, B::FragmentStage, hdr_.get(), linear_.get()), B::sampledTexture(2, B::FragmentStage, mip_[0].get(), linear_.get())});
        finalSrb_->create();

        QRhiGraphicsPipeline::TargetBlend add, lay, over, none;
        none.colorWrite = {};
        add.enable = lay.enable = over.enable = true;
        add.srcColor = add.dstColor = add.srcAlpha = add.dstAlpha = QRhiGraphicsPipeline::One;
        lay.srcColor = lay.srcAlpha = QRhiGraphicsPipeline::One; lay.dstColor = lay.dstAlpha = QRhiGraphicsPipeline::OneMinusSrcAlpha;
        over.srcColor = QRhiGraphicsPipeline::SrcAlpha; over.dstColor = QRhiGraphicsPipeline::OneMinusSrcAlpha; over.srcAlpha = QRhiGraphicsPipeline::One; over.dstAlpha = QRhiGraphicsPipeline::OneMinusSrcAlpha;
        auto make = [&](Own<QRhiGraphicsPipeline>& p, const char* vert, const char* frag, QRhiShaderResourceBindings* srb, QRhiRenderPassDescriptor* rp, int n, const QRhiGraphicsPipeline::TargetBlend* blend, bool test, bool write, bool grain = false, const QRhiVertexInputLayout* from = nullptr) {
            p.reset(rhi_->newGraphicsPipeline());
            p->setShaderStages({{QRhiShaderStage::Vertex, shader(vert)}, {QRhiShaderStage::Fragment, shader(frag)}});
            if (blend) p->setTargetBlends({*blend});
            // Each particle is one instanced strip, four transforms instead of six.
            if ((test && !write) || (grain && rp == cloudRp_.get())) p->setTopology(QRhiGraphicsPipeline::TriangleStrip);
            p->setSampleCount(n);
            p->setDepthTest(test); p->setDepthWrite(write); p->setDepthOp(QRhiGraphicsPipeline::LessOrEqual);
            if (from) p->setVertexInputLayout(*from);
            else if (write) {
                QRhiVertexInputLayout l;
                l.setBindings({QRhiVertexInputBinding(64, QRhiVertexInputBinding::PerInstance)});
                l.setAttributes({{0, 0, QRhiVertexInputAttribute::Float4, 0}, {0, 1, QRhiVertexInputAttribute::Float4, 16}, {0, 2, QRhiVertexInputAttribute::Float4, 32}, {0, 3, QRhiVertexInputAttribute::Float4, 48}});
                p->setVertexInputLayout(l);
            }
            if (grain && rp == cloudRp_.get()) { // Sculpt::Wisp
                QRhiVertexInputLayout l;
                l.setBindings({QRhiVertexInputBinding(sizeof(Sculpt::Wisp), QRhiVertexInputBinding::PerInstance)});
                l.setAttributes({{0, 0, QRhiVertexInputAttribute::Float4, 0}, {0, 1, QRhiVertexInputAttribute::Float4, 16}, {0, 2, QRhiVertexInputAttribute::Float4, 32}, {0, 3, QRhiVertexInputAttribute::Float4, 48}, {0, 4, QRhiVertexInputAttribute::Float4, 64}, {0, 5, QRhiVertexInputAttribute::Float4, 80}, {0, 6, QRhiVertexInputAttribute::Float4, 96}, {0, 7, QRhiVertexInputAttribute::Float4, 112}, {0, 8, QRhiVertexInputAttribute::Float4, 128}});
                p->setVertexInputLayout(l);
            } else if (grain) { // worked out before by a compute shader
                QRhiVertexInputLayout l;
                l.setBindings({QRhiVertexInputBinding(48, QRhiVertexInputBinding::PerInstance)});
                l.setAttributes({{0, 0, QRhiVertexInputAttribute::Float4, 0}, {0, 1, QRhiVertexInputAttribute::Float4, 16}, {0, 2, QRhiVertexInputAttribute::Float4, 32}});
                p->setVertexInputLayout(l);
            }
            p->setShaderResourceBindings(srb);
            p->setRenderPassDescriptor(rp);
            if (!p->create()) { error = QStringLiteral("the phoenix shader %1 failed").arg(QLatin1String(frag)); p.reset(); }
        };
        make(heavenP_, "full.vert", "ph_heaven.frag", flySrb_.get(), heavenRp_.get(), 1, nullptr, false, false);
        make(skyP_, "full.vert", "ph_sky.frag", skySrb_.get(), hdrRp_.get(), samples, nullptr, false, false);
        make(cutP_, "full.vert", "ph_cloud.frag", roughSrb_.get(), cloudRp_.get(), 1, &lay, false, false);
        make(scanP_, "full.vert", "ph_scan.frag", roughSrb_.get(), cloudRp_.get(), 1, &lay, false, false);
        if (!volumes_.empty()) make(volumeP_, "full.vert", "ph_volume.frag", volumes_.front().srb.get(), cloudRp_.get(), 1, &lay, false, false);
        turnSrb_.reset(rhi_->newShaderResourceBindings()); // what its pipeline is made for
        turnSrb_->setBindings({B::uniformBuffer(0, B::VertexStage | B::FragmentStage, u_.get()), B::sampledTexture(1, B::VertexStage | B::FragmentStage, pose_.get(), near_.get()), B::uniformBuffer(2, B::VertexStage | B::FragmentStage, cutU_[0].get()), B::sampledTexture(3, B::FragmentStage, cloud_.get(), linear_.get()), B::sampledTexture(4, B::FragmentStage, cloud_.get(), linear_.get()), B::sampledTexture(5, B::FragmentStage, noise_.get(), round_.get()), B::sampledTexture(6, B::FragmentStage, cloud_.get(), linear_.get())});
        turnSrb_->create();
        make(turnP_, "full.vert", "ph_turn.frag", turnSrb_.get(), cloudRp_.get(), 1, &lay, false, false);
        make(wispP_, "ph_wisp.vert", "ph_wisp.frag", roughSrb_.get(), cloudRp_.get(), 1, &lay, false, false, true);
        make(layP_, "full.vert", "ph_lay.frag", laySrb_.get(), hdrRp_.get(), samples, &lay, false, false);
        make(featherP_, "ph_feather.vert", "ph_feather.frag", flySrb_.get(), hdrRp_.get(), samples, nullptr, true, true);
        make(skinP_, "ph_skin.vert", "ph_skin.frag", flySrb_.get(), hdrRp_.get(), samples, nullptr, true, true);
        if (skinP_) {
            QRhiVertexInputLayout l;
            l.setBindings({QRhiVertexInputBinding(sizeof(Bird::Skin))});
            l.setAttributes({{0, 0, QRhiVertexInputAttribute::Float3, 0}, {0, 1, QRhiVertexInputAttribute::Float3, 12}, {0, 2, QRhiVertexInputAttribute::Float2, 24}, {0, 3, QRhiVertexInputAttribute::Float2, 32}});
            skinP_->setVertexInputLayout(l);
            if (!skinP_->create()) { error = QStringLiteral("the phoenix's skin failed"); skinP_.reset(); }
        }
        make(farP_[0], "ph_feather.vert", "em_deep.frag", flySrb_.get(), farRp_.get(), 1, nullptr, true, true);
        make(farP_[1], "ph_skin.vert", "em_deep2.frag", flySrb_.get(), farRp_.get(), 1, nullptr, true, true, false, nullptr);
        if (farP_[1]) {
            QRhiVertexInputLayout l;
            l.setBindings({QRhiVertexInputBinding(sizeof(Bird::Skin))});
            l.setAttributes({{0, 0, QRhiVertexInputAttribute::Float3, 0}, {0, 1, QRhiVertexInputAttribute::Float3, 12}, {0, 2, QRhiVertexInputAttribute::Float2, 24}, {0, 3, QRhiVertexInputAttribute::Float2, 32}});
            farP_[1]->setVertexInputLayout(l);
            if (!farP_[1]->create()) { error = QStringLiteral("the phoenix's skin failed"); farP_[1].reset(); }
        }
        if (flatRt_) {
            overSrb_.reset(rhi_->newShaderResourceBindings());
            overSrb_->setBindings({B::sampledTexture(1, B::FragmentStage, bird1_.get(), near_.get())}); overSrb_->create();
            make(skyFlat_, "full.vert", "ph_sky.frag", skySrb_.get(), flatRp_.get(), 1, nullptr, false, false);
            make(layFlat_, "full.vert", "ph_lay.frag", laySrb_.get(), flatRp_.get(), 1, &lay, false, false);
            make(featherZ_, "ph_feather.vert", "ph_feather_z.frag", flySrb_.get(), hdrRp_.get(), samples, &none, true, true);
            make(featherOnce_, "ph_feather.vert", "ph_feather.frag", flySrb_.get(), hdrRp_.get(), samples, nullptr, true, true);
            if (featherOnce_) { featherOnce_->setDepthWrite(false); if (!featherOnce_->create()) featherOnce_.reset(); }
            make(overP_, "full.vert", "ph_over.frag", overSrb_.get(), flatRp_.get(), 1, &lay, false, false);
        }
        if (!embers_.prepare(hdrRp_.get(), samples, flatRt_ ? flatRp_.get() : nullptr)) { error = embers_.error; return; }
        make(eyeP_, "full.vert", "ph_eye.frag", eyeSrb_.get(), hdrRp_.get(), samples, &lay, false, false);
        for (int i = 0; i < 2; ++i) { // the two; and the one of light, who has a second place for every corner
            using A = QRhiVertexInputAttribute;
            QRhiVertexInputLayout l;
            if (i) l.setBindings({QRhiVertexInputBinding(sizeof(Figures::Corner)), QRhiVertexInputBinding(sizeof(Figures::Corner))});
            else l.setBindings({QRhiVertexInputBinding(sizeof(Figures::Corner))});
            if (i) l.setAttributes({A(0, 0, A::Float4, 0), A(0, 1, A::Float4, 16), A(0, 2, A::Float4, 32), A(1, 3, A::Float4, 0), A(1, 4, A::Float4, 16)});
            else l.setAttributes({A(0, 0, A::Float4, 0), A(0, 1, A::Float4, 16), A(0, 2, A::Float4, 32)});
            make(i ? lightP_ : bodyP_, i ? "dw_light.vert" : "dw_body.vert", i ? "dw_light.frag" : "dw_body.frag", dawnSrb_.get(), hdrRp_.get(), samples, nullptr, true, true, false, &l);
        }
        make(plumeP_, "dw_plume.vert", "dw_plume.frag", dawnSrb_.get(), hdrRp_.get(), samples, nullptr, true, true);
        make(strandP_, "dw_strand.vert", "dw_strand.frag", dawnSrb_.get(), hdrRp_.get(), samples, &add, true, false);
        make(ribbonP_, "dw_strand.vert", "dw_ribbon.frag", dawnSrb_.get(), hdrRp_.get(), samples, &add, true, false);
        make(downP_, "full.vert", "film_down.frag", downSrb_[0].get(), mipRp_.get(), 1, nullptr, false, false);
        make(upP_, "full.vert", "film_up.frag", upSrb_[0].get(), mipRp_.get(), 1, &add, false, false);
        make(finalP_, "full.vert", "ph_final.frag", finalSrb_.get(), finalPass_, 1, &over, false, false);
    }
    if (!heavenP_ || !skyP_ || !layP_ || !cutP_ || !wispP_ || !featherP_ || !skinP_ || !eyeP_ || !plumeP_ || !bodyP_ || !lightP_ || !strandP_ || !ribbonP_ || !downP_ || !upP_ || !finalP_) return;

    const auto look = lookAt(t);
    const double W = inner_.width(), H = inner_.height(), w = look[2], k = std::max(W / w, H / (0.5625 * w)); // a window of another shape sees less, never past the recording's edge
    const auto now = flightAt(t);
    {
        float d[48] = {};
        float* o = d;
        o = put4(o, W, H, k, t);
        o = put4(o, kFrom, kRate, (kTo - kFrom) * kRate, 1);
        const float* body = &table_[size_t(std::clamp((t - kFrom) * kRate, 0.0, (kTo - kFrom) * kRate - 1)) * kTexels * 4 + 4];
        Quat lies{body[0], body[1], body[2], body[3]};
        { const double part = std::max(0.0, (t - kFrom) * kRate), f = part - std::floor(part); for (size_t k = 0; k < 4; ++k) lies[k] += (double(body[k + kTexels * 4]) - lies[k]) * f; unit(lies); }
        const Head head = headAt(t, lies);
        o = put4(o, kFocal, now[12], head.nod, head.rise);
        o = put4(o, 1, 0.5, 0, 1 - sstep(3.0, 4.8, t));
        const float* row = &table_[size_t(std::clamp((t - kFrom) * kRate, 0.0, (kTo - kFrom) * kRate - 1)) * kTexels * 4];
        const double part = std::clamp((t - kFrom) * kRate, 0.0, (kTo - kFrom) * kRate - 1), f = part - std::floor(part);
        auto at = [&](int j) { return row[j] + (row[j + kTexels * 4] - row[j]) * f; };
        o = put4(o, at(12), at(13), at(14), at(16));
        // Projected centre and half-span. The extra sparks follow the
        // same clock as the feathers, even after a seek.
        o = put4(o, at(0)*kFocal/at(2), at(1)*kFocal/at(2), kFocal/at(2), at(8));
        auto range = [t](double a, double b, double c, double end) {
            return sstep(a, b, t) * (1 - sstep(c, end, t));
        };
        const double distant = range(18, 20, 40.4, 41.6) + range(66, 70, 116.6, 117.6)
            + range(136, 140, 218.6, 219.4) + range(233.2, 235.6, 325, 330);
        const double pass = range(42.3, 43.6, 49.0, 50.2);
        o = put4(o, distant, pass, range(118.1, 118.75, 119.75, 120.6), 0);
        const auto fan = fanAt(t);
        put4(o, fan[0], (-0.62 + 0.42 * sstep(53.4, 54.4, t)) * range(50.6, 51.8, 55.0, 56.0) - 0.36 * range(7.9, 8.2, 9.3, 9.6) - 0.52 * std::clamp(double(distant), 0.0, 1.0) * sstep(9.6, 12.0, t) + 0.55 * (range(38.4, 39.6, 42.0, 43.5) + range(113.8, 115.0, 117.0, 118.2) + range(231.4, 231.8, 232.4, 233.0)), range(8.2, 8.5, 11, 11.8) + range(63.9, 64.4, 69.0, 69.9) + range(125.3, 125.8, 128.5, 129.5) + range(135.0, 135.5, 137.4, 138.4) + range(145.6, 146.2, 149, 150.5) + range(218.9, 219.5, 226.5, 228) + range(231.35, 231.6, 234.2, 235.2), range(50.8, 51.6, 54.6, 55.4)); // how much larger the tail's fan is, how far it opens; the light falls as a curtain; the pass over the hall
        o = put4(&d[32], look[0], look[1], look[0] - 0.5, 0.28125 - look[1]);
        o = put4(o, 0, 0, 1, fan[1]); // w: over the hall it raises the fan of its tail before it settles
        o = put4(o, 0.03 - 0.0285 * (1 - sstep(1.6, 2.6, t)) * sstep(-1, 0, t), 1, sstep(2.9, 3.4, t) * (1 - .8 * sstep(4.0, 5.0, t)), range(38, 39, 41.5, 42.5) + range(113.8, 114.6, 117.2, 118.2));
        put4(o, head.turned[0], head.turned[1], head.turned[2], head.turned[3]);
        u->updateDynamicBuffer(u_.get(), 0, sizeof d, d);
    }
    int shown = -1;
    bool front = false;
    for (size_t i = 0; i < statue_.size(); ++i) {
        const auto& key = statue_[i].key;
        double until = key.empty() ? 0 : key.back()[0];
        for (const Volume& v : volumes_) if (QLatin1String(Sculpt::name(v.which)) == statue_[i].name) until = std::max(until, v.until); // a real cloud goes on until we have passed the last of it: it leaves the picture by itself
        if (key.size() < 2 || t < key.front()[0] || t >= until) continue;
        size_t j = 0;
        while (j + 2 < key.size() && key[j + 1][0] <= t) ++j;
        const auto &a = key[j ? j - 1 : 0], &b = key[j], &c = key[j + 1], &e = key[std::min(key.size() - 1, j + 2)];
        double v[6] = {};
        for (size_t m = 1; m < 6; ++m) { const bool log = m == 3; auto g = [&](const std::array<double, 6>& r) { return log ? std::log(r[m]) : r[m]; }; v[m] = curve(a[0], g(a), b[0], g(b), c[0], g(c), e[0], g(e), t); if (log) v[m] = std::exp(v[m]); }
        for (int n = 0; n < Sculpt::Many; ++n) if (QLatin1String(Sculpt::name(n)) == statue_[i].name) shown = n;
        if (shown < 0) continue;
        for (Scan& s : scans_) {
            s.on = s.which == shown ? float(sstep(s.f[12], s.f[13], t) * (1 - sstep(s.f[14], s.f[15], t))) : 0.f; // it lights up where it stands, and slides out of the picture
            if (s.which != shown) continue;
            const float* g = kScan[shown];
            float d[36] = {}, ref[4];
            path3D[shown].centre(t,d);
            path3D[shown].centre(s.when,ref);
            put4(d+4, sstep(0,.43,t-key.front()[0])*s.on,0,0,shown);
            put4(d+8,.5,.5,1,s.aspect);
            put4(d+12,s.lo,s.hi,1./s.h,kFocal*k/(std::max(.25,double(d[2]))*s.h));
            put4(d+16,-ref[0],0,g[2],g[3]);
            put4(d+20,s.f[5],s.f[6],s.f[7],g[4]);
            put4(d+24,s.f[8],s.f[9],s.f[10],shown==Sculpt::Hood?1.24:g[5]);
            put4(d+28,g[6],g[7],g[8],ref[2]);
            put4(d+32,g[10],g[11],-ref[1],0);
            u->updateDynamicBuffer(s.u.get(), 0, sizeof d, d);
        }
        for (Volume& v2 : volumes_) if (v2.which == shown) {
            v2.on = 1;
            const float* to = Sculpt::lights(shown); const float* g = kVolume[shown];
            float d[48] = {};
            flown(shown).centre(t, d);
            double c[3], grow, light = 0; v2.stood(c, &grow);
            const double speed = grow * kFocal / (.405 * path3D[shown].scale);
            for (const Near& e : kNear) if (e.which == shown) {
                for (int m = 0; m < 3; ++m) d[m] = float(e.grow * double(d[m]) - (m == 0 ? e.dx : m == 1 ? e.dy : 0)); // in its own lengths
                const double a = path3D[shown].crossing - e.from, b = path3D[shown].crossing - e.to, now = std::max(path3D[shown].crossing - t, .05), way = std::clamp((1 / now - 1 / a) / (1 / b - 1 / a), 0., 1.);
                light = way * way * (3 - 2 * way); if (e.late) light = 1 - light; // how much of the other time's light
            }
            put4(d + 4, sstep(0, .43, t - key.front()[0]), 1, 0, shown);
            put4(d + 8, v2.lo[0], v2.lo[1], v2.lo[2], v2.cell);
            put4(d + 12, v2.hi[0], v2.hi[1], v2.hi[2], 1 / (kFocal * k * double(cloud_->pixelSize().width()) / W));
            put4(d + 16, v2.look[0], v2.look[1], v2.look[2] * g[2], g[3]);
            put4(d + 20, to[0], to[1], to[2], g[0]);
            put4(d + 24, to[3], to[4], to[5], g[1]);
            put4(d + 28, c[0], c[1], c[2], v2.aspect);
            put4(d + 32, v2.high, 0, 0, 0);
            put4(d + 36, v2.all[0], v2.all[1], v2.all[2], 0);
            put4(d + 40, v2.all[3], v2.all[4], v2.all[5], 0);
            put4(d + 44, 0, speed, light, 0);
            u->updateDynamicBuffer(v2.u.get(), 0, sizeof d, d);
        }
        for (Turning& s : turns_) if (s.d.which == shown && s.ready) {
            const auto& L = s.d.look;
            const int n = int(L.size());
            int i = 0;
            while (i + 2 < n && L[size_t(i) + 1].t <= t) ++i;
            const Look &A = L[size_t(i)], &B2 = L[size_t(i) + 1];
            // We fly past at an even speed: what is near grows ever faster. How far on the way from the one to the next, by how much larger it is there.
            const double big = std::sqrt(std::max(1e-6, double(A.to[0]) * double(A.to[4]) - double(A.to[1]) * double(A.to[3]))), x = std::clamp((t - A.t) / (B2.t - A.t), 0.0, 1.0), f = big > 1.02 ? x / (big - x * (big - 1)) : x;
            double from[2] = {0, 0}, lies[2] = {0, 0}, size = 1; // before the first and after the last: a place on it, where that is now, how large it is
            auto along = [&](const std::vector<std::array<double, 6>>& R) { // rows: second, size, where it is, where it lies on it
                if (R.empty()) return;
                size_t j = 0; while (j + 2 < R.size() && R[j + 1][0] <= t) ++j;
                const auto &a = R[j ? j - 1 : 0], &b = R[j], &c = R[std::min(R.size() - 1, j + 1)], &e = R[std::min(R.size() - 1, j + 2)];
                auto g = [&](size_t m, bool turned) { auto v = [&](const std::array<double, 6>& q) { return turned ? 1 / q[m] : q[m]; }; return b[0] < c[0] ? curve(a[0], v(a), b[0], v(b), c[0], v(c), e[0], v(e), std::clamp(t, R.front()[0], R.back()[0])) : v(b); };
                size = 1 / g(1, true); lies[0] = g(2, false); lies[1] = g(3, false); from[0] = b[4]; from[1] = b[5];
            };
            if (t < L.front().t) { auto R = s.d.before; if (!R.empty()) { auto e = R.back(); R.push_back({L.front().t, 1, e[4], e[5], e[4], e[5]}); } along(R); }
            else if (t > L.back().t) { std::vector<std::array<double, 6>> R; for (const auto& a : kGone) if (int(a[0]) == shown) R.push_back({a[1], a[2], a[3], a[4], 0, 0}); for (auto& a : R) { a[4] = R.front()[2]; a[5] = R.front()[3]; } along(R); }
            const double S[6] = {1 - f + f * double(A.to[0]), f * double(A.to[1]), f * double(A.to[2]), f * double(A.to[3]), 1 - f + f * double(A.to[4]), f * double(A.to[5])}, det = S[0] * S[4] - S[1] * S[3];
            const double I[6] = {S[4] / det, -S[1] / det, (S[1] * S[5] - S[4] * S[2]) / det, -S[3] / det, S[0] / det, (S[3] * S[2] - S[0] * S[5]) / det};
            double H[6] = {1, 0, 0, 0, 1, 0}; // back to where it lay at the very first second
            for (int j = 0; j < i; ++j) { const float* a = L[size_t(j)].to; const double e = double(a[0]) * double(a[4]) - double(a[1]) * double(a[3]), J[6] = {a[4] / e, -a[1] / e, (double(a[1]) * a[5] - double(a[4]) * a[2]) / e, -a[3] / e, a[0] / e, (double(a[3]) * a[2] - double(a[0]) * a[5]) / e}, K[6] = {H[0] * J[0] + H[1] * J[3], H[0] * J[1] + H[1] * J[4], H[0] * J[2] + H[1] * J[5] + H[2], H[3] * J[0] + H[4] * J[3], H[3] * J[1] + H[4] * J[4], H[3] * J[2] + H[4] * J[5] + H[5]}; std::copy(K, K + 6, H); }
            const float* g = kScan[shown];
            const double warmer = shown == Sculpt::Gate ? 0.85 + 0.30 * sstep(169.0, 172.0, t) : 1.0, here = double(cloud_->pixelSize().width()) * k / W * 0.72;
            float d[52] = {};
            float* o = put4(d, A.box[0], A.box[1], A.box[2], A.box[3]);
            o = put4(o, B2.box[0], B2.box[1], B2.box[2], B2.box[3]);
            o = put4(o, f, sstep(s.d.when[0], s.d.when[1], t), sstep(0, 1, f), g[0] * (shown == Sculpt::Pair ? 1 - sstep(226.6, 227.5, t) : 1.0));
            o = put4(o, from[0], from[1], size, lies[0]);
            o = put4(o, I[0], I[1], I[2], shown == Sculpt::Pair || shown == Sculpt::Relief ? 1 : 0); o = put4(o, I[3], I[4], I[5], 0);
            o = put4(o, A.to[0], A.to[1], A.to[2], 0); o = put4(o, A.to[3], A.to[4], A.to[5], 0);
            o = put4(o, H[0], H[1], H[2], 0); o = put4(o, H[3], H[4], H[5], 0);
            o = put4(o, g[1], g[2], g[3], here * size * (double(A.box[2]) * (1 - f) + double(B2.box[2]) * f) / (A.w * (1 - f) + B2.w * f));
            o = put4(o, g[4], g[5] * warmer, g[10], lies[1]);
            put4(o, g[6], g[7], g[8], 1 - g[11]);
            u->updateDynamicBuffer(s.u.get(), 0, sizeof d, d);
            s.now = i;
        }
        if (!cutSrb_[size_t(shown)] && !(scanned_ & (1u << shown))) { shown = -1; continue; } // not ready yet
        front = statue_[i].front;
        for (int one : {shown, Sculpt::with(shown)}) {
            if (one < 0 || (!cutSrb_[size_t(one)] && !(scanned_ & (1u << one)))) break;
            const bool more = one >= Sculpt::Walker;
            const Stand &s = kStand[one], &main = kStand[shown];
            const auto& box = block_[size_t(one)];
            const double high = v[3] * main.size, Z3 = kFocal / std::max(1e-3, high), x = v[1] + main.dx * v[3], y = v[2] + main.dy * v[3];
            float d[36] = {};
            float* o = put4(d, (x - 0.5) * Z3 / kFocal + (more ? s.dx : 0), -(y - 0.28125) * Z3 / kFocal + (more ? s.dy : 0), Z3 - (more ? kNearer[one - Sculpt::Walker] : 0), more ? s.size : 1);
            o = put4(o, sstep(0, 0.45, t - key.front()[0]), s.turn + v[4], s.tip + v[5], s.specks);
            o = put4(o, box[0], box[1], box[2], s.drawn);
            o = put4(o, box[3], box[4], box[5], double(cloud_->pixelSize().width()) / W);
            o = put4(o, s.soft, s.frays, s.fine, s.dense);
            const float* to = Sculpt::lights(one);
            o = put4(o, to[0], to[1], to[2], s.cool);
            o = put4(o, to[3], to[4], to[5], s.warm * (one == Sculpt::Hood ? 1 - 0.25 * sstep(0.35, 0.9, v[3]) : 1)); // his hood burns as it passes
            o = put4(o, s.rim, s.rimWarm, s.dim, s.green);
            put4(o, s.covers, s.fire, s.under, turning_ & (1u << shown) ? (shown == Sculpt::Hood ? 0.007 * sstep(199.2, 201.2, t) : shown == Sculpt::Gate ? 0.012 * sstep(173.4, 175.3, t) : shown == Sculpt::Tree ? 0.012 * sstep(159.8, 161.8, t) : shown == Sculpt::Relief ? 0.010 * sstep(212.7, 214.3, t) : 0.012 * sstep(227.0, 228.5, t)) : 0.022 * sstep(0.45, 1.5, v[3])); // the last: how far out of focus it is
            if (!more && (scanned_ & (1u << shown)) && !(turning_ & (1u << shown))) {
                // The compositing pass receives projected cloud height, in frame widths.
                const auto& path = path3D[shown];
                d[35] = -float(.405*path.scale / (.665*std::max(.85,path.crossing-t)));
                d[34] = float(shown);
                for (const Volume& v2 : volumes_) if (v2.which == shown) d[34] = float(shown) + 10; // its own depth and glow are in it already
            }
            u->updateDynamicBuffer(cutU_[more].get(), 0, sizeof d, d);
        }
    }
    const bool eye = t < 3.45;
    if (eye) {
        const auto v = eyeWay(t);
        const auto n = Dawn::at(t);
        auto shown = [](const std::array<double, 4>& a) { return std::array<double, 4>{0.475 + (a[0] - 0.5) * 0.665, 0.347 + (a[1] - 0.28125) * 0.665, a[2] * 0.665, a[3]}; };
        const auto two = shown(n.couple), one = shown(n.light);
        float d[12] = {};
        float* o = put4(d, v[1], v[2], v[3], 0);
        o = put4(o, t < 0 ? 1 : 1 - sstep(0.0, 0.35, t), 0, 0, sstep(0.10, 0.35, t) * (1 - sstep(2.4, 3.0, t)));
        put4(o, sstep(-37.05, -36.7, t), two[0], two[1], two[2]);
        for (size_t i = 0; i < 2; ++i) {
            float w2[16] = {};
            float* p = put4(w2, two[0], two[1], two[2], bodiesThere_ ? two[3] : 0);
            p = put4(p, one[0], one[1], one[2], bodiesThere_ ? one[3] : 0);
            p = put4(p, v[1], v[2], v[3], 0);
            put4(p, n.open, n.curl, double(i), i ? 0.10 * std::sin(t * 0.33) : 0.27 * sstep(-58.5, -43.0, t)); // the two turn slowly, until the other's face is seen
            u->updateDynamicBuffer(dawnU_[i].get(), 0, sizeof w2, w2);
        }
        u->updateDynamicBuffer(eyeU_.get(), 0, sizeof d, d);
    }
    for (size_t i = 0; i < mip_.size(); ++i) {
        const QSize src = i == 0 ? inner_ : mip_[i - 1]->pixelSize(), s = mip_[i]->pixelSize();
        const float dn[4] = {1.f / src.width(), 1.f / src.height(), i == 0 ? 0.9f : 0.f, 0}, up[4] = {0.5f / s.width(), 0.5f / s.height(), 0.80f, 0};
        u->updateDynamicBuffer(downU_[i].get(), 0, 16, dn);
        u->updateDynamicBuffer(upU_[i].get(), 0, 16, up);
    }
    {
        float d[12] = {};
        float* o = put4(d, 0.125 + 0.085 * (1 - sstep(0.0, 1.5, t)), fade, out.format == Output::Linear ? std::clamp(double(out.head), 1.0, 2.6) : 1.0, 0);
        o = put4(o, std::fmod(t + 1000, 1000.0), alpha, out.format == Output::Linear ? 1 : 0, out.white);
        put4(o, out.head, out.headFull, out.wide, out.format == Output::Bits8 ? 1.0 / 255 : 1.0 / 1023);
        u->updateDynamicBuffer(finalU_.get(), 0, sizeof d, d);
    }

    discs.waits = waits;
    discs.update(u, t, W, H, k, look[0], look[1]);
    const QRhiCommandBuffer::VertexInput input(featherB_.get(), 0);
    auto feathers = [&] { const quint32 many = quint32(bird_.feathers().size()), few = quint32(bird_.longOnes()); cb->drawIndexed(144, few); cb->drawIndexed(54, many - few, 0, 0, few); };
    const bool flies = t > 7.8; // it leaves nothing behind before it takes off
    const std::array<double, 5> seen = {W, H, k, look[0] * W, look[1] * W}; // in pixels: lookAt's curve differs in its last digits from picture to picture
    if (!std::equal(seen.begin(), seen.end(), heavenFor_.begin(), [](double a, double b) { return std::abs(a - b) < 1e-3; })) {
        heavenFor_ = seen;
        cb->beginPass(heavenRt_.get(), Qt::black, {1.f, 0}, u);
        u = nullptr;
        cb->setViewport(QRhiViewport(0, 0, float(W), float(H)));
        cb->setGraphicsPipeline(heavenP_.get());
        cb->setShaderResources(flySrb_.get());
        cb->draw(3);
        cb->endPass();
    }
    const bool hidden = t < 0; // the sky, behind the dark of the beginning (ph_eye.frag)
    if (flies) {
        Probe::at(rhi_, cb, "before");
        cb->beginPass(farRt_.get(), QColor(0, 0, 0, 0), {1.f, 0}, u);
        u = nullptr;
        cb->setViewport(QRhiViewport(0, 0, float(far_->pixelSize().width()), float(far_->pixelSize().height())));
        cb->setGraphicsPipeline(farP_[0].get());
        cb->setShaderResources(flySrb_.get());
        cb->setVertexInput(0, 1, &input, featherI_.get(), 0, QRhiCommandBuffer::IndexUInt16);
        feathers();
        const QRhiCommandBuffer::VertexInput solid(skinB_.get(), 0);
        cb->setGraphicsPipeline(farP_[1].get());
        cb->setShaderResources(flySrb_.get());
        cb->setVertexInput(0, 1, &solid, skinI_.get(), 0, QRhiCommandBuffer::IndexUInt32);
        cb->drawIndexed(quint32(bird_.index().size()));
        cb->endPass();

    }
    if (!hidden) embers_.run(cb, u, t, flies);
    if (shown >= 0) {
        Probe::at(rhi_, cb, "embers+far");
        cb->beginPass(cloudRt_.get(), QColor(0, 0, 0, 0), {1.f, 0}, u);
        u = nullptr;
        cb->setViewport(QRhiViewport(0, 0, float(cloud_->pixelSize().width()), float(cloud_->pixelSize().height())));
        for (int one : {shown, Sculpt::with(shown)}) {
            const size_t i = size_t(one);
            if (one < 0) break;
            if (scanned_ & (1u << one)) {
                for (const Turning& s : turns_) if (s.d.which == one && s.ready && turnP_) { cb->setGraphicsPipeline(turnP_.get()); cb->setShaderResources(s.srb[size_t(s.now)].get()); cb->draw(3); }
                for (const Volume& v : volumes_) if (v.which == one && volumeP_) { cb->setGraphicsPipeline(volumeP_.get()); cb->setShaderResources(v.srb.get()); cb->draw(3); }
                for (const Scan& s : scans_) if (s.which == one && s.on > 0 && scanP_ && std::none_of(volumes_.begin(), volumes_.end(), [&](const Volume& v) { return v.which == one; })) { cb->setGraphicsPipeline(scanP_.get()); cb->setShaderResources(s.srb.get()); cb->draw(3); }
                continue;
            }
            if (!cutSrb_[i]) break;
            auto threads = [&](quint32 from, quint32 to) {
                static const bool none = false;
                if (to <= from || none) return;
                const QRhiCommandBuffer::VertexInput all(wispB_[i].get(), from * quint32(sizeof(Sculpt::Wisp)));
                cb->setGraphicsPipeline(wispP_.get());
                cb->setShaderResources(cutSrb_[i].get());
                cb->setVertexInput(0, 1, &all);
                cb->draw(20, to - from);
            };
            threads(0, wispN_[i][0]);
            cb->setGraphicsPipeline(cutP_.get());
            cb->setShaderResources(cutSrb_[i].get());
            cb->draw(3);
            threads(wispN_[i][0], wispN_[i][1]);
        }
        cb->endPass();
        { QRhiResourceUpdateBatch* m = rhi_->nextResourceUpdateBatch(); m->generateMips(cloud_.get()); cb->resourceUpdate(m); } // the glow round it is gathered from the smaller ones (ph_lay.frag)
        Probe::at(rhi_, cb, "cloud");
    }
    Probe::at(rhi_, cb, "sum");
    const bool apart = overP_ && layFlat_ && skyFlat_ && !eye;
    const QRhiViewport whole(0, 0, float(W), float(H));
    auto statues = [&](bool now) { if (shown >= 0 && front == now) { cb->setGraphicsPipeline(apart ? layFlat_.get() : layP_.get()); cb->setShaderResources(laySrb_.get()); cb->draw(3); } };
    auto sky = [&] {
        cb->setGraphicsPipeline(apart ? skyFlat_.get() : skyP_.get());
        cb->setShaderResources(skySrb_.get());
        if (!hidden) { cb->draw(3); discs.draw(cb, apart); }
        statues(false);
    };
    auto bird = [&] {
        if (t <= -0.02) return;
        const bool once = apart && featherZ_ && featherOnce_;
        const QRhiCommandBuffer::VertexInput solid(skinB_.get(), 0);
        auto plumage = [&](QRhiGraphicsPipeline* p) { cb->setGraphicsPipeline(p); cb->setShaderResources(flySrb_.get()); cb->setVertexInput(0, 1, &input, featherI_.get(), 0, QRhiCommandBuffer::IndexUInt16); feathers(); };
        plumage(once ? featherZ_.get() : featherP_.get());
        cb->setGraphicsPipeline(skinP_.get());
        cb->setShaderResources(flySrb_.get());
        cb->setVertexInput(0, 1, &solid, skinI_.get(), 0, QRhiCommandBuffer::IndexUInt32);
        cb->drawIndexed(quint32(bird_.index().size()));
        if (once) plumage(featherOnce_.get());
    };
    cb->beginPass(apart ? birdRt_.get() : hdrRt_.get(), apart ? QColor(0, 0, 0, 0) : QColor(Qt::black), {1.f, 0}, u);
    u = nullptr;
    cb->setViewport(whole);
    if (!apart) sky();
    bird();
    if (apart) {
        cb->endPass();
        Probe::at(rhi_, cb, "bird");
        cb->beginPass(flatRt_.get(), Qt::black, {1.f, 0});
        cb->setViewport(whole);
        sky();
        cb->setGraphicsPipeline(overP_.get());
        cb->setShaderResources(overSrb_.get());
        cb->draw(3);
    }
    if (flies) embers_.draw(cb, apart);
    statues(true);
    if (eye) {
        cb->setGraphicsPipeline(eyeP_.get());
        cb->setShaderResources(eyeSrb_.get());
        cb->draw(3);
        if (bodiesThere_ && t < 3.1) {
            if (t < -37.05) {
                const QRhiCommandBuffer::VertexInput wing(plumeB_.get(), 0);
                cb->setGraphicsPipeline(plumeP_.get());
                cb->setShaderResources(dawnSrb_.get());
                cb->setVertexInput(0, 1, &wing);
                cb->draw(60, quint32(dawn_.plumes().size()));
            }
            const size_t who = t < -37.05 ? 0 : 1;
            cb->setGraphicsPipeline(who ? lightP_.get() : bodyP_.get());
            cb->setShaderResources(bodySrb_[who].get());
            const QRhiCommandBuffer::VertexInput body[2] = {{bodyB_[who].get(), 0}, {beforeB_.get(), 0}};
            cb->setVertexInput(0, who ? 2 : 1, body, bodyI_[who].get(), 0, QRhiCommandBuffer::IndexUInt32);
            cb->drawIndexed(bodyN_[who]);
            cb->setGraphicsPipeline(who ? strandP_.get() : ribbonP_.get());
            cb->setShaderResources(dawnSrb_.get());
            if (who) cb->draw(90, kFeathers); else cb->draw(90, kRibbons, 0, kFeathers);
        }
    }
    cb->endPass();
    Probe::at(rhi_, cb, "scene");
    for (size_t i = 0; i < mip_.size(); ++i) {
        const QSize s = mip_[i]->pixelSize();
        cb->beginPass(mipRt_[i].get(), Qt::black, {1.f, 0});
        cb->setViewport(QRhiViewport(0, 0, float(s.width()), float(s.height())));
        cb->setGraphicsPipeline(downP_.get());
        cb->setShaderResources(downSrb_[i].get());
        cb->draw(3);
        cb->endPass();
    }
    for (size_t i = mip_.size() - 1; i > 0; --i) {
        const QSize s = mip_[i - 1]->pixelSize();
        cb->beginPass(mipRt_[i - 1].get(), Qt::black, {1.f, 0});
        cb->setViewport(QRhiViewport(0, 0, float(s.width()), float(s.height())));
        cb->setGraphicsPipeline(upP_.get());
        cb->setShaderResources(upSrb_[i].get());
        cb->draw(3);
        cb->endPass();
    }
    Probe::at(rhi_, cb, "mips");
    drawn_ = true;
}

void Phoenix::draw(QRhiCommandBuffer* cb)
{
    if (!drawn_) return;
    cb->setGraphicsPipeline(finalP_.get());
    cb->setShaderResources(finalSrb_.get());
    cb->setViewport(QRhiViewport(0, 0, float(out_.width()), float(out_.height())));
    cb->draw(3);
}
