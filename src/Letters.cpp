#include "Letters.h"
#include <QDir>
#include <QFile>
#include <QFont>
#include <QFontMetricsF>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>
#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <thread>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Globalization.h>
#include <winrt/Windows.Graphics.Imaging.h>
#include <winrt/Windows.Media.Ocr.h>
#include <winrt/Windows.Storage.Streams.h>

namespace {

struct Glyph {
    int x0, x1, y0, y1, channel, level;
    bool bright;       // lighter than what is around it
    float steady;      // how little it changes with the threshold (0: not at all)
    float rgb[3];
    std::vector<int> px;
    std::vector<int> full; // the same at a threshold that keeps its thin strokes, if there is one, and which that was
    int fullChannel = 0, fullLevel = 0;
    int w() const { return x1 - x0 + 1; }
    int h() const { return y1 - y0 + 1; }
};
struct Line {
    std::vector<int> of; // glyphs
    int x0 = 1 << 20, x1 = -1, y0 = 1 << 20, y1 = -1;
    float size = 0;      // height of its letters
    QString text;
    float artist = 0, title = 0; // how much of the name / of the title it holds
    float worth = 0;
    int which = 0;       // of the titles
    int w() const { return x1 - x0 + 1; }
    int h() const { return y1 - y0 + 1; }
};

constexpr float kName = 0.7f; // from here on it is the artist's name

QString plain(const QString& s) { QString o; for (const QChar c : s.toUpper()) if (c.isLetterOrNumber()) o += c; return o; }

// Windows' text recognition. Must run on a thread of its own (see readLettering).
class Reader {
public:
    explicit Reader(bool chinese)
    {
        using winrt::Windows::Media::Ocr::OcrEngine;
        try { engine_ = OcrEngine::TryCreateFromLanguage(winrt::Windows::Globalization::Language(chinese ? L"zh-Hans-CN" : L"en-US")); } catch (const winrt::hresult_error&) {}
        if (!engine_) try { engine_ = OcrEngine::TryCreateFromUserProfileLanguages(); } catch (const winrt::hresult_error&) {}
    }
    QString read(const QImage& picture)
    {
        if (!engine_) return {};
        try {
            using namespace winrt::Windows::Graphics::Imaging;
            const QImage img = picture.convertToFormat(QImage::Format_Grayscale8);
            winrt::Windows::Storage::Streams::Buffer buffer(uint32_t(img.width() * img.height()));
            buffer.Length(buffer.Capacity());
            for (int y = 0; y < img.height(); ++y) memcpy(buffer.data() + size_t(y) * img.width(), img.constScanLine(y), size_t(img.width()));
            const auto bitmap = SoftwareBitmap::CreateCopyFromBuffer(buffer, BitmapPixelFormat::Gray8, img.width(), img.height());
            return QString::fromStdWString(std::wstring(engine_.RecognizeAsync(bitmap).get().Text()));
        } catch (const winrt::hresult_error&) { return {}; }
    }

private:
    winrt::Windows::Media::Ocr::OcrEngine engine_{nullptr};
};

// How much of b is in a, in order (0 .. 1). Recognition takes I for L or 1, O for 0: these count as the same.
float holds(QString a, QString b)
{
    auto same = [](QString& s) { for (QChar& c : s) { if (c == '1' || c == 'L' || c == '|' || c == 'J') c = 'I'; else if (c == '0' || c == 'Q' || c == 'D') c = 'O'; else if (c == '5') c = 'S'; else if (c == '8') c = 'B'; else if (c == 'V') c = 'U'; } };
    same(a); same(b);
    if (a.isEmpty() || b.isEmpty()) return 0;
    std::vector<int> row(size_t(b.size()) + 1, 0);
    for (const QChar c : a) {
        int last = 0;
        for (int j = 1; j <= b.size(); ++j) { const int up = row[j]; row[j] = c == b[j - 1] ? last + 1 : std::max(row[j], row[j - 1]); last = up; }
    }
    // Letters strewn in a long text are no match.
    return float(row.back()) / float(std::max<double>(b.size(), a.size() * 0.75));
}

// Shapes that stay the same over several thresholds, in one channel, light on dark or dark on light.
void steadyShapes(const std::vector<uchar>& v, int W, int H, int channel, bool bright, std::vector<Glyph>& out)
{
    constexpr int kStep = 11, kFrom = 22, kLevels = 20;
    const int N = W * H;
    struct Part { int x0, x1, y0, y1, n, first; };
    std::array<std::vector<int>, 3> label;
    std::array<std::vector<Part>, 3> parts;
    std::vector<int> todo;
    auto split = [&](int k, int slot) {
        const int t = kFrom + k * kStep;
        auto& l = label[slot];
        auto& ps = parts[slot];
        l.assign(N, -1);
        ps.clear();
        auto in = [&](int i) { return bright ? v[i] > t : v[i] < 255 - t; };
        for (int i = 0; i < N; ++i) {
            if (l[i] >= 0 || !in(i)) continue;
            const int id = int(ps.size());
            Part p{W, -1, H, -1, 0, i};
            l[i] = id;
            todo.assign(1, i);
            while (!todo.empty()) {
                const int q = todo.back(), x = q % W, y = q / W;
                todo.pop_back();
                ++p.n;
                p.x0 = std::min(p.x0, x); p.x1 = std::max(p.x1, x); p.y0 = std::min(p.y0, y); p.y1 = std::max(p.y1, y);
                if (x > 0 && l[q - 1] < 0 && in(q - 1)) { l[q - 1] = id; todo.push_back(q - 1); }
                if (x < W - 1 && l[q + 1] < 0 && in(q + 1)) { l[q + 1] = id; todo.push_back(q + 1); }
                if (y > 0 && l[q - W] < 0 && in(q - W)) { l[q - W] = id; todo.push_back(q - W); }
                if (y < H - 1 && l[q + W] < 0 && in(q + W)) { l[q + W] = id; todo.push_back(q + W); }
            }
            ps.push_back(p);
        }
    };
    split(0, 0);
    split(1, 1);
    for (int k = 1; k + 1 < kLevels; ++k) {
        const int before = (k - 1) % 3, now = k % 3, after = (k + 1) % 3;
        split(k + 1, after);
        // A higher threshold leaves less: the deepest pixel of a shape is needed to find it again there.
        std::vector<int> biggest(parts[now].size(), 0);
        for (int i = 0; i < N; ++i) if (label[after][i] >= 0 && label[now][i] >= 0) biggest[label[now][i]] = std::max(biggest[label[now][i]], parts[after][label[after][i]].n);
        for (int id = 0; id < int(parts[now].size()); ++id) {
            const Part& p = parts[now][id];
            const int w = p.x1 - p.x0 + 1, h = p.y1 - p.y0 + 1;
            const bool bar = h >= 4 && w >= 2 * h && w < W * 0.15; // a stroke of a letter drawn in pieces
            if ((h < H * 0.014 && !bar) || h > H * 0.36 || w > W * 0.92 || p.n < 14 || w > h * 14 || h > w * 12) continue;
            if (p.x0 == 0 || p.y0 == 0 || p.x1 == W - 1 || p.y1 == H - 1 || p.n < 0.10 * w * h) continue;
            const int more = parts[before][label[before][p.first]].n;
            const float steady = float(more - biggest[id]) / p.n;
            if (steady > 0.55f) continue;
            Glyph g{p.x0, p.x1, p.y0, p.y1, channel, kFrom + k * kStep, bright, steady, {0, 0, 0}, {}, {}};
            g.px.reserve(p.n);
            for (int y = p.y0; y <= p.y1; ++y) for (int x = p.x0; x <= p.x1; ++x) if (label[now][y * W + x] == id) g.px.push_back(y * W + x);
            out.push_back(std::move(g));
        }
    }
}

// The same shape is found at many thresholds: the steadiest stands for all.
std::vector<Glyph> once(std::vector<Glyph> all)
{
    std::sort(all.begin(), all.end(), [](const Glyph& a, const Glyph& b) { return a.steady < b.steady; });
    std::vector<Glyph> out;
    for (Glyph& g : all) {
        bool known = false;
        for (Glyph& o : out) {
            if (o.x0 > g.x1 || g.x0 > o.x1 || o.y0 > g.y1 || g.y0 > o.y1) continue;
            const double in = double(std::min(o.x1, g.x1) - std::max(o.x0, g.x0) + 1) * (std::min(o.y1, g.y1) - std::max(o.y0, g.y0) + 1);
            if (in / (double(o.w()) * o.h() + double(g.w()) * g.h() - in) > 0.66) {
                known = true;
                if (g.px.size() > std::max(o.px.size(), o.full.size()) && g.px.size() < o.px.size() * 2.8 && g.steady < o.steady + 0.16f && g.bright == o.bright) { o.full = g.px; o.fullChannel = g.channel; o.fullLevel = g.level; }
                break;
            }
        }
        if (!known) out.push_back(std::move(g));
        if (out.size() > 2500) break;
    }
    return out;
}

bool alike(const Glyph& a, const Glyph& b, float far)
{
    float d = 0;
    for (int k = 0; k < 3; ++k) d = std::max(d, std::abs(a.rgb[k] - b.rgb[k]));
    return a.bright == b.bright && d < far;
}

// Whether b lies over a (so that both cannot be letters of one line).
bool covers(const Glyph& a, const Glyph& b)
{
    const int x = std::min(a.x1, b.x1) - std::max(a.x0, b.x0) + 1, y = std::min(a.y1, b.y1) - std::max(a.y0, b.y0) + 1;
    return x > 0 && y > 0 && double(x) * y > 0.4 * std::min(double(a.w()) * a.h(), double(b.w()) * b.h());
}

void measure(Line& l, const std::vector<Glyph>& gs)
{
    l.x0 = l.y0 = 1 << 20; l.x1 = l.y1 = -1;
    for (int i : l.of) { const Glyph& g = gs[i]; l.x0 = std::min(l.x0, g.x0); l.x1 = std::max(l.x1, g.x1); l.y0 = std::min(l.y0, g.y0); l.y1 = std::max(l.y1, g.y1); }
}

std::vector<Line> linesOf(const std::vector<Glyph>& gs)
{
    std::vector<int> group(gs.size()), byX(gs.size());
    std::iota(group.begin(), group.end(), 0);
    std::iota(byX.begin(), byX.end(), 0);
    std::sort(byX.begin(), byX.end(), [&](int a, int b) { return gs[a].x0 < gs[b].x0; });
    auto root = [&](int i) { while (group[i] != i) i = group[i] = group[group[i]]; return i; };
    for (size_t n = 0; n < byX.size(); ++n) for (size_t m = n + 1; m < byX.size(); ++m) {
        const Glyph& a = gs[byX[n]], & b = gs[byX[m]];
        const int high = std::max(a.h(), b.h()), low = std::min(a.h(), b.h());
        if (high < 9) continue;
        if (b.x0 - a.x1 > 230) { if (b.x0 - a.x0 > 800) break; continue; }
        if (b.x0 - a.x1 > high * 2.1 || b.x0 < a.x0 + a.w() * 0.5) continue; // widely spaced capitals are still one word
        if (low < high * 0.72) continue;
        if (std::abs(a.y1 - b.y1) > high * 0.16 || std::abs(a.y0 - b.y0) > high * 0.24) continue; // one baseline, one height
        if (!alike(a, b, 62)) continue;
        group[root(byX[m])] = root(byX[n]);
    }
    std::vector<Line> out;
    std::vector<int> at(gs.size(), -1);
    for (int i = 0; i < int(gs.size()); ++i) {
        const int r = root(i);
        if (at[r] < 0) { at[r] = int(out.size()); out.emplace_back(); }
        out[at[r]].of.push_back(i);
    }
    for (Line& l : out) {
        // One letter is often there twice (found in two channels, a little larger in one): the larger stays.
        std::sort(l.of.begin(), l.of.end(), [&](int a, int b) { return gs[a].w() * gs[a].h() > gs[b].w() * gs[b].h(); });
        std::vector<int> keep;
        for (int i : l.of) if (std::none_of(keep.begin(), keep.end(), [&](int k) { return covers(gs[k], gs[i]); })) keep.push_back(i);
        l.of = std::move(keep);
        std::vector<int> hs;
        for (int i : l.of) hs.push_back(gs[i].h());
        std::nth_element(hs.begin(), hs.begin() + hs.size() / 2, hs.end());
        l.size = float(hs[hs.size() / 2]);
        measure(l, gs);
    }
    out.erase(std::remove_if(out.begin(), out.end(), [](const Line& l) { return l.w() < l.size * 1.5f; }), out.end());
    return out;
}

// The line alone, black on white, as a page for the recognition.
QImage page(const Line& l, const std::vector<Glyph>& gs, int W, bool full = false)
{
    const int pad = int(l.size * 0.6f) + 4;
    // Letters set far apart are not taken for a word: they are moved together, with a space where the gap is much wider.
    std::vector<int> in(l.of), shift(l.of.size(), 0), gaps;
    std::sort(in.begin(), in.end(), [&](int a, int b) { return gs[a].x0 < gs[b].x0; });
    int end = gs[in[0]].x1;
    for (size_t n = 1; n < in.size(); ++n) { if (gs[in[n]].x0 > end) gaps.push_back(gs[in[n]].x0 - end); end = std::max(end, gs[in[n]].x1); }
    std::sort(gaps.begin(), gaps.end());
    const float usual = gaps.empty() ? 0.f : float(gaps[gaps.size() / 2]), tight = l.size * 0.16f;
    end = gs[in[0]].x1;
    int moved = 0;
    for (size_t n = 1; n < in.size(); ++n) {
        const int gap = gs[in[n]].x0 - end;
        if (usual > l.size * 0.35f && gap > 0) moved += gap - int(gap > usual * 1.8f ? l.size * 0.6f : tight);
        shift[n] = moved;
        end = std::max(end, gs[in[n]].x1);
    }
    QImage img(l.w() - moved + 2 * pad, l.h() + 2 * pad, QImage::Format_Grayscale8);
    img.fill(255);
    for (size_t n = 0; n < in.size(); ++n) for (int p : full && !gs[in[n]].full.empty() ? gs[in[n]].full : gs[in[n]].px) {
        const int x = p % W - l.x0 - shift[n] + pad, y = p / W - l.y0 + pad;
        if (x >= 0 && y >= 0 && x < img.width() && y < img.height()) img.scanLine(y)[x] = 0;
    }
    const double k = std::clamp(46.0 / l.size, 0.4, 4.0);
    return img.scaled(std::max(48, int(img.width() * k)), std::max(48, int(img.height() * k)), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
}

// Set in a heavy type, in lines of about the same length.
Lettering typeset(const QString& text)
{
    const QStringList words = text.toUpper().split(' ', Qt::SkipEmptyParts);
    const int rows = text.size() <= 9 || words.size() < 2 ? 1 : text.size() <= 24 ? 2 : 3;
    QStringList lines;
    const double each = double(text.size()) / rows;
    QString now;
    for (const QString& w : words) {
        if (!now.isEmpty() && lines.size() < rows - 1 && now.size() + w.size() / 2.0 > each) { lines << now; now.clear(); }
        now += (now.isEmpty() ? "" : " ") + w;
    }
    lines << now;
    QFont font(QStringLiteral("Arial Black"));
    font.setPixelSize(170);
    QPainterPath all;
    double y = 0;
    for (const QString& l : lines) {
        QPainterPath p;
        p.addText(0, 0, font, l);
        const QRectF r = p.boundingRect();
        all.addPath(p.translated(-r.center().x(), y));
        y += 146;
    }
    const QRectF r = all.boundingRect();
    QImage img(int(r.width()) + 8, int(r.height()) + 8, QImage::Format_Grayscale8);
    img.fill(0);
    { QPainter p(&img); p.setRenderHint(QPainter::Antialiasing); p.translate(4 - r.x(), 4 - r.y()); p.fillPath(all, Qt::white); }
    Lettering out;
    out.w = img.width(); out.h = img.height();
    out.mask.resize(size_t(out.w) * out.h);
    for (int row = 0; row < out.h; ++row) for (int x = 0; x < out.w; ++x) out.mask[size_t(row) * out.w + x] = img.constScanLine(row)[x] > 127;
    out.text = lines.join('\n');
    return out;
}

Lettering work(const QImage& cover, const QStringList& artists, const QStringList& given, const QString& dump)
{
    QImage img = cover.convertToFormat(QImage::Format_RGB888);
    const int longest = std::max(img.width(), img.height());
    if (longest != 640) img = img.scaled(img.width() * 640 / longest, img.height() * 640 / longest, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    const int W = img.width(), H = img.height(), N = W * H;
    std::array<std::vector<uchar>, 4> plane;
    for (auto& p : plane) p.resize(N);
    for (int y = 0; y < H; ++y) {
        const uchar* row = img.constScanLine(y);
        for (int x = 0; x < W; ++x) {
            for (int k = 0; k < 3; ++k) plane[k][y * W + x] = row[x * 3 + k];
            plane[3][y * W + x] = uchar((row[x * 3] * 77 + row[x * 3 + 1] * 150 + row[x * 3 + 2] * 29) >> 8);
        }
    }
    std::array<std::vector<Glyph>, 8> some;
    {
        std::vector<std::thread> hands;
        for (int k = 0; k < 8; ++k) hands.emplace_back([&, k] { steadyShapes(plane[k / 2], W, H, k / 2, k % 2, some[k]); });
        for (std::thread& t : hands) t.join();
    }
    std::vector<Glyph> all, bars;
    for (auto& s : some) for (Glyph& g : s) {
        double sum[3] = {};
        for (int p : g.px) for (int k = 0; k < 3; ++k) sum[k] += plane[k][p];
        for (int k = 0; k < 3; ++k) g.rgb[k] = float(sum[k] / g.px.size());
        (g.h() < H * 0.014 ? bars : all).push_back(std::move(g));
    }
    std::vector<Glyph> gs = once(std::move(all));
    std::vector<Line> lines = linesOf(gs);
    std::sort(bars.begin(), bars.end(), [](const Glyph& a, const Glyph& b) { return a.steady < b.steady; }); // only to be taken into a line
    for (size_t i = 0; i < bars.size() && i < 4000 && bars[i].steady < 0.35f; ++i) gs.push_back(std::move(bars[i]));

    // What is expected to stand there: "(feat. ...)", "- Single" and the like left out.
    QStringList titles;
    for (QString t : given) {
        t.remove(QRegularExpression(QStringLiteral("[\\(\\[].*$"))).remove(QRegularExpression(QStringLiteral("\\s+-\\s+.*$")));
        if (t = t.simplified(); !plain(t).isEmpty() && !titles.contains(t)) titles << t;
    }

    std::sort(lines.begin(), lines.end(), [](const Line& a, const Line& b) { return a.w() * a.size * std::min<size_t>(a.of.size(), 12) > b.w() * b.size * std::min<size_t>(b.of.size(), 12); });
    if (lines.size() > 60) lines.resize(60);
    bool chinese = false;
    for (const QChar c : given.join(' ') + artists.join(' ')) chinese = chinese || (c.unicode() >= 0x3040 && c.unicode() < 0xA000);
    Reader reader(chinese);
    for (Line& l : lines) {
        // Parts of a drawn name that are no letters (an emblem in its middle): same colour, between its letters.
        const std::vector<int> letters = l.of;
        l.text = reader.read(page(l, gs, W));
        for (int i = 0; i < int(gs.size()); ++i) {
            const Glyph& g = gs[i];
            if (std::find(l.of.begin(), l.of.end(), i) != l.of.end() || !alike(g, gs[l.of[0]], 48)) continue;
            const float mx = (g.x0 + g.x1) / 2.f;
            if (mx < l.x0 - l.size * 0.2f || mx > l.x1 + l.size * 0.2f || g.y1 < l.y0 || g.y0 > l.y1) continue;
            if (g.h() > l.size * 3.2f || g.w() > l.size * 3.5f || (g.h() < l.size * 0.3f && g.w() < l.size * 0.35f)) continue;
            if (g.h() < l.size * 0.3f ? g.y0 < l.y0 - 2 || g.y1 > l.y1 + 2 : std::min(g.y1, l.y1) - std::max(g.y0, l.y0) < l.size * 0.3f) continue;
            if (std::none_of(l.of.begin(), l.of.end(), [&](int j) { return covers(gs[j], g); })) l.of.push_back(i); // else another reading of the same thing
        }
        measure(l, gs);
        // Read with and without them, thin and full: whichever says more.
        auto much = [&](const QString& s) { float m = 0; for (const QString& a : artists) m = std::max(m, holds(plain(s), plain(a))); for (const QString& a : titles) m = std::max(m, holds(plain(s), plain(a))); return m; };
        for (int how = l.of.size() > letters.size() ? 0 : 1; how < 3 && much(l.text) < 0.95f; ++how) {
            QImage piece;
            if (how == 2) { // the cover itself there
                const double up = double(cover.width()) / W, k = std::clamp(46.0 / l.size, 0.5, 5.0);
                const int pad = int(l.size * 0.8f);
                const QRect r = QRect(l.x0 - pad, l.y0 - pad, l.w() + 2 * pad, l.h() + 2 * pad) & QRect(0, 0, W, H);
                piece = cover.copy(QRect(int(r.x() * up), int(r.y() * up), int(r.width() * up), int(r.height() * up))).scaled(int(r.width() * k), int(r.height() * k), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
            }
            const QString again = reader.read(how == 2 ? piece : page(l, gs, W, how == 1));
            if (much(again) > much(l.text) || l.text.isEmpty()) l.text = again;
        }
        const QString t = plain(l.text);
        for (const QString& a : artists) l.artist = std::max(l.artist, holds(t, plain(a)));
        for (int n = 0; n < titles.size(); ++n) {
            float much = holds(t, plain(titles[n]));
            for (const QString& word : titles[n].split(' ', Qt::SkipEmptyParts)) if (plain(word).size() >= 3 && t.contains(plain(word))) much = std::max(much, 0.6f);
            if (much > l.title) { l.title = much; l.which = n; }
        }
        const bool words = t.size() >= 3;
        // Not readable (a drawn name often is not): then it must look like a line of type.
        float uneven = 0;
        for (int i : l.of) uneven = std::max(uneven, std::abs(gs[i].h() - l.size) / l.size);
        const bool type = l.of.size() >= 5 && uneven < 0.14f;
        // Large letters count, not long lines of small print.
        l.worth = std::min(float(l.w()), 9 * l.size) * l.size * (l.artist > kName ? 3.f : l.title > 0.55f ? 2.2f : words ? 0.5f : type ? 0.25f : 0.f);
    }
    int best = -1;
    for (int i = 0; i < int(lines.size()); ++i) if (lines[i].worth > 0 && (best < 0 || lines[i].worth > lines[best].worth)) best = i;

    if (!dump.isEmpty()) {
        QDir().mkpath(dump);
        QImage show = img.convertToFormat(QImage::Format_RGB32);
        QPainter p(&show);
        QFile log(dump + "/letters.txt");
        if (log.open(QIODevice::WriteOnly | QIODevice::Text))
            for (int i = 0; i < int(lines.size()); ++i) {
                const Line& l = lines[i];
                log.write(QStringLiteral("%1 [%2 %3 %4 %5] size %6, %7 shapes, \"%8\" artist %9").arg(i).arg(l.x0).arg(l.y0).arg(l.x1).arg(l.y1).arg(l.size).arg(l.of.size()).arg(l.text).arg(l.artist, 0, 'f', 2).toUtf8());
                log.write(QStringLiteral(" title %1 worth %2%3\n").arg(l.title, 0, 'f', 2).arg(l.worth, 0, 'f', 0).arg(i == best ? "  <--" : "").toUtf8());
                p.setPen(QPen(i == best ? Qt::green : l.worth > 0 ? Qt::yellow : Qt::red, 1));
                p.drawRect(l.x0, l.y0, l.w(), l.h());
            }
        p.end();
        show.save(dump + "/letters.png");
    }
    if (best < 0 || lines[best].w() * lines[best].size < N * 0.0012f) return {};
    const bool sure = lines[best].artist > kName || lines[best].title > 0.55f;
    if (!sure && lines[best].w() * lines[best].size < N * 0.01f) return {}; // small print of someone else

    // The lines right above and below belong to it, if they are text as well.
    std::vector<int> block{best};
    for (bool grew = true; grew;) {
        grew = false;
        for (int i = 0; i < int(lines.size()); ++i) {
            const Line& l = lines[i];
            if (l.worth <= 0 || std::find(block.begin(), block.end(), i) != block.end() || l.size < lines[best].size * 0.3f) continue;
            const bool same = l.size > lines[best].size * 0.75f && l.size < lines[best].size * 1.33f && alike(gs[l.of[0]], gs[lines[best].of[0]], 60); // set as the first line is
            if (sure && l.artist <= kName && l.title <= 0.5f && !same) continue;
            bool near = false, over = false;
            for (int j : block) {
                const Line& b = lines[j];
                const int across = std::min(b.x1, l.x1) - std::max(b.x0, l.x0), gap = std::max(b.y0, l.y0) - std::min(b.y1, l.y1);
                const int level = std::min(b.y1, l.y1) - std::max(b.y0, l.y0);
                if (across > 0 && level > 0.45f * std::min(l.size, b.size)) over = true; // another reading of the same line
                if (across > 0.3f * std::min(b.w(), l.w()) && gap < 1.3f * std::max(b.size, l.size)) near = true;
                if (level > 0.6f * std::min(l.size, b.size) && -across < 2.2f * std::max(b.size, l.size) && l.size > 0.7f * b.size) near = true;
            }
            if (near && !over) { block.push_back(i); grew = true; }
        }
    }
    QString read;
    for (int i : block) read += plain(lines[i].text) + ' ';

    // The title, but not all of it to be seen (something stands in front): set anew, whole.
    bool artist = false;
    for (int i : block) artist = artist || lines[i].artist > kName;
    const QString title = titles.value(lines[best].which);
    const QString wanted = plain(title);
    if (!artist && sure && title.size() <= 34) {
        bool whole = true;
        for (const QString& word : title.split(' ', Qt::SkipEmptyParts)) {
            const QString w = plain(word);
            float most = read.contains(w) ? 1.f : 0.f;
            for (const QString& r : read.split(' ', Qt::SkipEmptyParts)) most = std::max(most, r.contains(w) ? 1.f : holds(r, w));
            if (holds(QString(read).remove(' '), wanted) > 0.95f) most = 1;
            whole = whole && most > 0.88f;
        }
        if (!whole) {
            Lettering out = typeset(title);
            out.note = QStringLiteral("the title, set anew (on the cover only \"%1\" can be read)").arg(read.simplified());
            return out;
        }
    }

    // Cut out of the cover at its full size, with the same thresholds.
    int x0 = W, x1 = 0, y0 = H, y1 = 0;
    for (int i : block) { x0 = std::min(x0, lines[i].x0); x1 = std::max(x1, lines[i].x1); y0 = std::min(y0, lines[i].y0); y1 = std::max(y1, lines[i].y1); }
    for (int i : block) for (int g : lines[i].of) for (int p : gs[g].full) { x0 = std::min(x0, p % W); x1 = std::max(x1, p % W); y0 = std::min(y0, p / W); y1 = std::max(y1, p / W); }
    x0 = std::max(0, x0 - 3); y0 = std::max(0, y0 - 3); x1 = std::min(W - 1, x1 + 3); y1 = std::min(H - 1, y1 + 3);
    const double up = double(cover.width()) / W;
    const double scale = std::clamp(900.0 / (x1 - x0 + 1), 1.0, 8.0);
    Lettering out;
    out.w = int((x1 - x0 + 1) * scale); out.h = int((y1 - y0 + 1) * scale);
    const QImage cut = cover.convertToFormat(QImage::Format_RGB888).copy(QRect(int(x0 * up), int(y0 * up), int((x1 - x0 + 1) * up), int((y1 - y0 + 1) * up))).scaled(out.w, out.h, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    out.mask.assign(size_t(out.w) * out.h, 0);
    std::vector<int> owner(N, -1);
    for (int i : block) for (int g : lines[i].of) for (int p : gs[g].full.empty() ? gs[g].px : gs[g].full) // and one pixel around it
        for (int dy = -1; dy <= 1; ++dy) for (int dx = -1; dx <= 1; ++dx) { const int x = p % W + dx, y = p / W + dy; if (x >= 0 && y >= 0 && x < W && y < H && owner[y * W + x] < 0) owner[y * W + x] = g; }
    for (int y = 0; y < out.h; ++y) {
        const uchar* row = cut.constScanLine(y);
        for (int x = 0; x < out.w; ++x) {
            const int own = owner[std::min(H - 1, y0 + int(y / scale)) * W + std::min(W - 1, x0 + int(x / scale))];
            if (own < 0) continue;
            const Glyph& g = gs[own];
            const uchar* c = row + x * 3;
            const int channel = g.full.empty() ? g.channel : g.fullChannel, level = g.full.empty() ? g.level : g.fullLevel;
            const int v = channel < 3 ? c[channel] : (c[0] * 77 + c[1] * 150 + c[2] * 29) >> 8;
            out.mask[size_t(y) * out.w + x] = g.bright ? v > level : v < 255 - level;
        }
    }
    out.text = read.simplified();
    out.note = QStringLiteral("the lettering on the cover, \"%1\"").arg(out.text);
    return out;
}

} // namespace

Lettering readLettering(const QImage& cover, const QStringList& artists, const QStringList& titles, const QString& dump)
{
    Lettering out;
    if (cover.isNull()) return out;
    std::thread([&] { // the recognition waits for its answers, which the window's thread must not
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
        out = work(cover, artists, titles, dump);
        winrt::uninit_apartment();
    }).join();
    if (out.found() && !dump.isEmpty()) {
        QImage show(out.w, out.h, QImage::Format_Grayscale8);
        for (int y = 0; y < out.h; ++y) for (int x = 0; x < out.w; ++x) show.scanLine(y)[x] = out.mask[size_t(y) * out.w + x] ? 255 : 0;
        show.save(dump + "/lettering.png");
    }
    return out;
}
