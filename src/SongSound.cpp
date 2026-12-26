#include "SongSound.h"
#include <QFile>
#include <algorithm>
#include <cmath>
#include <cstring>

bool SongSound::read(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QByteArray b = f.readAll();
    qint32 n = 0;
    if (b.size() < 8 || memcmp(b.constData(), "BND3", 4)) return false;
    memcpy(&n, b.constData() + 4, 4);
    if (n < 1000 || b.size() != 8 + qsizetype(n) * 12) return false;
    for (int c = 0; c < 3; ++c) { band_[c].resize(size_t(n)); memcpy(band_[c].data(), b.constData() + 8 + qsizetype(c) * n * 4, size_t(n) * 4); }
    bands_ = 3;
    listen();
    return true;
}

void SongSound::listen()
{
    for (int c = 0; c < bands_; ++c) {
        const std::vector<float>& v = band_[c];
        double top = 1e-9;
        for (float y : v) top = std::max(top, double(y));
        on_[c].assign(v.size(), 0.0);
        double last = std::log(v.empty() ? 1.0 : v[0] + 0.004 * top);
        for (size_t k = 1; k < v.size(); ++k) { const double l = std::log(v[k] + 0.004 * top); on_[c][k] = std::max(0.0, l - last); last = l; }
    }
}

namespace {
// How much each rises from one to the next (log, against the loudest of them): where the drums and the notes begin.
void onsets(const float* v, int m, std::vector<double>& o)
{
    double top = 1e-9;
    for (int k = 0; k < m; ++k) top = std::max(top, double(v[k]));
    o.assign(size_t(m), 0.0);
    double last = std::log(v[0] + 0.004 * top);
    for (int k = 1; k < m; ++k) { const double l = std::log(v[k] + 0.004 * top); o[size_t(k)] = std::max(0.0, l - last); last = l; }
}
} // namespace

double SongSound::match(const float* const* live, int bands, int n, double at, double* sure) const
{
    *sure = 0;
    const int nb = std::min(bands, bands_);
    if (band_[0].size() < 200 || n < 200 || nb < 1) return 0;
    // the song's, around where the player says: 1 second either way (Ear stamps each hundredth with its end, the song's are
    // counted from their start)
    const double first = at * 100 - n - 100;
    const int from = int(std::floor(first)), m = n + 202;
    if (from < 1 || from + m >= int(band_[0].size())) return 0;
    const double frac = first - from;
    std::vector<double> score(201, 0.0);
    int used = 0;
    std::vector<double> a, r;
    for (int c = 0; c < nb; ++c) { // each band on its own, then the mean: loud drums do not drown the notes
        onsets(live[c], n, a);
        onsets(band_[c].data() + from, m, r);
        double am = 0, av = 0;
        for (int k = 1; k < n; ++k) am += a[size_t(k)];
        am /= n - 1;
        for (int k = 1; k < n; ++k) av += (a[size_t(k)] - am) * (a[size_t(k)] - am);
        if (av < 1e-9) continue;
        ++used;
        for (int lag = 0; lag <= 200; ++lag) {
            double rm = 0, rv = 0, cc = 0;
            auto ref = [&](int k) { const size_t j = size_t(k + lag); return r[j] + (r[std::min(j + 1, r.size() - 1)] - r[j]) * frac; };
            for (int k = 1; k < n; ++k) rm += ref(k);
            rm /= n - 1;
            for (int k = 1; k < n; ++k) { const double y = ref(k) - rm; rv += y * y; cc += (a[size_t(k)] - am) * y; }
            score[size_t(lag)] += rv > 1e-12 ? cc / std::sqrt(av * rv) : 0;
        }
    }
    if (!used) return 0;
    double best = -2, second = -2;
    int bestLag = 0;
    for (int lag = 0; lag <= 200; ++lag) { score[size_t(lag)] /= used; if (score[size_t(lag)] > best) { best = score[size_t(lag)]; bestLag = lag; } }
    for (int lag = 0; lag <= 200; ++lag) if (std::abs(lag - bestLag) > 12) second = std::max(second, score[size_t(lag)]); // not the same peak
    double fine = bestLag;
    if (bestLag > 0 && bestLag < 200) {
        const double l = score[size_t(bestLag) - 1], c = score[size_t(bestLag)], rr = score[size_t(bestLag) + 1], den = l - 2 * c + rr;
        if (den < 0) fine += std::clamp(0.5 * (l - rr) / den, -0.5, 0.5);
    }
    *sure = std::clamp((best - 0.25) / 0.35, 0.0, 1.0) * std::clamp((best - second) / 0.12, 0.0, 1.0);
    return (fine - 100) / 100.0;
}

double SongSound::locate(const float* const* live, int bands, int n, double likely, double* sure) const
{
    *sure = 0;
    const int N = int(on_[0].size()), nb = std::min(bands, bands_);
    if (N < n + 10 || n < 200 || nb < 1) return -1;
    const int m = n - 1, J = N - n;
    std::vector<double> score(size_t(J + 1), 0.0), a, S(size_t(N + 1)), Q(size_t(N + 1));
    int used = 0;
    for (int c = 0; c < nb; ++c) {
        onsets(live[c], n, a);
        double am = 0, av = 0;
        for (int k = 1; k < n; ++k) am += a[size_t(k)];
        am /= n - 1;
        for (int k = 1; k < n; ++k) { a[size_t(k)] -= am; av += a[size_t(k)] * a[size_t(k)]; }
        if (av < 1e-9) continue;
        ++used;
        // every place in the song: live[k] against on_[j + k]
        const std::vector<double>& on = on_[c];
        S[0] = Q[0] = 0;
        for (int i = 0; i < N; ++i) { S[size_t(i) + 1] = S[size_t(i)] + on[size_t(i)]; Q[size_t(i) + 1] = Q[size_t(i)] + on[size_t(i)] * on[size_t(i)]; }
        for (int j = 0; j <= J; ++j) {
            const double sum = S[size_t(j + n)] - S[size_t(j + 1)], sq = Q[size_t(j + n)] - Q[size_t(j + 1)], var = sq - sum * sum / m;
            if (var < 1e-12) continue;
            double cc = 0;
            const double* r = &on[size_t(j)];
            for (int k = 1; k < n; ++k) cc += a[size_t(k)] * r[k];
            score[size_t(j)] += cc / std::sqrt(av * var);
        }
    }
    if (!used) return -1;
    for (double& v : score) v /= used;
    int best = 0;
    for (int j = 1; j <= J; ++j) if (score[size_t(j)] > score[size_t(best)]) best = j;
    if (likely >= 0) { // a place near where it should be, nearly as good, is taken: the song repeats itself
        int nb2 = -1;
        const int c = int(likely * 100) - n;
        for (int j = std::max(0, c - 2000); j <= std::min(J, c + 2000); ++j) if (nb2 < 0 || score[size_t(j)] > score[size_t(nb2)]) nb2 = j;
        if (nb2 >= 0 && score[size_t(nb2)] >= 0.85 * score[size_t(best)]) best = nb2;
    }
    double second = -1;
    for (int j = 0; j <= J; ++j) if (std::abs(j - best) > 300) second = std::max(second, score[size_t(j)]);
    const double b = score[size_t(best)];
    *sure = std::clamp((b - 0.25) / 0.35, 0.0, 1.0) * std::clamp((b - second) / 0.10, 0.0, 1.0);
    return (best + n) / 100.0; // the end of the last hundredth, as Ear stamps it
}

void SongSound::fits(const float* const* live, int bands, int n, int from, int to, std::vector<float>& out) const
{
    const int N = int(on_[0].size()), nb = std::min(bands, bands_), m = n - 1;
    out.assign(size_t(std::max(0, to - from + 1)), -1.f);
    const int e0 = std::max(from, n), e1 = std::min(to, N); // the last one heard is on_[e - 1]
    if (n < 50 || nb < 1 || e1 < e0) return;
    for (int e = e0; e <= e1; ++e) out[size_t(e - from)] = 0;
    std::vector<double> o;
    std::vector<float> a, r; a.resize(size_t(m));
    int used = 0;
    for (int c = 0; c < nb; ++c) {
        onsets(live[c], n, o);
        double am = 0, av = 0;
        for (int k = 1; k < n; ++k) am += o[size_t(k)];
        am /= m;
        for (int k = 1; k < n; ++k) { a[size_t(k - 1)] = float(o[size_t(k)] - am); av += (o[size_t(k)] - am) * (o[size_t(k)] - am); }
        if (av < 1e-9) continue;
        ++used;
        const int first = e0 - n; // on_[first] is the oldest that is needed
        r.resize(size_t(e1 - first));
        for (size_t k = 0; k < r.size(); ++k) r[k] = float(on_[c][size_t(first) + k]);
        double sum = 0, sq = 0;
        for (int k = 1; k < n; ++k) { sum += r[size_t(k)]; sq += double(r[size_t(k)]) * r[size_t(k)]; }
        for (int e = e0; e <= e1; ++e) {
            const float* x = &r[size_t(e - n - first + 1)];
            const double var = sq - sum * sum / m;
            if (var > 1e-9) {
                float part[8] = {};
                int k = 0;
                for (; k + 8 <= m; k += 8) for (int i = 0; i < 8; ++i) part[i] += a[size_t(k + i)] * x[k + i];
                double cc = 0;
                for (; k < m; ++k) cc += a[size_t(k)] * x[k];
                for (const float p : part) cc += p;
                out[size_t(e - from)] += float(cc / std::sqrt(av * var));
            }
            if (e < e1) { sum += x[m] - x[0]; sq += double(x[m]) * x[m] - double(x[0]) * x[0]; }
        }
    }
    for (int e = e0; e <= e1; ++e) out[size_t(e - from)] = used ? out[size_t(e - from)] / float(used) : -1.f;
}

double SongSound::fit(const float* const* live, int bands, int n, int end) const
{
    const int from = end - n, nb = std::min(bands, bands_);
    if (from < 0 || end > int(band_[0].size()) || n < 50) return -1;
    static thread_local std::vector<double> a, r;
    double sum = 0;
    int used = 0;
    for (int c = 0; c < nb; ++c) {
        onsets(live[c], n, a);
        onsets(band_[c].data() + from, n, r); // as the live ones: against the loudest of just these
        double am = 0, rm = 0, av = 0, rv = 0, cc = 0;
        for (int k = 1; k < n; ++k) { am += a[size_t(k)]; rm += r[size_t(k)]; }
        am /= n - 1; rm /= n - 1;
        for (int k = 1; k < n; ++k) { const double p = a[size_t(k)] - am, q = r[size_t(k)] - rm; av += p * p; rv += q * q; cc += p * q; }
        if (av < 1e-9) continue;
        ++used;
        if (rv > 1e-9) sum += cc / std::sqrt(av * rv);
    }
    return used ? sum / used : -1;
}

Follow::Say Follow::hear(const SongSound& song, const Heard& live, double kept)
{
    Say say;
    static constexpr int kLong[4] = {160, 250, 400, 600};
    static constexpr double kFit[4] = {0.82, 0.72, 0.6, 0.6}; // so well at least
    static constexpr double kClear[4] = {0.15, 0.09, 0.05, 0.035}; // so much better than the next best place: a short piece is found again elsewhere more easily
    const int N = int(song.songLength() * 100), here = int(std::lround(kept * 100));
    if (live.n < kLong[0]) return say;
    const float* from[4][3];
    auto last = [&](int n) { for (int p = 0; p < 4; ++p) for (int c = 0; c < 3; ++c) from[p][c] = live.v[p][c] + (live.n - n); };
    // How well it fits within `far` hundredths of a place, and where exactly (seconds).
    auto close = [&](int n, int e, int far, double* where) {
        double b = -1;
        int at = e;
        for (int k = -far; k <= far; ++k) if (const double v = song.fit(from[0], 3, n, e + k); v > b) { b = v; at = e + k; }
        const int mid = at;
        if (where) *where = at / 100.0;
        for (int p = 1; p < 4; ++p) for (int k = -1; k <= 0; ++k) if (const double v = song.fit(from[p], 3, n, mid + k); v > b) { b = v; if (where) *where = (mid + k) / 100.0 + p * 0.0025; }
        return b;
    };
    if (kept >= 0) { // the usual: it fits where it should be
        last(kLong[0]);
        say.here = close(kLong[0], here, 5, nullptr);
        if (say.here > 0.70) { agree_ = 0; return say; }
    }
    double clear = 0;
    std::vector<float> fits;
    for (int w = 0; w < 4 && live.n >= kLong[w]; ++w) {
        const int n = kLong[w];
        last(n);
        song.fits(from[0], 3, n, 0, N, fits);
        struct Place { double at, fit; };
        std::vector<Place> like; // those that are something like it, then each looked at closely
        for (int j = 0; j < 20; ++j) {
            const auto top = std::max_element(fits.begin(), fits.end());
            if (*top < 0.15f) break;
            const int e = int(top - fits.begin());
            Place p;
            p.fit = close(n, e, 1, &p.at);
            like.push_back(p);
            std::fill(fits.begin() + std::max(0, e - 15), fits.begin() + std::min(N, e + 15) + 1, -1.f);
        }
        const double h = kept >= 0 ? close(n, here, 5, nullptr) : -1;
        double b = -1, second = -1, best = -1;
        for (const Place& p : like) if ((kept < 0 || std::abs(p.at - kept) > 0.3) && p.fit > b) { b = p.fit; best = p.at; }
        if (best < 0) continue;
        for (const Place& p : like) if (std::abs(p.at - best) > 0.25) second = std::max(second, p.fit);
        if (b < kFit[w] || b - std::max(h, 0.0) < std::max(0.08, kClear[w]) || b - second < kClear[w] || (b - second) / kClear[w] <= clear) continue;
        clear = (b - second) / kClear[w];
        say.at = best; say.best = b; say.second = second; say.here = h; say.n = n;
    }
    if (clear <= 0) { agree_ = 0; return say; }
    agree_ = agree_ && std::abs(say.at - (place_ + (live.at - wall_))) < 0.03 ? agree_ + 1 : 1;
    place_ = say.at; wall_ = live.at;
    if (agree_ >= 2) { say.moved = true; agree_ = 0; }
    return say;
}
