#include "Discs.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <QFile>
#include <QFont>
#include <QFontMetricsF>
#include <QPainter>
#include <QTextStream>

namespace {
constexpr int kLarge = 1024, kSmall = 512; // across: of what may be seen large, of the other covers
constexpr int kBytes = 130000;               // of the pictures that go to the card in one frame
constexpr double kAhead = 1.5;               // so many seconds before it is seen
constexpr double kCut = 5.3, kOver = 0.32; // so long after a disc appears it shows something else, and how long that takes
double sstep(double a, double b, double x) { x = std::clamp((x - a) / (b - a), 0.0, 1.0); return x * x * (3 - 2 * x); }

QImage square(const QImage& from, QRect part, int size)
{
    if (from.isNull() || part.isEmpty()) return {};
    return from.copy(part).scaled(size, size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_RGBA8888);
}
QRect middle(const QImage& i) { const int s = std::min(i.width(), i.height()); return {(i.width() - s) / 2, (i.height() - s) / 2, s, s}; }

QImage empty() { QImage i(kLarge, kLarge, QImage::Format_RGBA8888); i.fill(Qt::black); return i; }

// A mark, as large as a circle lets it be.
QImage ofMark(const QImage& mark)
{
    if (mark.isNull()) return {};
    QImage i = empty();
    const double w = mark.width(), h = mark.height(), s = 0.80 * kLarge / std::hypot(w, h);
    QPainter p(&i);
    p.setRenderHints(QPainter::SmoothPixmapTransform);
    const QImage fit = mark.scaled(std::max(1, int(w * s)), std::max(1, int(h * s)), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    p.drawImage(QPointF((kLarge - fit.width()) / 2.0, (kLarge - fit.height()) / 2.0), fit);
    return i;
}

// Words, broken into the lines that let them be largest in a circle.
QImage ofWords(const QString& text)
{
    const QStringList words = text.toUpper().simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (words.isEmpty()) return {};
    QFont font(QStringLiteral("Arial Black"));
    font.setPixelSize(100);
    const QFontMetricsF fm(font);
    const double tall = 104, high = 74, R = 0.80 * kLarge / 2; // a line's place, a capital's height
    double best = 0;
    QStringList lines;
    const double all = fm.horizontalAdvance(words.join(QLatin1Char(' ')));
    for (int n = 1; n <= std::min<int>(6, int(words.size())); ++n) for (double loose : {1.0, 1.15, 1.35, 1.6}) {
        QStringList l{words[0]};
        for (int k = 1; k < words.size(); ++k) {
            const QString longer = l.last() + QLatin1Char(' ') + words[k];
            if (fm.horizontalAdvance(longer) <= all / n * loose) l.last() = longer; else l << words[k];
        }
        if (l.size() > 7) continue;
        double far = 1;
        for (int k = 0; k < l.size(); ++k) far = std::max(far, std::hypot(fm.horizontalAdvance(l[k]) / 2, std::abs(k - (l.size() - 1) / 2.0) * tall + high / 2));
        if (R / far > best * 1.001) { best = R / far; lines = l; }
    }
    if (lines.isEmpty()) return {};
    best = std::min(best, 3.6);
    font.setPixelSize(std::max(12, int(100 * best)));
    QImage i = empty();
    QPainter p(&i);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    p.setFont(font);
    p.setPen(Qt::white);
    const QFontMetricsF now(font);
    for (int k = 0; k < lines.size(); ++k) p.drawText(QPointF((kLarge - now.horizontalAdvance(lines[k])) / 2, kLarge / 2.0 + ((k - (lines.size() - 1) / 2.0) * tall + high / 2) * best), lines[k]);
    return i;
}
QString plain(const QString& title) { return title.section(QStringLiteral(" ("), 0, 0).section(QStringLiteral(" ["), 0, 0).trimmed(); }
}

std::vector<Discs::Art> Discs::artsOf(const Source& s)
{
    std::vector<Art> cover, marks, words, covers, out;
    if (!s.cover.isNull()) cover.push_back({QStringLiteral("cover %1").arg(s.cover.cacheKey()), QStringLiteral("cover"), {square(s.cover, middle(s.cover), kLarge)}, 0, 0});
    for (size_t k = 0; k < s.marks.size() && k < 6; ++k) marks.push_back({QStringLiteral("mark %1").arg(s.marks[k].cacheKey()), {}, {ofMark(s.marks[k])}, 0, 1});
    if (const QString t = plain(s.title); !t.isEmpty()) words.push_back({QStringLiteral("title ") + t, {}, {ofWords(t)}, 0, 2});
    for (const QString& n : s.names) if (!n.trimmed().isEmpty() && words.size() < 6) words.push_back({QStringLiteral("name ") + n, {}, {ofWords(n)}, 0, 2});
    for (size_t k = 0; k < s.covers.size() && k < 14; ++k) covers.push_back({QStringLiteral("cover %1").arg(s.covers[k].cacheKey()), {}, {square(s.covers[k], middle(s.covers[k]), kSmall)}, 0, 3});
    // One of each in turn.
    if (!cover.empty()) out.push_back(std::move(cover[0]));
    for (size_t k = 0; k < 14; ++k) for (auto* from : {&marks, &covers, &words}) if (k < from->size()) out.push_back(std::move((*from)[k]));
    // Little to show: the cover also from close by, once everything else has been there.
    if (out.size() < 9 && !s.cover.isNull()) {
        const QRect m = middle(s.cover);
        const int n = m.width() * 11 / 20;
        for (const QPoint& at : {QPoint(m.left() + (m.width() - n) / 2, m.top() + (m.width() - n) / 3), QPoint(m.left() + m.width() / 20, m.top() + m.width() * 2 / 5), QPoint(m.right() - n - m.width() / 20, m.top() + m.width() / 20)})
            out.push_back({QStringLiteral("near %1 %2 %3").arg(s.cover.cacheKey()).arg(at.x()).arg(at.y()), QStringLiteral("cover"), {square(s.cover, QRect(at, QSize(n, n)), kLarge)}, 1, 0});
    }
    std::erase_if(out, [](const Art& a) { return a.image[0].isNull(); });
    for (Art& a : out) while (a.image.back().width() > 1) { const int w = a.image.back().width() / 2; a.image.push_back(a.image.back().scaled(w, w, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_RGBA8888)); }
    for (Art& a : out) if (a.group.isEmpty()) a.group = a.key;
    return out;
}

bool Discs::load(const QString& folder)
{
    way_.clear(); pass_.clear(); turn_.clear(); given_ = 0;
    QFile f(folder + QStringLiteral("discs.txt"));
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return false;
    QTextStream in(&f);
    while (!in.atEnd()) {
        const QStringList v = in.readLine().simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
        if (v.size() == 8 && v[0] == QLatin1String("K")) { Key k{v[2].toDouble(), {}}; for (int i = 0; i < 5; ++i) k.v[i] = v[i + 3].toDouble(); way_[v[1][0].toLatin1()].key.push_back(k); }
        else if (v.size() == 8 && v[0] == QLatin1String("S")) pass_.push_back({v[1][0].toLatin1(), v[2].toDouble(), v[3].toDouble(), v[4].toDouble(), v[5].toDouble(), v[6].toDouble(), v[7].toInt()});
    }
    std::erase_if(pass_, [&](const Pass& p) { return !way_.count(p.way) || way_[p.way].key.size() < 3; });
    wall_.clear(); fetch_.clear(); art_.clear();
    if (QFile list(folder + QStringLiteral("covers/covers.txt")); list.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream lines(&list);
        while (!lines.atEnd()) {
            const QString name = lines.readLine().section(QLatin1Char(' '), 0, 0);
            if (name.endsWith(QLatin1String(".jpg")) && QFile::exists(folder + QStringLiteral("covers/") + name)) wall_.push_back(folder + QStringLiteral("covers/") + name);
        }
    }
    if (wall_.size() >= 3) { lay(); return !pass_.empty(); }
    wall_.clear();
    for (size_t k = 0; k < pass_.size(); ++k) {
        const Pass& p = pass_[k];
        const double cut = p.way == 'D' ? 303.2 : p.start + kCut;
        if (p.way == 'C' || cut > p.out0 - 1) { turn_.push_back({int(k), 0, p.start, p.out1}); continue; }
        turn_.push_back({int(k), 0, p.start, cut + kOver});
        turn_.push_back({int(k), 1, cut, p.out1});
    }
    std::stable_sort(turn_.begin(), turn_.end(), [](const Turn& a, const Turn& b) { return a.from < b.from; });
    return !pass_.empty();
}

// Every cover once, in their order: the more of them in one passage, the longer that is seen. The last is the one that grows at the end.
void Discs::lay()
{
    const int many = int(wall_.size()) - 1;
    double all = 0, so = 0;
    for (const Pass& p : pass_) if (p.way != 'D') all += p.out0 - p.in1 + 0.6;
    int given = 0;
    for (size_t k = 0; k < pass_.size(); ++k) {
        const Pass& p = pass_[k];
        if (p.way == 'D') { turn_.push_back({int(k), 0, p.start, p.out1}); continue; }
        so += p.out0 - p.in1 + 0.6;
        const int until = std::max(given + 1, int(std::lround(so / all * many))), n = until - given; // one at least
        const double from = p.in0, each = (p.out0 + 0.2 - from) / n;
        for (int i = 0; i < n; ++i) turn_.push_back({int(k), i, i ? from + each * i : p.start, i + 1 < n ? from + each * (i + 1) + kOver : p.out1});
        given = until;
    }
    std::stable_sort(turn_.begin(), turn_.end(), [](const Turn& a, const Turn& b) { return a.from < b.from; });
    int next = 0;
    for (Turn& t : turn_) t.art = pass_[size_t(t.pass)].way == 'D' ? many : std::min(next++, many - 1);
    for (const QString& file : wall_) art_.push_back({file, file, {}, 0, 0});
    given_ = turn_.size();
}

std::array<double, 5> Discs::Way::at(double p) const
{
    // A cubic through the evenly laid keys (Catmull-Rom); before and after them it goes on as it went.
    const size_t n = key.size();
    const double step = (key[n - 1].p - key[0].p) / double(n - 1), x = std::clamp((p - key[0].p) / step, 0.0, double(n - 1) - 1e-6);
    const size_t i = std::min(size_t(x), n - 2);
    const double f = x - double(i);
    std::array<double, 5> out{};
    for (size_t m = 0; m < 5; ++m) {
        const double b = key[i].v[m], c = key[i + 1].v[m], a = i ? key[i - 1].v[m] : 2 * b - c, d = i + 2 < n ? key[i + 2].v[m] : 2 * c - b;
        out[m] = b + 0.5 * f * (c - a + f * (2 * a - 5 * b + 4 * c - d + f * (3 * (b - c) + d - a)));
    }
    return out;
}

void Discs::rest()
{
    if (cleared_) return;
    cleared_ = true;
    if (coming_.valid() && coming_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) { cleared_ = false; return; } // the next time
    coming_ = {};
    if (wall_.empty()) {
        art_.clear(); uses_.clear(); there_.clear();
        made_ = -1; given_ = 0; last_ = -1e9;
        for (Turn& t : turn_) t.art = -1;
    } else {
        fetch_.clear();
        for (Art& a : art_) a.image.clear();
    }
    for (Pass& p : pass_) p.seen = -1e9;
    using B = QRhiShaderResourceBinding;
    for (Unit& n : unit_) {
        n.on = false;
        if (!n.srb || (n.a == none_.get() && n.b == none_.get())) continue;
        n.a = n.b = none_.get();
        n.srb->setBindings({B::uniformBuffer(0, B::VertexStage | B::FragmentStage, n.u.get()), B::sampledTexture(1, B::FragmentStage, n.a, smooth_.get()), B::sampledTexture(2, B::FragmentStage, n.b, smooth_.get())});
        n.srb->updateResources();
    }
    for (Pic& p : pic_) p = {};
}

bool Discs::make(QRhi* rhi, QRhiRenderPassDescriptor* pass, int samples, QRhiRenderPassDescriptor* flat)
{
    rhi_ = rhi;
    p_.reset(); flat_.reset();
    if (pass_.empty()) return false;
    auto shader = [](const char* name) { QFile f(QStringLiteral(":/shaders/%1.qsb").arg(QLatin1String(name))); return f.open(QIODevice::ReadOnly) ? QShader::fromSerialized(f.readAll()) : QShader(); };
    using B = QRhiShaderResourceBinding;
    if (!smooth_) { smooth_.reset(rhi->newSampler(QRhiSampler::Linear, QRhiSampler::Linear, QRhiSampler::Linear, QRhiSampler::ClampToEdge, QRhiSampler::ClampToEdge)); smooth_->create(); }
    if (!none_) { none_.reset(rhi->newTexture(QRhiTexture::RGBA8, {4, 4})); none_->create(); }
    for (Unit& n : unit_) {
        if (n.srb) continue;
        n.u.reset(rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, 64));
        n.u->create();
        n.a = n.b = none_.get();
        n.srb.reset(rhi->newShaderResourceBindings());
        n.srb->setBindings({B::uniformBuffer(0, B::VertexStage | B::FragmentStage, n.u.get()), B::sampledTexture(1, B::FragmentStage, n.a, smooth_.get()), B::sampledTexture(2, B::FragmentStage, n.b, smooth_.get())});
        n.srb->create();
    }
    auto one = [&](Own<QRhiGraphicsPipeline>& p, QRhiRenderPassDescriptor* to, int n) {
        p.reset(rhi->newGraphicsPipeline());
        p->setShaderStages({{QRhiShaderStage::Vertex, shader("ph_disc.vert")}, {QRhiShaderStage::Fragment, shader("ph_disc.frag")}});
        QRhiGraphicsPipeline::TargetBlend over;
        over.enable = true;
        over.srcColor = over.srcAlpha = QRhiGraphicsPipeline::One;
        over.dstColor = over.dstAlpha = QRhiGraphicsPipeline::OneMinusSrcAlpha;
        p->setTargetBlends({over});
        p->setTopology(QRhiGraphicsPipeline::TriangleStrip);
        p->setSampleCount(n);
        p->setVertexInputLayout({});
        p->setShaderResourceBindings(unit_[0].srb.get());
        p->setRenderPassDescriptor(to);
        if (!p->create()) p.reset();
    };
    one(p_, pass, samples);
    if (flat) one(flat_, flat, 1);
    return p_ != nullptr;
}

// Gives every picture that has begun by now something to show: what has been there least, never what another disc shows at the same time.
void Discs::choose(double t)
{
    if (t < last_ - 1) { given_ = 0; std::fill(uses_.begin(), uses_.end(), 0.0); for (Turn& n : turn_) n.art = -1; for (Pass& p : pass_) p.seen = -1e9; } // the song was put back
    last_ = t;
    for (; given_ < turn_.size() && turn_[given_].from <= t + kAhead; ++given_) {
        Turn& n = turn_[given_];
        const char way = pass_[size_t(n.pass)].way;
        double least = 500;
        for (size_t a = 0; a < art_.size(); ++a) {
            if (!there_[a]) continue;
            double cost = uses_[a] + art_[a].late + 1e-4 * double(a);
            int back = 0;
            for (size_t j = given_; j-- > 0 && back < 6; ++back) {
                const Turn& o = turn_[j];
                if (o.art < 0) continue;
                const Art& other = art_[size_t(o.art)];
                const bool together = o.to > n.from, same = other.group == art_[a].group, mine = pass_[size_t(o.pass)].way == way;
                if (same) cost += together && !mine ? 1000 : together ? 40 : back < 3 ? 0.9 : 0.4;
                else if (other.kind == art_[a].kind) cost += together ? 0.3 : mine && back < 3 ? 0.15 : 0;
            }
            if (way == 'D' && n.half == 0 && art_[a].kind == 0 && art_[a].late == 0) cost -= 100; // the large one at the end: this song's cover
            if (way == 'D' && n.half == 1 && art_[a].kind == 1) cost = -200 + double(a); // then who made it
            else if (way == 'D' && n.half == 1 && art_[a].key.startsWith(QLatin1String("name "))) cost = -100 + double(a);
            if (cost < least) { least = cost; n.art = int(a); }
        }
        if (n.art >= 0) uses_[size_t(n.art)] += 1;
    }
}

// The picture on the card, or nothing as long as it is not whole: it goes there bit by bit, so that no frame waits for it.
QRhiTexture* Discs::picture(QRhiResourceUpdateBatch* u, int art)
{
    if (art < 0) return nullptr;
    std::vector<QImage>& i = art_[size_t(art)].image;
    Pic *mine = nullptr, *old = nullptr;
    if (!wall_.empty()) {
        for (Pic& p : pic_) if (p.art == art && p.whole) { p.used = frame_; return p.tex.get(); }
        if (i.empty()) { // from the disk, on another thread
            auto f = fetch_.find(art);
            if (f == fetch_.end()) f = fetch_.emplace(art, std::async(std::launch::async, [file = art_[size_t(art)].key] {
                std::vector<QImage> out;
                const QImage whole(file);
                if (whole.isNull()) return out;
                out.push_back(square(whole, middle(whole), kLarge));
                while (out.back().width() > 1) { const int w = out.back().width() / 2; out.push_back(out.back().scaled(w, w, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_RGBA8888)); }
                return out;
            })).first;
            if (!waits && f->second.valid() && f->second.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return nullptr;
            if (f->second.valid()) i = f->second.get();
            if (i.empty()) return nullptr; // it cannot be read, and is not asked for again
            fetch_.erase(f);
        }
    }
    for (Pic& p : pic_) {
        if (p.art == art) mine = &p;
        else if (p.tex && p.size == i[0].width() && p.used < frame_ - 1 && (!old || p.used < old->used)) old = &p;
    }
    if (!mine) {
        if (!old) return nullptr;
        mine = old;
        mine->art = art;
        mine->level = mine->rows = 0;
        mine->whole = false;
    }
    mine->used = frame_;
    while (mine->level < int(i.size())) {
        const QImage& l = i[size_t(mine->level)];
        const int n = std::min(waits ? l.height() : (kBytes - put_) / int(l.bytesPerLine()), l.height() - mine->rows);
        if (n <= 0) return nullptr;
        QRhiTextureSubresourceUploadDescription d(l);
        d.setSourceTopLeft({0, mine->rows});
        d.setSourceSize({l.width(), n});
        d.setDestinationTopLeft({0, mine->rows});
        u->uploadTexture(mine->tex.get(), QRhiTextureUploadDescription({0, mine->level, d}));
        mine->rows += n;
        put_ += n * int(l.bytesPerLine());
        if (mine->rows == l.height()) { ++mine->level; mine->rows = 0; }
    }
    mine->whole = true;
    QRhiTexture* const tex = mine->tex.get();
    if (!wall_.empty()) i.clear(); // it is on the card now
    return tex;
}

void Discs::update(QRhiResourceUpdateBatch* u, double t, double W, double H, double k, double x, double y)
{
    for (Unit& n : unit_) n.on = false;
    if (!p_ || !u || turn_.empty() || t < turn_.front().from - 9 || t > 335) return;
    cleared_ = false;
    ++frame_;
    put_ = 0;
    for (size_t k = 0; k < pic_.size(); ++k) if (!pic_[k].tex) { // their places, one in a frame, long before the first is seen
        pic_[k].size = k < 6 || !wall_.empty() ? kLarge : kSmall;
        pic_[k].tex.reset(rhi_->newTexture(QRhiTexture::RGBA8, {pic_[k].size, pic_[k].size}, 1, QRhiTexture::MipMapped));
        if (!pic_[k].tex->create()) pic_[k].tex.reset();
        if (!waits) break;
    }
    if (frame_ == 1) { QImage black(4, 4, QImage::Format_RGBA8888); black.fill(Qt::black); u->uploadTexture(none_.get(), black); }
    if (wall_.empty() && made_ != told_ && !coming_.valid()) { making_ = told_; coming_ = std::async(std::launch::async, [s = source_] { return artsOf(s); }); }
    if (coming_.valid() && (waits || coming_.wait_for(std::chrono::seconds(0)) == std::future_status::ready)) {
        made_ = making_;
        std::fill(there_.begin(), there_.end(), false);
        for (Art& a : coming_.get()) {
            size_t i = 0;
            while (i < art_.size() && art_[i].key != a.key) ++i;
            if (i < art_.size()) { there_[i] = true; continue; }
            art_.push_back(std::move(a));
            uses_.push_back(0);
            there_.push_back(true);
        }
    }
    if (art_.empty()) return;
    if (wall_.empty()) choose(t);
    size_t next = 0;
    for (size_t j = 0; j < given_; ++j) if (turn_[j].from > t && turn_[j].from <= t + (wall_.empty() ? kAhead : 3.0)) picture(u, turn_[j].art); // soon
    for (size_t k0 = 0; k0 < pass_.size() && next < unit_.size(); ++k0) {
        Pass& p = pass_[k0];
        if (t < p.start || t >= p.out1) continue;
        double fade = sstep(p.in0, p.in1, t) * (1 - sstep(p.out0, p.out1, t));
        if (fade <= 0) continue;
        const Turn *now = nullptr, *was = nullptr;
        for (size_t j = 0; j < given_ && turn_[j].from <= t; ++j) if (turn_[j].pass == int(k0)) { if (turn_[j].half == 0 || !now) { if (!now) now = &turn_[j]; } else { was = now; now = &turn_[j]; } }
        if (!now) continue;
        double mix = was ? sstep(now->from, now->from + kOver, t) : 1;
        QRhiTexture* b = picture(u, now->art);
        QRhiTexture* a = mix < 1 || !b ? picture(u, was ? was->art : -1) : b;
        if (!b) { b = a; } // not on the card yet: what was there a moment longer
        if (!b) continue;
        if (!a) a = b;
        if (p.seen < -1e8) p.seen = waits || t < p.in1 ? p.start - 9 : t;
        fade *= sstep(p.seen, p.seen + 0.7, t);
        const auto v = way_[p.way].at(p.way == 'C' || p.way == 'D' ? t : t - p.start);
        const double lean = v[4] * 3.14159265358979 / 180, ax = std::sin(lean), ay = std::cos(lean), rx = v[2], ry = v[3]; // y up
        Unit& n = unit_[next++];
        const float d[16] = {float(W), float(H), float(k), float(fade), float(v[0] - x), float(y - v[1]), float(p.look), float(std::fmod(t + 100, 1000.0)),
                             float(rx + (ry - rx) * ax * ax), float((ry - rx) * ax * ay), float(rx + (ry - rx) * ay * ay), float(mix), wall_.empty() ? 0.f : 1.f, 0, 0, 0};
        u->updateDynamicBuffer(n.u.get(), 0, sizeof d, d);
        if (n.a != a || n.b != b) {
            using B = QRhiShaderResourceBinding;
            n.a = a; n.b = b;
            n.srb->setBindings({B::uniformBuffer(0, B::VertexStage | B::FragmentStage, n.u.get()), B::sampledTexture(1, B::FragmentStage, a, smooth_.get()), B::sampledTexture(2, B::FragmentStage, b, smooth_.get())});
            n.srb->updateResources();
        }
        n.on = true;
    }
}

void Discs::draw(QRhiCommandBuffer* cb, bool flat)
{
    QRhiGraphicsPipeline* p = flat ? flat_.get() : p_.get();
    if (!p) return;
    bool first = true;
    for (const Unit& n : unit_) if (n.on) {
        if (first) cb->setGraphicsPipeline(p);
        first = false;
        cb->setShaderResources(n.srb.get());
        cb->draw(4);
    }
}
