#include "Recall.h"
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace {
constexpr char kMagic[8] = {'A', 'T', 'U', 'N', 'E', '0', '1', 0};
uint8_t small(float v) { return uint8_t(std::clamp(std::lround(2 * (20 * std::log10(v + 1e-7f) + 125)), 0l, 255l)); } // -125 dB .. +2
float large(uint8_t q) { return std::pow(10.f, (float(q) / 2 - 125) / 20); }
double middle(std::vector<double> v, double at) { if (v.empty()) return 0; const size_t k = std::min(v.size() - 1, size_t(at * double(v.size()))); std::nth_element(v.begin(), v.begin() + std::ptrdiff_t(k), v.end()); return v[k]; }
}

void Tune::begin(double length)
{
    length_ = length;
    const size_t n = size_t(std::clamp(length, 1.0, 1800.0) * 100) + 200;
    for (auto& q : q_) q.assign(n, 0);
    there_.assign(n, 0);
    for (auto& o : on_) o.clear();
}
void Tune::put(int band, int at, float v) { if (at >= 0 && size_t(at) < q_[band].size()) q_[band][size_t(at)] = small(v); }
void Tune::done(int from, int to) { for (int i = std::max(0, from); i < to && size_t(i) < there_.size(); ++i) there_[size_t(i)] = 1; }
double Tune::known() const
{
    const size_t n = std::min(there_.size(), size_t(length_ * 100));
    return n ? double(std::count(there_.begin(), there_.begin() + std::ptrdiff_t(n), 1)) / double(n) : 0;
}
void Tune::finish()
{
    bands_ = 3;
    for (int k = 0; k < 3; ++k) { band_[k].resize(q_[k].size()); for (size_t i = 0; i < q_[k].size(); ++i) band_[k][i] = large(q_[k][i]); }
    listen();
}
bool Tune::save(const QString& file) const
{
    QByteArray all;
    for (const auto& q : q_) { QByteArray d(qsizetype(q.size()), 0); uint8_t was = 0; for (size_t i = 0; i < q.size(); ++i) { d[qsizetype(i)] = char(uint8_t(q[i] - was)); was = q[i]; } all += d; } // what changes is small: it packs better
    for (size_t i = 0; i < there_.size(); i += 8) { uint8_t b = 0; for (size_t k = 0; k < 8 && i + k < there_.size(); ++k) b |= uint8_t(there_[i + k] << k); all += char(b); }
    QDir().mkpath(QFileInfo(file).path());
    QSaveFile f(file);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(kMagic, 8);
    const double len = length_; const quint32 n = quint32(there_.size());
    f.write(reinterpret_cast<const char*>(&len), 8); f.write(reinterpret_cast<const char*>(&n), 4);
    f.write(qCompress(all, 9));
    return f.commit();
}
bool Tune::load(const QString& file)
{
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly) || f.size() > (4 << 20)) return false;
    char magic[8]; double len = 0; quint32 n = 0;
    if (f.read(magic, 8) != 8 || memcmp(magic, kMagic, 8) || f.read(reinterpret_cast<char*>(&len), 8) != 8 || f.read(reinterpret_cast<char*>(&n), 4) != 4 || !(len > 0 && len <= 1800) || n > 200000) return false;
    const QByteArray all = qUncompress(f.readAll());
    if (all.size() != qsizetype(n) * 3 + qsizetype((n + 7) / 8)) return false;
    length_ = len;
    for (int k = 0; k < 3; ++k) { q_[k].resize(n); uint8_t was = 0; for (quint32 i = 0; i < n; ++i) q_[k][i] = was = uint8_t(was + uint8_t(all[qsizetype(k) * n + i])); }
    there_.resize(n);
    for (quint32 i = 0; i < n; ++i) there_[i] = uint8_t(all[qsizetype(n) * 3 + i / 8]) >> (i % 8) & 1;
    return true;
}

// The parts. Halves of a second are described by five numbers (bass, mids, highs, how much begins in them, how much of that in the bass); a part ends where
// the eight seconds after differ most from the eight before, and the exact place is the hundredth where the sound changes most.
std::vector<Part> Tune::parts() const
{
    std::vector<Part> out;
    const int total = int(std::min(there_.size(), size_t(length_ * 100))), cell = 50, n = total / cell;
    if (n < 40) return out;
    std::vector<std::array<double, 5>> x(size_t(n), std::array<double, 5>{});
    for (int i = 0; i < n; ++i) for (int b = 0; b < 3; ++b) {
        double s = 0, up = 0;
        for (int k = i * cell; k < (i + 1) * cell; ++k) { const double v = large(q_[b][size_t(k)]); s += v * v; if (k) up += std::max(0, int(q_[b][size_t(k)]) - int(q_[b][size_t(k - 1)]) - 2); }
        x[size_t(i)][size_t(b)] = 20 * std::log10(std::sqrt(s / cell) + 1e-7);
        x[size_t(i)][3] += up; if (b == 0) x[size_t(i)][4] = up;
    }
    for (size_t k = 0; k < 5; ++k) { // against the song's own strong places
        std::vector<double> v; for (const auto& a : x) v.push_back(a[k]);
        const double top = middle(v, 0.92);
        for (auto& a : x) a[k] = k < 3 ? std::clamp(1 + (a[k] - top) / 30, 0.0, 1.1) : std::clamp(a[k] / std::max(1.0, top), 0.0, 1.3);
    }
    std::vector<std::array<double, 5>> sum(size_t(n) + 1, std::array<double, 5>{});
    for (int i = 0; i < n; ++i) for (size_t k = 0; k < 5; ++k) sum[size_t(i) + 1][k] = sum[size_t(i)][k] + x[size_t(i)][k];
    auto mean = [&](int a, int b) { std::array<double, 5> m{}; a = std::max(0, a); b = std::min(n, b); for (size_t k = 0; k < 5; ++k) m[k] = b > a ? (sum[size_t(b)][k] - sum[size_t(a)][k]) / (b - a) : 0; return m; };
    static constexpr double kWeight[5] = {1.5, 1, 0.8, 0.6, 0.7};
    auto apart = [&](const std::array<double, 5>& a, const std::array<double, 5>& b) { double s = 0; for (size_t k = 0; k < 5; ++k) s += kWeight[k] * (a[k] - b[k]) * (a[k] - b[k]); return std::sqrt(s); };
    std::vector<double> change(size_t(n), 0.0);
    for (int i = 6; i < n - 6; ++i) change[size_t(i)] = 0.5 * apart(mean(i - 16, i), mean(i, i + 16)) + 0.5 * apart(mean(i - 7, i), mean(i, i + 7));
    std::vector<int> cuts;
    for (;;) { // the greatest first, none closer than seven seconds to another
        int best = -1;
        for (int i = 6; i < n - 6; ++i) { bool free = true; for (int c : cuts) free &= std::abs(c - i) >= 14; if (free && change[size_t(i)] > 0.17 && (best < 0 || change[size_t(i)] > change[size_t(best)])) best = i; }
        if (best < 0 || cuts.size() > 40) break;
        cuts.push_back(best);
    }
    std::sort(cuts.begin(), cuts.end());
    std::vector<double> edge{0};
    for (int c : cuts) {
        const bool louder = mean(c, c + 8)[0] + mean(c, c + 8)[1] > mean(c - 8, c)[0] + mean(c - 8, c)[1];
        double best = -1e9; int at = c * cell;
        for (int k = std::max(60, (c - 3) * cell); k < std::min(total - 60, (c + 3) * cell); ++k) {
            double s = 0;
            for (int b = 0; b < 3; ++b) { double before = 0, after = 0; for (int j = 1; j <= 40; j += 2) { before += q_[b][size_t(k - j)]; after += q_[b][size_t(k + j - 1)]; } s += (b == 0 ? 1.5 : 1) * (after - before); s += 6.0 * (louder ? 1 : 0) * std::max(0, int(q_[b][size_t(k)]) - int(q_[b][size_t(k - 3)])) * 0.5; }
            if (!louder) s = -s;
            if (s > best) { best = s; at = k; }
        }
        if (at / 100.0 > edge.back() + 4) edge.push_back(at / 100.0);
    }
    edge.push_back(total / 100.0);
    std::vector<std::array<double, 5>> what;
    double most = 0;
    for (size_t i = 0; i + 1 < edge.size(); ++i) { what.push_back(mean(int(edge[i] * 2 + 0.99), int(edge[i + 1] * 2))); most = std::max(most, 0.5 * what[i][0] + 0.3 * what[i][1] + 0.2 * what[i][2]); }
    for (size_t i = 0; i < what.size(); ++i) {
        Part p; p.from = edge[i]; p.to = edge[i + 1];
        const double loud = 0.5 * what[i][0] + 0.3 * what[i][1] + 0.2 * what[i][2];
        p.strong = float(std::clamp(1 - (most - loud) / 0.5, 0.0, 1.0));
        p.kind = loud > most - 0.085 && what[i][0] > 0.80 ? Part::Loud : loud < most - 0.26 ? Part::Quiet : Part::Middle;
        out.push_back(p);
    }
    for (size_t i = 0; i + 1 < out.size();) { // two of a kind that hardly differ are one
        if (out[i].kind == out[i + 1].kind && out[i].kind != Part::Loud && apart(what[i], what[i + 1]) < 0.22) { out[i].to = out[i + 1].to; out[i].strong = std::max(out[i].strong, out[i + 1].strong); out.erase(out.begin() + std::ptrdiff_t(i) + 1); what.erase(what.begin() + std::ptrdiff_t(i) + 1); }
        else ++i;
    }
    for (size_t i = 0; i + 1 < out.size(); ++i) if (out[i + 1].kind == Part::Loud && out[i].kind != Part::Loud) { // what leads up to a great part: more and more begins in it, or the bass is held back
        const int a = int(out[i].from * 2), b = int(out[i].to * 2), m = std::max(a, b - 16);
        const auto early = mean(m, (m + b) / 2), late = mean((m + b) / 2, b);
        const bool rises = late[3] > early[3] + 0.06 || late[2] + late[1] > early[2] + early[1] + 0.06, held = what[i][0] < what[i + 1][0] - 0.10;
        if (b - a >= 8 && (rises || held)) {
            if (out[i].to - out[i].from > 20) { Part lead = out[i]; lead.from = out[i].to - 14; out[i].to = lead.from; lead.kind = Part::Build; out.insert(out.begin() + std::ptrdiff_t(i) + 1, lead); what.insert(what.begin() + std::ptrdiff_t(i) + 1, what[i]); ++i; }
            else out[i].kind = Part::Build;
        }
    }
    int groups = 0, last = -1;
    for (size_t i = 0; i < out.size(); ++i) if (out[i].kind == Part::Loud) {
        for (size_t k = 0; k < i && out[i].alike < 0; ++k) if (out[k].kind == Part::Loud && apart(what[i], what[k]) < 0.16) out[i].alike = out[k].alike;
        if (out[i].alike < 0) out[i].alike = groups++;
        if (out[i].to - out[i].from > 9) last = int(i);
    }
    if (last >= 0 && out[size_t(last)].from > 0.45 * length_) out[size_t(last)].last = true;
    return out;
}

QString Shelf::fileOf(const QString& key) const { return folder_.isEmpty() || key.trimmed().isEmpty() ? QString() : folder_ + '/' + QString::fromLatin1(QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Sha1).toHex().left(24)) + QStringLiteral(".tune"); }
Shelf::Count Shelf::count() const { Count c; if (!folder_.isEmpty()) for (const QFileInfo& f : QDir(folder_).entryInfoList({QStringLiteral("*.tune")}, QDir::Files)) { ++c.songs; c.bytes += f.size(); } return c; }
void Shelf::clear() const { if (!folder_.isEmpty()) for (const QFileInfo& f : QDir(folder_).entryInfoList({QStringLiteral("*.tune")}, QDir::Files)) QFile::remove(f.filePath()); }
void Shelf::tidy() const
{
    if (folder_.isEmpty()) return;
    const QFileInfoList all = QDir(folder_).entryInfoList({QStringLiteral("*.tune")}, QDir::Files, QDir::Time); // the latest first
    qint64 sum = 0;
    for (const QFileInfo& f : all) if ((sum += f.size()) > kMost) QFile::remove(f.filePath());
}
