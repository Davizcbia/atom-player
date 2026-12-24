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
