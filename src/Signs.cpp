#include "Signs.h"
#include <QFont>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>
#include <algorithm>
#include <cmath>

namespace {
// Draws on the two layers of the sheet and finds room there.
class Sheet {
public:
    Sheet() : first(kSheet, kSheet, QImage::Format_Grayscale8), second(kSheet, kSheet, QImage::Format_Grayscale8)
    {
        first.fill(0);
        second.fill(0);
        one.begin(&first);
        two.begin(&second);
        for (QPainter* p : {&one, &two}) { p->setRenderHint(QPainter::Antialiasing); p->setRenderHint(QPainter::SmoothPixmapTransform); }
    }
    // An empty rectangle of this shape; null when the sheet is full.
    QRectF room(float aspect, float area = 270000)
    {
        int w = int(std::sqrt(area * aspect)), h = int(w / aspect);
        if (w > kSheet - 48) { w = kSheet - 48; h = int(w / aspect); }
        if (h > 900) { h = 900; w = int(h * aspect); }
        // Where it can lie highest: level_ is how far down each strip of 16 is taken.
        const int strips = (w + 24 + 15) / 16;
        int best = 1 << 20, at = -1;
        for (int k = 0; k + strips <= int(level_.size()); ++k) {
            const int y = *std::max_element(level_.begin() + k, level_.begin() + k + strips);
            if (y < best) { best = y; at = k; }
        }
        if (at < 0 || best + h + 24 > kSheet) return {};
        std::fill(level_.begin() + at, level_.begin() + at + strips, best + h + 24);
        return QRectF(at * 16 + 12, best, w, h);
    }
    void add(Signs& to, Sign::What what, int way, const QRectF& r, bool thin = false)
    {
        const float s = 1.f / kSheet;
        to.list.push_back({what, way, float(r.width() / r.height()), float(r.left()) * s, float(r.top()) * s, float(r.right()) * s, float(r.bottom()) * s, thin});
    }
    QImage first, second;
    QPainter one, two;

private:
    std::vector<int> level_ = std::vector<int>(kSheet / 16, 24);
};

QPainterPath line(const QString& text, const QFont& font)
{
    QPainterPath p;
    p.setFillRule(Qt::WindingFill); // some fonts draw letters as strokes that cross
    p.addText(0, 0, font, text);
    return p;
}

// Words put into so many lines of about the same length. Without spaces (Chinese, Japanese): cut between the signs.
QStringList lines(const QString& text, int n)
{
    QStringList words = text.split(' ', Qt::SkipEmptyParts);
    QString glue = QStringLiteral(" ");
    if (words.size() == 1 && text.size() >= 4 && text[0].unicode() > 0x2E7F) { words.clear(); for (QChar c : text) words << QString(c); glue.clear(); }
    if (words.size() < n) return {};
    QStringList best;
    qsizetype least = 1 << 20;
    const int k = int(words.size());
    std::vector<int> cut(size_t(n) + 1);
    cut[0] = 0;
    cut[size_t(n)] = k;
    auto tryAll = [&](auto&& self, int at) -> void {
        if (at == n) {
            QStringList l;
            qsizetype most = 0;
            for (int i = 0; i < n; ++i) { l << words.mid(cut[i], cut[i + 1] - cut[i]).join(glue); most = std::max(most, l.back().size()); if (!glue.isEmpty() && l.back().size() < 2) most += 100; }
            if (most < least) { least = most; best = l; }
            return;
        }
        for (int c = cut[at - 1] + 1; c <= k - (n - at); ++c) { cut[at] = c; self(self, at + 1); }
    };
    if (k <= 14) tryAll(tryAll, 1);
    return least >= 100 ? QStringList() : best; // never a "&" alone
}

// Lines one above the other, each as wide as the block, as on a poster; a short one does not become a giant.
QPainterPath block(const QStringList& text, const QFont& font)
{
    QPainterPath all;
    all.setFillRule(Qt::WindingFill);
    double y = 0;
    for (const QString& t : text) {
        QPainterPath p = line(t, font);
        QRectF b = p.boundingRect();
        if (b.width() < 1 || b.height() < 1) continue;
        double s = 1000 / b.width();
        s = std::min(s, 1000 * 0.62 / b.height());
        p = QTransform::fromScale(s, s).map(p);
        b = p.boundingRect();
        p.translate(500 - b.center().x(), y - b.top());
        all.addPath(p);
        y += b.height() + 55;
    }
    return all;
}

void put(QPainter& on, QPainterPath p, const QRectF& into, double outline = 0)
{
    const QRectF b = p.boundingRect();
    if (b.isEmpty()) return;
    const double s = std::min((into.width() - 2 * outline) / b.width(), (into.height() - 2 * outline) / b.height());
    p = QTransform::fromScale(s, s).map(p);
    const QRectF n = p.boundingRect();
    p.translate(into.center() - n.center());
    if (outline > 0) { on.setPen(QPen(Qt::white, outline, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin)); on.setBrush(Qt::NoBrush); on.drawPath(p.simplified()); }
    else on.fillPath(p, Qt::white);
}

float shape(const QPainterPath& p) { const QRectF b = p.boundingRect(); return b.isEmpty() ? 1.f : float(b.width() / b.height()); }

void set(Sheet& sheet, Signs& out, const QString& text, const QFont& font, Sign::What what)
{
    int way = 0;
    std::vector<QPainterPath> blocks;
    for (int n = 1; n <= 3; ++n) if (const QStringList l = lines(text, n); !l.isEmpty()) blocks.push_back(block(l, font));
    for (size_t k = 0; k < blocks.size(); ++k) {
        const float a = shape(blocks[k]);
        if (a > 9) continue;
        if (QRectF r = sheet.room(a); !r.isNull()) { put(sheet.one, blocks[k], r); sheet.add(out, what, way++, r); }
        if (k == blocks.size() / 2) if (QRectF r = sheet.room(a); !r.isNull()) { put(sheet.one, blocks[k], r, 5); sheet.add(out, what, way++, r, true); } // only its outline
    }
    if (blocks.empty()) return;
    // The same line again and again, one of them full.
    const QPainterPath& one = blocks[blocks.size() > 1 && shape(blocks[0]) > 7 ? 1 : 0];
    const float a = shape(one);
    const int rows = std::clamp(int(std::lround(a / 1.15f)), 2, 6);
    if (QRectF r = sheet.room(a / (rows * 1.12f)); !r.isNull()) {
        const double h = r.height() / rows;
        for (int k = 0; k < rows; ++k) {
            const QRectF at(r.left(), r.top() + k * h + h * 0.05, r.width(), h * 0.9);
            if (k == rows / 2) put(sheet.one, one, at); else put(sheet.two, one, at, 3);
        }
        sheet.add(out, what, way++, r);
    }
    // Upright, for narrow screens.
    const QPainterPath& side = blocks[a > 6 && blocks.size() > 1 ? 1 : 0];
    if (shape(side) > 1.3f) {
        const QPainterPath up = QTransform().rotate(-90).map(side);
        if (QRectF r = sheet.room(shape(up), 220000); !r.isNull()) { put(sheet.one, up, r); sheet.add(out, what, way++, r); }
    }
}

QString plain(QString s)
{
    const QString whole = s.trimmed();
    static const QRegularExpression extra(QStringLiteral("\\s*[\\(\\[\\x{FF08}\\x{3010}].*$")); // (feat. ...), [remix]
    static const QRegularExpression guest(QStringLiteral("\\s+(feat\\.?|ft\\.?)\\s.*$"), QRegularExpression::CaseInsensitiveOption);
    s = s.remove(extra).remove(guest).trimmed();
    s = (s.isEmpty() ? whole : s).simplified().toUpper();
    if (s.size() > 48) { // a very long one ends after a whole word
        const qsizetype end = s.left(49).lastIndexOf(' ');
        s = s.left(end > 12 ? end : 48);
    }
    return s;
}
}

Signs makeSigns(const QString& titleTold, const QString& artistTold, const std::vector<QImage>& marks)
{
    Signs out;
    const QString title = plain(titleTold);
    QString who = artistTold.section(QStringLiteral(" \u2014 "), 0, 0).simplified();
    while (who.size() > 36) { // many artists: only as many whole names as there is room for
        const qsizetype end = std::max(who.lastIndexOf(QStringLiteral(", ")), who.lastIndexOf(QStringLiteral(" & ")));
        if (end < 2) break;
        who.truncate(end);
    }
    const QString artist = plain(who);
    QString album = artistTold.section(QStringLiteral(" \u2014 "), 1).trimmed();
    album.remove(QRegularExpression(QStringLiteral("\\s+-\\s+(Single|EP)$")));
    if (title.isEmpty() && artist.isEmpty() && marks.empty()) return out;
    Sheet sheet;
    QFont heavy(QStringList{QStringLiteral("Arial Black"), QStringLiteral("Microsoft YaHei UI")}), narrow(QStringList{QStringLiteral("Bahnschrift"), QStringLiteral("Microsoft YaHei UI")});
    heavy.setPixelSize(200);
    heavy.setWeight(QFont::Black);
    narrow.setPixelSize(200);
    narrow.setWeight(QFont::Bold);
    narrow.setStretch(QFont::SemiCondensed);

    int nth = 0;
    for (const QImage& mark : marks) {
        if (mark.width() <= 8 || mark.height() <= 8 || nth >= 4) continue;
        const bool main = nth++ == 0;
        const QImage m = mark.convertToFormat(QImage::Format_Grayscale8);
        const float a = std::clamp(float(m.width()) / m.height(), 0.2f, 9.f);
        // Its outline: what is there and not there a little further in.
        QImage edge(m.size(), QImage::Format_Grayscale8);
        const int W = m.width(), H = m.height(), t = std::max(1, std::max(W, H) / 240);
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                int least = 255;
                for (int j = -t; j <= t; j += t) for (int i = -t; i <= t; i += t)
                    least = std::min(least, x + i < 0 || y + j < 0 || x + i >= W || y + j >= H ? 0 : int(m.constScanLine(y + j)[x + i]));
                edge.scanLine(y)[x] = uchar(std::max(0, int(m.constScanLine(y)[x]) - least));
            }
        if (QRectF r = sheet.room(a, main ? 360000 : 230000); !r.isNull()) { sheet.one.drawImage(r, m); sheet.add(out, Sign::Mark, 0, r); }
        if (QRectF r = nth <= 2 ? sheet.room(a, main ? 270000 : 180000) : QRectF(); !r.isNull()) { sheet.one.drawImage(r, edge); sheet.add(out, Sign::Mark, 1, r, true); }
        if (!main) continue;
        // Many small ones, some of them full.
        const int across = a > 3 ? 2 : 3, down = std::clamp(int(std::lround(across * a / 1.2f)), 2, 7);
        if (QRectF r = sheet.room(across * a / down * 0.9f); !r.isNull()) {
            const double w = r.width() / across, h = r.height() / down, mw = std::min(w * 0.84, h * 0.84 * a), mh = mw / a;
            for (int y = 0; y < down; ++y)
                for (int x = 0; x < across; ++x) {
                    const QRectF at(r.left() + x * w + (w - mw) / 2, r.top() + y * h + (h - mh) / 2, mw, mh);
                    if ((x * 2 + y * 3) % 5 == 1) sheet.one.drawImage(at, m); else sheet.two.drawImage(at, m);
                }
            sheet.add(out, Sign::Mark, 2, r);
        }
    }
    if (!title.isEmpty() && !artist.isEmpty()) {
        // A card: the title, below it who it is by and where it is from.
        if (QRectF r = sheet.room(1.75f); !r.isNull()) {
            const double w = r.width(), h = r.height();
            auto left = [&](QPainter& on, const QString& text, const QFont& font, double y, double tall) {
                QPainterPath p = line(text, font);
                const QRectF b = p.boundingRect();
                if (b.isEmpty()) return;
                const double s = std::min(tall / b.height(), w * 0.96 / b.width());
                p = QTransform::fromScale(s, s).map(p);
                p.translate(r.left() + w * 0.02 - p.boundingRect().left(), r.top() + y - p.boundingRect().bottom());
                on.fillPath(p, Qt::white);
            };
            const QStringList l = title.size() > 11 ? lines(title, 2) : QStringList();
            if (l.size() == 2) { left(sheet.one, l[0], heavy, h * 0.30, h * 0.22); left(sheet.one, l[1], heavy, h * 0.60, h * 0.22); }
            else left(sheet.one, title, heavy, h * 0.56, h * 0.34);
            sheet.two.fillRect(QRectF(r.left() + w * 0.02, r.top() + h * 0.68, w * 0.96, std::max(2.0, h * 0.008)), Qt::white);
            left(sheet.one, artist, narrow, h * 0.83, h * 0.085);
            if (!album.isEmpty()) left(sheet.two, album.left(48), narrow, h * 0.96, h * 0.065);
            sheet.add(out, Sign::Card, 0, r);
        }
        // A line that runs through: exactly one round of it, so that it can go on without end.
        const QString round = title + QStringLiteral("   /   ") + artist + QStringLiteral("   /   ");
        QFontMetricsF m(heavy);
        const double wide = m.horizontalAdvance(round), tall = m.capHeight() * 1.9;
        const float a = float(wide / tall);
        if (QRectF r = sheet.room(std::min(a, 22.f), 420000); !r.isNull() && a < 22) {
            sheet.one.save();
            sheet.one.setClipRect(r);
            sheet.one.translate(r.left(), r.center().y());
            sheet.one.scale(r.width() / wide, r.width() / wide);
            for (double x : {-wide, 0.0, wide}) { QPainterPath p; p.setFillRule(Qt::WindingFill); p.addText(x, m.capHeight() / 2, heavy, round); sheet.one.fillPath(p, Qt::white); }
            sheet.one.restore();
            sheet.add(out, Sign::Ticker, 0, r);
        }
    }
    if (!title.isEmpty()) {
        set(sheet, out, title, heavy, Sign::Title);
        QStringList words = title.split(' ', Qt::SkipEmptyParts);
        if (words.size() > 1) {
            std::stable_sort(words.begin(), words.end(), [](const QString& a, const QString& b) { return a.size() > b.size(); });
            int way = 0;
            for (const QString& w : words) { // one word of it, as large as it can be
                if (w.size() < 3 || way > 2) break;
                const QPainterPath p = line(w, heavy);
                if (QRectF r = sheet.room(std::min(8.f, shape(p)), 240000); !r.isNull()) { put(sheet.one, p, r); sheet.add(out, Sign::Word, way++, r); }
            }
        }
    }
    if (!artist.isEmpty() && artist != title) set(sheet, out, artist, narrow, Sign::Artist);
    sheet.one.end();
    sheet.two.end();
    out.sheet.resize(qsizetype(kSheet) * kSheet * 2);
    char* to = out.sheet.data();
    for (int y = 0; y < kSheet; ++y) {
        const uchar *a = sheet.first.constScanLine(y), *b = sheet.second.constScanLine(y);
        for (int x = 0; x < kSheet; ++x) { *to++ = char(a[x]); *to++ = char(b[x]); }
    }
    return out;
}
