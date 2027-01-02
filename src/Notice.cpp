#include "Notice.h"
#include "Words.h"
#include <QFile>
#include <QFontMetricsF>
#include <QPainter>
#include <algorithm>
#include <cmath>
#include <random>

namespace {
QShader shader(const char* name) { QFile f(QStringLiteral(":/shaders/%1.qsb").arg(QLatin1String(name))); return f.open(QIODevice::ReadOnly) ? QShader::fromSerialized(f.readAll()) : QShader(); }
QString text(const char* s) { return Words::of(s); }
QFont font(double points, int weight = QFont::Normal) { QFont f(QStringLiteral("Segoe UI Variable Display")); f.setFamilies({QStringLiteral("Segoe UI Variable Display"), QStringLiteral("Segoe UI"), QStringLiteral("Microsoft YaHei UI")}); f.setPixelSize(std::max(1, int(std::lround(points)))); f.setWeight(QFont::Weight(weight)); return f; }
}

static void write(QPainter& p, const QRectF& r, const QString& t, const QColor& c) // on light: with a dark edge, so that the grains do not eat it
{
    p.setPen(QColor(0, 0, 0, 78)); for (int k = 0; k < 16; ++k) { const double a = k * 0.39269908, d = k % 2 ? 1.6 : 3.2; p.drawText(r.translated(d * std::cos(a), d * std::sin(a)), Qt::AlignVCenter | Qt::AlignLeft, t); }
    p.setPen(c); p.drawText(r, Qt::AlignVCenter | Qt::AlignLeft, t);
}

double Notice::beamAt(int k) const { return top_ + k * 74.0; }

void Notice::hint(bool on, bool silent)
{
    wanted_ = on;
    if (what_ == Warn) return;
    if (on && what_ == None) { what_ = Hint; time_ = 0; dirty_ = true; }
    if (silent != silent_) { silent_ = silent; dirty_ = true; }
    if (!on && what_ == Hint && seen_ <= 0.001f) what_ = None;
}

void Notice::choose(int k)
{
    picked_ = pick_ = k; over_ = 0;
    if (chosen) chosen(k == 0 ? 1 : 0);
}

bool Notice::press(const QPointF& at)
{
    if (!holds()) return what_ == Warn;
    for (int k = 0; k < 2; ++k) if (std::abs(at.y() - beamAt(k)) < 34 && at.x() < window_.width() * 0.62) { choose(k); break; }
    return true;
}

void Notice::step(double dt, const QSizeF& window, double ratio, const QPointF& mouse, const QVector3D& colour)
{
    if (window != window_ || ratio != ratio_) { window_ = window; ratio_ = ratio; dirty_ = true; }
    if (what_ == None) return;
    if (what_ == Warn) {
        if (picked_ >= 0) { over_ += dt / 0.9; if (over_ >= 1) { what_ = None; image_ = {}; words_.reset(); srb_.reset(); dirty_ = true; return; } }
        else if (mouse != mouse_) for (int k = 0; k < 2; ++k) if (std::abs(mouse.y() - beamAt(k)) < 34 && mouse.x() < window_.width() * 0.62 && mouse.x() >= 0) pick_ = k;
        mouse_ = mouse;
        for (int k = 0; k < 2; ++k) long_[k] = window_.width() * (k == pick_ ? 0.56 : 0.30); // it stands still: no gliding
    } else {
        time_ += dt; colour_ = colour;
        seen_ += ((wanted_ ? 1.f : 0.f) - seen_) * float(1 - std::exp(-dt / 0.35));
        const double in = std::fmod(time_, 4.4) / 4.4, out = in < 0.42 ? 0.5 - 0.5 * std::cos(3.14159265 * in / 0.42) : in < 0.62 ? 1 : in < 1 ? 0.5 + 0.5 * std::cos(3.14159265 * (in - 0.62) / 0.38) : 0;
        long_[0] = 40 + 190 * out; long_[1] = 0;
    }
    if (dirty_) { dirty_ = false; paint(); }
}

void Notice::paint()
{
    const double w = window_.width(), h = window_.height();
    auto make = [&](const QRectF& box) { box_ = box; image_ = QImage((box.size() * ratio_).toSize().expandedTo(QSize(1, 1)), QImage::Format_ARGB32_Premultiplied); image_.fill(Qt::transparent); fresh_ = true; };
    if (what_ == Hint) {
        make(QRectF(244, h / 2 - 32, 460, 64));
        QPainter p(&image_); p.scale(ratio_, ratio_); p.setRenderHint(QPainter::TextAntialiasing);
        p.setFont(font(17, QFont::DemiBold)); write(p, QRectF(5, silent_ ? 4 : 18, 455, 28), text("把鼠标移到左边"), QColor(255, 255, 255, 245));
        if (silent_) { p.setFont(font(13)); write(p, QRectF(5, 34, 455, 22), text("现在是演示，放一首歌就跟着它走"), QColor(255, 255, 255, 205)); }
        return;
    }
    // the words, as large as the window lets them be
    double k = std::clamp(std::min(w / 1280, h / 760), 0.55, 1.35);
    const QStringList lines{text("本程序包含闪烁的灯光和快速变化的画面，可能使少数人癫痫发作，包括以前从未发作过的人。"), text("如果你或家人有癫痫病史，请先咨询医生再使用。"), text("如果出现头晕、视线模糊、眼睛或肌肉抽动、意识恍惚，请立即停止观看并就医。")};
    const double left = std::max(28.0, w * 0.085), wide = std::min(w - 2 * left, 860 * k);
    auto tall = [&](const QString& t, const QFont& f) { return QFontMetricsF(f).boundingRect(QRectF(0, 0, wide, 2000), Qt::TextWordWrap, t).height(); };
    double sum = 0; for (;;) { sum = 74 * k; for (const QString& t : lines) sum += tall(t, font(18 * k)) + 13 * k; sum += 46 * k + 2 * 74 + 40; if (sum < h - 24 || k < 0.5) break; k *= 0.94; }
    make(QRectF(0, 0, w, h));
    QPainter p(&image_); p.scale(ratio_, ratio_); p.setRenderHints(QPainter::TextAntialiasing | QPainter::Antialiasing);
    double y = std::max(12.0, (h - sum) * 0.46);
    { // the title: grains that lie still, a few of them off to the right
        const QFont f = font(46 * k, QFont::Bold); const QString t = text("光敏性癫痫警告"); const double tw = QFontMetricsF(f).horizontalAdvance(t) + 8, th = 62 * k, s = ratio_ * 1.0;
        QImage mask(int(std::ceil(tw * s)), int(std::ceil(th * s)), QImage::Format_Grayscale8); mask.fill(0);
        { QPainter m(&mask); m.scale(s, s); m.setRenderHint(QPainter::TextAntialiasing); m.setPen(Qt::white); m.setFont(f); m.drawText(QRectF(0, 0, tw, th), Qt::AlignVCenter | Qt::AlignLeft, t); }
        p.setPen(QColor(255, 255, 255, 120)); p.setFont(f); p.drawText(QRectF(left, y, tw, th), Qt::AlignVCenter | Qt::AlignLeft, t); // so that it can be read at once
        std::mt19937 dice(7); auto u = [&] { return double(dice()) / 4294967296.0; };
        p.setPen(Qt::NoPen);
        for (int n = int(tw * th * 0.9); n > 0; --n) {
            const double x = u() * tw, yy = u() * th; if (qGray(mask.pixel(std::min(mask.width() - 1, int(x * s)), std::min(mask.height() - 1, int(yy * s)))) < 128) continue;
            const double far = u() < 0.035 ? std::pow(u(), 2.0) * 120 * k : 0, r = (0.45 + 0.55 * u() * u()) * k;
            p.setBrush(QColor(255, 255, 255, int(120 + 135 * u()))); p.drawEllipse(QPointF(left + x + far, y + yy - far * 0.18 * u()), r, r);
        }
        y += 74 * k;
    }
    for (int i = 0; i < lines.size(); ++i) { const QFont f = font(18 * k, i == 2 ? QFont::DemiBold : QFont::Normal); const double t = tall(lines[i], f); p.setPen(QColor(255, 255, 255, i == 2 ? 245 : 215)); p.setFont(f); p.drawText(QRectF(left, y, wide, t + 4), Qt::AlignLeft | Qt::TextWordWrap, lines[i]); y += t + 13 * k; }
    top_ = y + 46 * k + 16;
    for (int b = 0; b < 2; ++b) {
        const double at = beamAt(b);
        p.setFont(font(21, QFont::DemiBold)); const QString t = text(b ? "正常" : "减少闪光"); write(p, QRectF(left, at - 17, 400, 34), t, Qt::white);
        const double x = left + QFontMetricsF(p.font()).horizontalAdvance(t) + 18;
        p.setFont(font(14, QFont::Medium)); write(p, QRectF(x, at - 16, w - x - 12, 34), text(b ? "现场的感觉，有闪光" : "可以降低风险，但不能保证完全安全"), QColor(255, 255, 255, 240));
    }
    p.setPen(QColor(255, 255, 255, 120)); p.setFont(font(12.5)); p.drawText(QRectF(left, beamAt(1) + 38, w - left - 12, 22), Qt::AlignVCenter | Qt::AlignLeft, text("以后可以在侧边栏的“显示”里改"));
}

bool Notice::init(QRhi* rhi, QRhiRenderPassDescriptor* pass)
{
    rhi_ = rhi; pass_ = pass;
    numbers_.reset(rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, 96)); sampler_.reset(rhi->newSampler(QRhiSampler::Linear, QRhiSampler::Linear, QRhiSampler::None, QRhiSampler::ClampToEdge, QRhiSampler::ClampToEdge));
    return numbers_->create() && sampler_->create();
}

void Notice::upload(QRhiResourceUpdateBatch* u, const QSize& pixels, bool linear, float white)
{
    pixels_ = pixels;
    if (!on() || !numbers_ || (image_.isNull() && !words_)) return;
    if (fresh_ && !image_.isNull()) {
        fresh_ = false;
        if (!words_ || words_->pixelSize() != image_.size()) { words_.reset(rhi_->newTexture(QRhiTexture::BGRA8, image_.size())); words_->create(); srb_.reset(); }
        u->uploadTexture(words_.get(), image_);
        image_ = {}; // it is on the card now
    }
    if (!srb_) { using B = QRhiShaderResourceBinding; srb_.reset(rhi_->newShaderResourceBindings()); srb_->setBindings({B::uniformBuffer(0, B::FragmentStage, numbers_.get()), B::sampledTexture(1, B::FragmentStage, words_.get(), sampler_.get())}); srb_->create(); }
    if (!pipe_) {
        pipe_.reset(rhi_->newGraphicsPipeline()); pipe_->setShaderStages({{QRhiShaderStage::Vertex, shader("full.vert")}, {QRhiShaderStage::Fragment, shader("notice.frag")}}); pipe_->setVertexInputLayout({});
        QRhiGraphicsPipeline::TargetBlend b; b.enable = true; b.srcColor = QRhiGraphicsPipeline::One; b.dstColor = QRhiGraphicsPipeline::OneMinusSrcAlpha; b.srcAlpha = QRhiGraphicsPipeline::One; b.dstAlpha = QRhiGraphicsPipeline::OneMinusSrcAlpha; pipe_->setTargetBlends({b});
        pipe_->setShaderResourceBindings(srb_.get()); pipe_->setRenderPassDescriptor(pass_); if (!pipe_->create()) { pipe_.reset(); return; }
    }
    const float r = float(ratio_), warn = what_ == Warn ? 1.f : 2.f, y0 = float(what_ == Warn ? beamAt(0) : window_.height() / 2), in = what_ == Warn ? 1.f : seen_;
    const float n[24] = {float(pixels.width()), float(pixels.height()), linear ? 1.f : 0.f, white * (rhi_->isYUpInFramebuffer() ? -1.f : 1.f), warn, float(std::clamp(over_, 0.0, 1.0)), r, in,
        y0 * r, float(beamAt(1)) * r, (what_ == Warn ? 24.f : 13.f) * r, float(picked_), float(long_[0]) * r, float(long_[1]) * r, (what_ == Warn ? (pick_ == 0 ? 0.62f : 0.30f) : 0.75f) * in, pick_ == 1 ? 0.62f : 0.30f,
        colour_.x(), colour_.y(), colour_.z(), 1, float(box_.x()) * r, float(box_.y()) * r, float(box_.width()) * r, float(box_.height()) * r};
    u->updateDynamicBuffer(numbers_.get(), 0, sizeof n, n);
}

void Notice::draw(QRhiCommandBuffer* cb)
{
    if (!on() || !pipe_ || !srb_) return;
    cb->setGraphicsPipeline(pipe_.get()); cb->setViewport(QRhiViewport(0, 0, float(pixels_.width()), float(pixels_.height()))); cb->setShaderResources(srb_.get()); cb->draw(3);
}
