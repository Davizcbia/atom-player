#include "Film.h"
#include <array>
#include <QCoreApplication>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QFile>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace {
using Table = std::vector<std::vector<double>>; // rows of {time, value...}
#include "FilmKeys.inc"
#include "FilmPre.inc"
#include "FilmBall.inc"
#include "FilmTube.inc"

constexpr double kGlow = 0.7, kHalo = 0.5; // the whole picture's glow; the planet's halo (before the moon)
constexpr double kPx = 960, kD2R = 3.14159265358979 / 180, kPi = 3.14159265358979;
constexpr double kBeat2 = 0.8955, kPulse0 = 39.555; // two beats at 134 a minute; the first of the steady pulses
constexpr int kThreads = 3000, kSheets = 260, kRings = 33; // (kRings: film_hoop.glsl)

double clampd(double x, double a, double b) { return std::min(b, std::max(a, x)); }
double lerp(double a, double b, double t) { return a + (b - a) * t; }
const double kTurnFrom = 68;
double sstep(double a, double b, double x) { x = clampd((x - a) / (b - a), 0, 1); return x * x * (3 - 2 * x); }

// As key() in the recreation: smooth through the keys, without going past them.
double keyC(const Table& K, double t, int c)
{
    const int n = int(K.size());
    if (n == 1 || t <= K[0][0]) return K[0][c + 1];
    if (t >= K[n - 1][0]) return K[n - 1][c + 1];
    int i = 0;
    while (t > K[i + 1][0]) ++i;
    auto g = [&](int j) { return K[j][c + 1]; };
    const double t0 = K[i][0], t1 = K[i + 1][0], h = t1 - t0, u = (t - t0) / h, a = g(i), b = g(i + 1), d = (b - a) / h;
    auto sl = [&](int j) {
        if (j <= 0 || j >= n - 1) return 0.0;
        const double d0 = (g(j) - g(j - 1)) / (K[j][0] - K[j - 1][0]), d1 = (g(j + 1) - g(j)) / (K[j + 1][0] - K[j][0]);
        return d0 * d1 <= 0 ? 0.0 : 2 * d0 * d1 / (d0 + d1);
    };
    const double m0 = i == 0 ? d : sl(i), m1 = i == n - 2 ? d : sl(i + 1);
    const double u2 = u * u, u3 = u2 * u;
    return (2 * u3 - 3 * u2 + 1) * a + (u3 - 2 * u2 + u) * h * m0 + (-2 * u3 + 3 * u2) * b + (u3 - u2) * h * m1;
}
double key(const Table& K, double t) { return keyC(K, t, 0); }
// The same way without its shaking: rows read off a recording one by one lie a little beside the true way, now on this side and now on that, and what follows them sways (2026-12-31: the first drop's halo, by
// one or two degrees at every beat from 0:45 to 0:55). Each second becomes the mean of those about it, wide(t) seconds to either side; where it is 0 nothing changes.
Table steady(const Table& K, double from, double to, double (*wide)(double))
{
    Table o;
    for (const auto& r : K) if (r[0] < from) o.push_back(r);
    const int n = int(std::ceil((to - from) / .12)), C = int(K[0].size()) - 1;
    for (int i = 0; i <= n; ++i) {
        const double t = from + (to - from) * i / n, w = std::max(1e-3, wide(t));
        std::vector<double> row(size_t(C) + 1, 0.0); double all = 0;
        for (int k = -12; k <= 12; ++k) { const double x = k / 5.0, g = std::exp(-.5 * x * x); all += g; for (int c = 0; c < C; ++c) row[size_t(c) + 1] += g * keyC(K, t + x * w, c); }
        for (double& v : row) v /= all;
        row[0] = t; o.push_back(row);
    }
    for (const auto& r : K) if (r[0] > to) o.push_back(r);
    return o;
}
// The planet before the camera in the first drop (one row of it, at 0:53.6 as we go in, stood a little beside the way).
const Table& ballWay() { static const Table way = steady(kBall, 42.0, 82.4, [](double t) { return .45 * sstep(42.0, 43.5, t) * (1 - sstep(81.0, 82.4, t)); }); return way; }

QShader shader(const char* name)
{
    QFile f(QStringLiteral(":/shaders/%1.qsb").arg(QLatin1String(name)));
    return f.open(QIODevice::ReadOnly) ? QShader::fromSerialized(f.readAll()) : QShader();
}
float* put4(float* to, double a, double b, double c, double d) { to[0] = float(a); to[1] = float(b); to[2] = float(c); to[3] = float(d); return to + 4; }
}

bool Film::load(const QString& path)
{
    if (!read(path)) { error = QStringLiteral("no ") + path; return false; }
    spin_.assign(1, 0.0);
    for (int i = 1; i <= 2400; ++i) spin_.push_back(spin_.back() + key(k_spin, i * 0.1) * 0.1);
    // From 1:08 on it turns as the show's planet does under the camera (tools/eggfit/turn.py followed its clouds and worked out the axis and the speed): first round to the left, then, on the
    // night side, from the horizon up over the viewer's head. Radians a second about the camera's x, y, z.
    static const Table kTurn = {{68, .019, .055, .006}, {72, .050, .095, 0}, {76, .012, .135, -.012}, {80, .004, .124, -.004},
        {84.5, -.021, .105, -.016}, {88, -.038, .123, -.010}, {92, -.060, .138, 0}, {96, -.105, .135, .015}, {100, -.142, .105, .025}, {102.5, -.104, .048, -.015}, {105.5, -.088, .018, -.020}, {107.5, -.092, .010, -.015}, {109.5, -.120, .004, .008}, {112, -.148, -.002, .015}, {116, -.140, -.014, .010}, {120, -.108, -.026, .002}, {123, -.060, -.034, -.001},
        // in the second drop the camera is close over it: a little turning goes a long way. Followed in the gaps between the light (tools/eggfit/slow.py, low2.py)
        {124.3, -.015, .012, -.035}, {125.5, 0.0267, 0.0562, -0.0595}, {128, 0.0342, 0.0816, -0.0547}, {131, 0.0304, 0.1064, -0.0565}, {134, .0400, .1360, -.0660}, {137, .0360, .1560, -.0640}, {141, .0147, .1426, -.0560}, {145, -.0020, .2050, -.0980}, {149, .0020, .2350, -.1300}, {152.5, -.0100, .1500, -.0800},
        {155, -.055, -.030, .008}, {159, -.052, -.045, .016}, {163.6, -.062, -.030, .012}, {180, -.070, -.020, .010}};
    std::array<double, 9> R = turnAt(kTurnFrom);
    turn_.assign(1, R);
    for (int i = 0; i < int((180 - kTurnFrom) * 60); ++i) {
        const double at = kTurnFrom + (i + .5) / 60, w[3] = {-keyC(kTurn, at, 0), -keyC(kTurn, at, 1), -keyC(kTurn, at, 2)}, l = std::sqrt(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]), th = l / 60, c = std::cos(th), s = std::sin(th), C = 1 - c, x = w[0] / l, y = w[1] / l, z = w[2] / l;
        const double Q[9] = {c + x * x * C, y * x * C + z * s, z * x * C - y * s, x * y * C - z * s, c + y * y * C, z * y * C + x * s, x * z * C + y * s, y * z * C - x * s, c + z * z * C}; // by columns
        std::array<double, 9> n;
        for (int col = 0; col < 3; ++col) for (int row = 0; row < 3; ++row) n[col * 3 + row] = R[row] * Q[col * 3] + R[3 + row] * Q[col * 3 + 1] + R[6 + row] * Q[col * 3 + 2];
        turn_.push_back(R = n);
    }
    return true;
}

// How the planet lies at the time t: from the camera's directions to its own (by columns).
std::array<double, 9> Film::turnAt(double t)
{
    if (t > kTurnFrom && turn_.size() > 2) {
        const double at = clampd((t - kTurnFrom) * 60, 0, double(turn_.size()) - 1.001);
        const std::array<double, 9>&a = turn_[size_t(at)], &b = turn_[size_t(at) + 1];
        std::array<double, 9> r;
        for (int i = 0; i < 9; ++i) r[i] = lerp(a[i], b[i], at - std::floor(at));
        return r;
    }
    const double spin = -spinAt(t) * kD2R, c = std::cos(spin), s = std::sin(spin), C = 1 - c, al = std::sqrt(0.33 * 0.33 + 0.94 * 0.94 + 0.10 * 0.10), x = 0.33 / al, y = 0.94 / al, z = 0.10 / al;
    return {c + x * x * C, y * x * C + z * s, z * x * C - y * s, x * y * C - z * s, c + y * y * C, z * y * C + x * s, x * z * C + y * s, y * z * C - x * s, c + z * z * C};
}
double Film::spinAt(double t)
{
    const double x = clampd(t * 10, 0, double(spin_.size()) - 2.001);
    const int i = int(std::floor(x));
    return lerp(spin_[size_t(i)], spin_[size_t(i) + 1], x - i);
}

double Film::recAt(double u)
{
    // measured: the recording's sound against the song, 1.5 s at a time every 0.5 s (cross-correlation, whitened)
    static const Table off = {{11.30, -0.0015}, {11.50, 0.0460}, {22.90, 0.0460}, {23.10, 0.0060}, {38.50, 0.0060}, {38.70, -0.0007},
                              {81.40, -0.0007}, {81.60, 0.0105}, {106.90, 0.0105}, {107.10, -0.0012}};
    return u - key(off, u);
}
double filmRecAt(double u) { return Film::recAt(u); }

bool Film::init(QRhi* rhi, QRhiRenderPassDescriptor* finalPass)
{
    { // for trying the picture before the recording: ATOM_PRE=day,haze,... (see pre_)
        const QStringList v = qEnvironmentVariable("ATOM_PRE").split(QLatin1Char(','), Qt::SkipEmptyParts);
        for (int i = 0; i < std::min<int>(16, int(v.size())); ++i) if (v[i] != QLatin1String("_")) pre_[i] = v[i].toFloat();
        std::fill(std::begin(tune_), std::end(tune_), 1.f);
        const QStringList w = qEnvironmentVariable("ATOM_TUNE").split(QLatin1Char(','), Qt::SkipEmptyParts);
        for (int i = 0; i < std::min<int>(32, int(w.size())); ++i) if (w[i] != QLatin1String("_")) tune_[i] = w[i].toFloat();
    }
    rhi_ = rhi;
    finalPass_ = finalPass;
    if (!loaded()) return false;
    linear_.reset(rhi->newSampler(QRhiSampler::Linear, QRhiSampler::Linear, QRhiSampler::None, QRhiSampler::ClampToEdge, QRhiSampler::ClampToEdge));
    cubeS_.reset(rhi->newSampler(QRhiSampler::Linear, QRhiSampler::Linear, QRhiSampler::Linear, QRhiSampler::ClampToEdge, QRhiSampler::ClampToEdge, QRhiSampler::ClampToEdge));
    around_.reset(rhi->newSampler(QRhiSampler::Linear, QRhiSampler::Linear, QRhiSampler::Linear, QRhiSampler::Repeat, QRhiSampler::ClampToEdge));
    linear_->create(); cubeS_->create(); around_->create();

    cloud_.reset(rhi->newTexture(QRhiTexture::RGBA8, QSize(kCloud, kCloud), 1, QRhiTexture::CubeMap | QRhiTexture::RenderTarget | QRhiTexture::MipMapped | QRhiTexture::UsedWithGenerateMips));
    if (!cloud_->create()) { error = QStringLiteral("no memory for the film"); return false; }
    for (int f = 0; f < 6; ++f) {
        QRhiColorAttachment c(cloud_.get());
        c.setLayer(f);
        faceRt_[f].reset(rhi->newTextureRenderTarget(QRhiTextureRenderTargetDescription(c), QRhiTextureRenderTarget::PreserveColorContents));
        if (!faceRp_) faceRp_.reset(faceRt_[f]->newCompatibleRenderPassDescriptor());
        faceRt_[f]->setRenderPassDescriptor(faceRp_.get());
        faceRt_[f]->create();
        cloudU_[f].reset(rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, 16));
        cloudU_[f]->create();
    }
    auto ubo = [&](Own<QRhiBuffer>& b, int floats) { b.reset(rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, quint32(floats * 4))); b->create(); };
    ubo(bodyU_, 40 * 4); ubo(tubeU_, (3 * kRings + 6) * 4); ubo(auroraU_, 69 * 4); ubo(finalU_, 4 * 4);

    using B = QRhiShaderResourceBinding;
    for (int f = 0; f < 6; ++f) {
        cloudSrb_[f].reset(rhi->newShaderResourceBindings());
        cloudSrb_[f]->setBindings({B::uniformBuffer(0, B::FragmentStage, cloudU_[f].get())});
        cloudSrb_[f]->create();
    }
    ground_.reset(rhi->newTexture(QRhiTexture::RGBA8, QSize(1, 1)));
    ground_->create();
    bodySrb_.reset(rhi->newShaderResourceBindings());
    bodySrb_->setBindings({B::uniformBuffer(0, B::FragmentStage, bodyU_.get()), B::sampledTexture(1, B::FragmentStage, cloud_.get(), cubeS_.get()), B::sampledTexture(2, B::FragmentStage, ground_.get(), around_.get())});
    bodySrb_->create();
    tubeSrb_.reset(rhi->newShaderResourceBindings());
    tubeSrb_->setBindings({B::uniformBuffer(0, B::VertexStage | B::FragmentStage, tubeU_.get())});
    tubeSrb_->create();
    auroraSrb_.reset(rhi->newShaderResourceBindings());
    auroraSrb_->setBindings({B::uniformBuffer(0, B::FragmentStage, auroraU_.get())});
    auroraSrb_->create();

    auto full = shader("full.vert");
    cloudP_.reset(rhi->newGraphicsPipeline());
    cloudP_->setFlags(QRhiGraphicsPipeline::UsesScissor);
    cloudP_->setShaderStages({{QRhiShaderStage::Vertex, full}, {QRhiShaderStage::Fragment, shader("film_cloud.frag")}});
    cloudP_->setShaderResourceBindings(cloudSrb_[0].get());
    cloudP_->setRenderPassDescriptor(faceRp_.get());
    if (!cloudP_->create()) { error = QStringLiteral("the film's cloud shader failed"); return false; }
    return true;
}

void Film::resize(const QSize& inner, const QSize& out)
{
    out_ = out;
    if (!rhi_ || !cloud_ || inner == inner_ || inner.isEmpty()) return;
    inner_ = inner;
    using B = QRhiShaderResourceBinding;
    hdr_.reset(rhi_->newTexture(QRhiTexture::RGBA16F, inner, 1, QRhiTexture::RenderTarget));
    hdr_->create();
    hdrRt_.reset(rhi_->newTextureRenderTarget(QRhiTextureRenderTargetDescription(QRhiColorAttachment(hdr_.get()))));
    const bool first = !hdrRp_;
    if (first) hdrRp_.reset(hdrRt_->newCompatibleRenderPassDescriptor());
    hdrRt_->setRenderPassDescriptor(hdrRp_.get());
    hdrRt_->create();
    // the second drop's curtains are soft: they are worked out at half the size and laid over the rest (a quarter of the work)
    half_.reset(rhi_->newTexture(QRhiTexture::RGBA16F, QSize(std::max(1, (inner_.width() + 1) / 2), std::max(1, (inner_.height() + 1) / 2)), 1, QRhiTexture::RenderTarget));
    half_->create();
    halfRt_.reset(rhi_->newTextureRenderTarget(QRhiTextureRenderTargetDescription(QRhiColorAttachment(half_.get()))));
    halfRt_->setRenderPassDescriptor(hdrRp_.get());
    halfRt_->create();
    overSrb_.reset(rhi_->newShaderResourceBindings());
    overSrb_->setBindings({B::sampledTexture(1, B::FragmentStage, half_.get(), linear_.get())});
    overSrb_->create();
    mip_.clear(); mipRt_.clear(); downU_.clear(); upU_.clear(); downSrb_.clear(); upSrb_.clear();
    int a = inner.width(), b = inner.height();
    for (int i = 0; i < 8 && b > 12; ++i) {
        a = std::max(2, a >> 1); b = std::max(2, b >> 1);
        mip_.emplace_back(rhi_->newTexture(QRhiTexture::RGBA16F, QSize(a, b), 1, QRhiTexture::RenderTarget));
        mip_.back()->create();
        mipRt_.emplace_back(rhi_->newTextureRenderTarget(QRhiTextureRenderTargetDescription(QRhiColorAttachment(mip_.back().get())), QRhiTextureRenderTarget::PreserveColorContents));
        if (!mipRp_) mipRp_.reset(mipRt_.back()->newCompatibleRenderPassDescriptor());
        mipRt_.back()->setRenderPassDescriptor(mipRp_.get());
        mipRt_.back()->create();
    }
    const int n = int(mip_.size());
    for (int i = 0; i < n; ++i) {
        downU_.emplace_back(rhi_->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, 16)); downU_.back()->create();
        upU_.emplace_back(rhi_->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, 16)); upU_.back()->create();
        downSrb_.emplace_back(rhi_->newShaderResourceBindings());
        downSrb_.back()->setBindings({B::uniformBuffer(0, B::FragmentStage, downU_.back().get()), B::sampledTexture(1, B::FragmentStage, i == 0 ? hdr_.get() : mip_[size_t(i) - 1].get(), linear_.get())});
        downSrb_.back()->create();
        upSrb_.emplace_back(rhi_->newShaderResourceBindings());
        upSrb_.back()->setBindings({B::uniformBuffer(0, B::FragmentStage, upU_.back().get()), B::sampledTexture(1, B::FragmentStage, mip_[size_t(i)].get(), linear_.get())});
        upSrb_.back()->create();
    }
    finalSrb_.reset(rhi_->newShaderResourceBindings());
    finalSrb_->setBindings({B::uniformBuffer(0, B::FragmentStage, finalU_.get()), B::sampledTexture(1, B::FragmentStage, hdr_.get(), linear_.get()),
                            B::sampledTexture(2, B::FragmentStage, n ? mip_[0].get() : hdr_.get(), linear_.get())});
    finalSrb_->create();
    if (!first) return;

    auto full = shader("full.vert");
    QRhiGraphicsPipeline::TargetBlend add;
    add.enable = true;
    add.srcColor = add.dstColor = add.srcAlpha = add.dstAlpha = QRhiGraphicsPipeline::One;
    auto make = [&](Own<QRhiGraphicsPipeline>& p, const char* frag, QRhiShaderResourceBindings* srb, QRhiRenderPassDescriptor* rp, bool adds) {
        p.reset(rhi_->newGraphicsPipeline());
        p->setShaderStages({{QRhiShaderStage::Vertex, full}, {QRhiShaderStage::Fragment, shader(frag)}});
        if (adds) p->setTargetBlends({add});
        p->setShaderResourceBindings(srb);
        p->setRenderPassDescriptor(rp);
        if (!p->create()) error = QStringLiteral("the film shader %1 failed").arg(QLatin1String(frag));
    };
    make(bodyP_, "film_body.frag", bodySrb_.get(), hdrRp_.get(), false);
    auto tubeP = [&](Own<QRhiGraphicsPipeline>& p, const char* name) { // strips made in the vertex shader, their light added
        p.reset(rhi_->newGraphicsPipeline());
        p->setTopology(QRhiGraphicsPipeline::TriangleStrip);
        p->setShaderStages({{QRhiShaderStage::Vertex, shader((QByteArray(name) + ".vert").constData())}, {QRhiShaderStage::Fragment, shader((QByteArray(name) + ".frag").constData())}});
        p->setTargetBlends({add});
        p->setShaderResourceBindings(tubeSrb_.get());
        p->setRenderPassDescriptor(hdrRp_.get());
        if (!p->create()) error = QStringLiteral("the film shader %1 failed").arg(QLatin1String(name));
    };
    tubeP(sheetP_, "film_sheet"); tubeP(threadP_, "film_thread");
    make(auroraP_, "film_aurora.frag", auroraSrb_.get(), hdrRp_.get(), false);
    make(overP_, "film_over.frag", overSrb_.get(), hdrRp_.get(), true);
    if (n) {
        make(downP_, "film_down.frag", downSrb_[0].get(), mipRp_.get(), false);
        make(upP_, "film_up.frag", upSrb_[0].get(), mipRp_.get(), true);
    }
    finalP_.reset(rhi_->newGraphicsPipeline());
    finalP_->setShaderStages({{QRhiShaderStage::Vertex, full}, {QRhiShaderStage::Fragment, shader("film_final.frag")}});
    QRhiGraphicsPipeline::TargetBlend over;
    over.enable = true;
    over.srcColor = QRhiGraphicsPipeline::SrcAlpha; over.dstColor = QRhiGraphicsPipeline::OneMinusSrcAlpha;
    over.srcAlpha = QRhiGraphicsPipeline::One; over.dstAlpha = QRhiGraphicsPipeline::OneMinusSrcAlpha;
    finalP_->setTargetBlends({over});
    finalP_->setShaderResourceBindings(finalSrb_.get());
    finalP_->setRenderPassDescriptor(finalPass_);
    if (!finalP_->create()) error = QStringLiteral("the film's last shader failed");

}

void Film::bakeSome(QRhiCommandBuffer* cb, QRhiResourceUpdateBatch*& u, int tiles)
{
    constexpr int per = kCloud / kTile, all = 6 * per * per;
    for (int k = 0; k < tiles && tile_ < all; ++k, ++tile_) {
        const int f = tile_ / (per * per), x = (tile_ % (per * per)) % per, y = (tile_ % (per * per)) / per;
        cb->beginPass(faceRt_[f].get(), Qt::black, {1.f, 0}, u);
        u = nullptr;
        cb->setGraphicsPipeline(cloudP_.get());
        cb->setViewport(QRhiViewport(0, 0, float(kCloud), float(kCloud)));
        cb->setScissor(QRhiScissor(x * kTile, y * kTile, kTile, kTile));
        cb->setShaderResources(cloudSrb_[f].get());
        cb->draw(3);
        cb->endPass();
    }
    if (tile_ >= all && !mipped_) {
        if (!u) u = rhi_->nextResourceUpdateBatch();
        u->generateMips(cloud_.get());
        mipped_ = true;
        baked_ = true;
    }
}

void Film::bake(QRhiCommandBuffer* cb, QRhiResourceUpdateBatch*& u)
{
    if (!cloudP_) return;
    if (!grounded_) { // the ground's picture is read on another thread; the planet waits for it, the window does not
        if (!map_.valid()) map_ = std::async(std::launch::async, [] {
            const QString beside = QCoreApplication::applicationDirPath() + QStringLiteral("/textures/earth8k.jpg");
            QImageReader r(QFileInfo::exists(beside) ? beside : QStringLiteral(ATOM_ROOT "/textures/earth8k.jpg"));
            r.setAllocationLimit(0);
            return r.read().convertToFormat(QImage::Format_RGBA8888);
        }).share();
        if (bakeRate_ > 100 || map_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            const QImage im = map_.get();
            map_ = {};
            grounded_ = true;
            if (im.isNull()) error = QStringLiteral("no textures/earth8k.jpg");
            else {
                if (!u) u = rhi_->nextResourceUpdateBatch();
                ground_->destroy();
                ground_->setPixelSize(im.size());
                ground_->setFlags(QRhiTexture::MipMapped | QRhiTexture::UsedWithGenerateMips);
                ground_->create();
                u->uploadTexture(ground_.get(), im);
                u->generateMips(ground_.get());
            }
        }
    }
    if (baked_) return;
    if (!uploaded_) {
        if (!u) u = rhi_->nextResourceUpdateBatch();
        uploaded_ = true;
        for (int f = 0; f < 6; ++f) { const float face[4] = {float(f), 1, 0, 0}; u->updateDynamicBuffer(cloudU_[f].get(), 0, 16, face); }
    }
    bakeSome(cb, u, bakeRate_);
}

// Before the recording (the song's first 50.8 s): the planet and the moon as on YouTube (kPre, FilmPre.inc), drawn by the
// same shader as the recording's planet and moon. Over the last seconds the moon is brought onto the recording's first one.
void Film::prelude(float* d, double t, double k, double W, double H, double m0, double m1, double m2, double m3)
{
    auto P = [&](int c) { return keyC(kPre, t, c); };
    const double in = sstep(-50.8, -49.9, t); // the song begins
    const double j = sstep(-14.0, -0.4, t), j2 = sstep(-18.0, -12.0, t), dx = m0 / kPx - 0.4900, dy = m1 / kPx - 0.4230, dr = (m2 + m3) / 2 / kPx - 0.1222;
    const double Ax = P(0), Ay = P(1), Arx = P(2), Ary = P(3), Aang = P(4), Alit = P(5);
    const double end = sstep(-2.4, 0, t); // the last seconds glide to exactly where the film part starts
    const double Bx = lerp(P(6) + dx * j, m0 / kPx, end), By = lerp(P(7) + dy * j, m1 / kPx, end), Brx = lerp(std::sqrt(P(8) * P(9)) + dr * j2, m2 / kPx, end), Bry = Brx, Bang = P(10);
    const double R = (Arx + Ary) / 2, a = (Arx - Ary) / (Arx + Ary), full = sstep(-31.6, -28.8, t); // from 11:42 on it is lit all over
    const double spin = (-spinAt(0) + t * 0.5) * kD2R, c = std::cos(spin), s = std::sin(spin), C = 1 - c;
    double A[3] = {0.33, 0.94, 0.10};
    const double al = std::sqrt(A[0] * A[0] + A[1] * A[1] + A[2] * A[2]);
    const double x = A[0] / al, y = A[1] / al, z = A[2] / al;
    const double Rm[9] = {c + x * x * C, y * x * C + z * s, z * x * C - y * s, x * y * C - z * s, c + y * y * C, z * y * C + x * s, x * z * C + y * s, y * z * C - x * s, c + z * z * C};
    const double plOn = in * (1 - sstep(-18.5, -17.7, t)), cor = sstep(-19.2, -17.8, t), rimB = 1 - sstep(-20.8, -17.8, t);
    // how much of the planet the moon leaves seen: its glow goes with it
    double seen = 1;
    {
        const double r1 = R, r2 = (Brx + Bry) / 2, dd = std::hypot(Ax - Bx, Ay - By);
        double over = 0;
        if (dd <= std::abs(r1 - r2)) over = kPi * std::min(r1, r2) * std::min(r1, r2);
        else if (dd < r1 + r2) {
            const double a1 = std::acos(clampd((dd * dd + r1 * r1 - r2 * r2) / (2 * dd * r1), -1, 1)), a2 = std::acos(clampd((dd * dd + r2 * r2 - r1 * r1) / (2 * dd * r2), -1, 1));
            over = r1 * r1 * a1 + r2 * r2 * a2 - 0.5 * std::sqrt(std::max(0.0, (-dd + r1 + r2) * (dd + r1 - r2) * (dd - r1 + r2) * (dd + r1 + r2)));
        }
        seen = 1 - over / (kPi * r1 * r1);
    }
    const double glowK = 0.2 + 0.8 * seen;
    float* o = d;
    o = put4(o, k, W, H, t);
    o = put4(o, Ax, Ay, R, plOn);
    o = put4(o, a, 0, pre_[10] > 0 ? pre_[10] : key(k_capH, 0), pre_[15] > 0 ? pre_[15] : key(k_contrast, 0));
    o = put4(o, Rm[0], Rm[1], Rm[2], 0); o = put4(o, Rm[3], Rm[4], Rm[5], 0); o = put4(o, Rm[6], Rm[7], Rm[8], 0); o = put4(o, 0, 0, 0, 1);
    o = put4(o, 0, 0, 0, pre_[0] * (1 + 0.8 * full)); // terr, milky, dawn, day: brighter when it is all lit
    o = put4(o, pre_[1], 0, Aang, pre_[14]);       // haze, warm, sun's angle, cumul
    o = put4(o, 0, 0.5, 0, 0);                  // night, rimW, rimIn, hot
    o = put4(o, pre_[2] * in * glowK * kHalo, pre_[3], pre_[4] * in * glowK * kHalo, (1 - full) * pre_[9]); // haloB, haloW, wideG, dusk
    o = put4(o, Bx, By, (Brx + Bry) / 2, 0);    // the corona
    o = put4(o, lerp(0.9 * cor, key(k_corGain, 0), end), lerp(lerp(0.32, pre_[11], 1 - sstep(-8.0, 0.0, t)), key(k_corBlue, 0), end), lerp(0.62, key(k_corLen, 0), end), pre_[12]);
    o = put4(o, Bx, By, Brx, Bry);              // the moon
    o = put4(o, Bang - kPi / 2, in, pre_[5] * rimB, pre_[6]);
    o = put4(o, pre_[7], pre_[8], 0, 0);         // (no night patch before the recording:) the moon's lit edge, the light's height
    o = put4(o, lerp(Alit, 1, full), 0, 0, pre_[13]); // how much of the planet is lit
    // the copies, out of the moon's rim (kCopies)
    float* sp = o + 10 * 4;
    const double Br = (Brx + Bry) / 2, early = 1 - sstep(-4.5, -0.5, t), thick = 1.7 * early;
    double off[5], sz[5], g[5];
    for (int n = 0; n < 5; ++n) {
        sz[n] = keyC(kCopies, t, 5 + n);
        off[n] = (keyC(kCopies, t, n) - sz[n]) * Br; // from its outer edge and its size
        g[n] = keyC(kCopies, t, 10 + n);
    }
    // lit on its outer side, standing, before the recording; on its upper outer side, as there, when it starts
    const double lx = lerp(0.5, 0.92, early), ly = lerp(-0.87, -0.40, early);
    for (int i = 0; i < 10; ++i) {
        const int n = i / 2;
        const double side = i % 2 ? 1 : -1;
        double cx = Bx + side * off[n], cy = By, cr = Br * sz[n], cg = g[n];
        if (n < 3) {
            const Table* const to[6] = {&kSIDEINL, &kSIDEINR, &kSIDEMIDL, &kSIDEMIDR, &kSIDEOUTL, &kSIDEOUTR};
            static const double g0[3] = {1, 0.45, 0.22};
            cx = lerp(cx, keyC(*to[i], 0, 0) / kPx, end); cy = lerp(cy, keyC(*to[i], 0, 1) / kPx, end); cr = lerp(cr, keyC(*to[i], 0, 2) / kPx, end); cg = lerp(cg, g0[n], end);
        }
        o = put4(o, cx, cy, cr, 0);
        sp = put4(sp, side * lerp(lx, 0.5, end), lerp(ly, -0.87, end), cg, thick * (1 - end));
    }
}

// The wide lens draws a ball at the picture's side out into an egg. Before the first drop nothing else has to fit that lens, so the planet is seen through a long one:
// its place and size stay. Once it rises (from 0:09.8 on) its upper edge stays, and its width a little below that. On the way to the first drop the lens grows wide while the planet only goes on
// growing slowly, as at the show (a fifth from 0:33 to 0:38.7, nothing sudden; tools/eggfit/size.py), and arrives as large as it is when the light tube stands there.
void Film::roundBall(double* ball, double t)
{
    const double kDown = 0.155; // the width is taken this far below the upper edge
    const double open = sstep(33.0, 38.8, t), F0 = ball[3], F = t < 0 ? 2.2 : 2.2 * std::pow(0.40 / 2.2, open);
    if (t < 0) {
        const double x = keyC(kPre, t, 0) - 0.5, y = keyC(kPre, t, 1) - 0.28125, R = (keyC(kPre, t, 2) + keyC(kPre, t, 3)) / 2, d = std::sqrt((F / R) * (F / R) + 1), l = std::sqrt(x * x + y * y + F * F);
        ball[0] = x / l * d; ball[1] = y / l * d; ball[2] = F / l * d; ball[3] = F;
        return;
    }
    // where the ball c through the lens f has its upper edge, and half its width kDown below that
    const auto wide = [](double f, double at, double w, double y) { const double k = (y * std::sin(at) + f * std::cos(at)) / std::cos(w); return std::sqrt(std::max(k * k - y * y - f * f, 0.0)); };
    const auto look = [&](const double* c, double f, double& x, double& top, double& half) { const double d = std::sqrt(c[0] * c[0] + c[1] * c[1] + c[2] * c[2]), w = std::asin(std::min(1 / d, 1.0)), at = std::atan2(c[1], c[2]); x = c[0] / c[2] * f; top = std::tan(at - w) * f; half = wide(f, at, w, top + kDown); };
    const double tb = std::min(t, 38.5), c0[3] = {keyC(ballWay(), tb, 0), keyC(ballWay(), tb, 1), keyC(ballWay(), tb, 2)}, c1[3] = {keyC(ballWay(), 39.0, 0), keyC(ballWay(), 39.0, 1), keyC(ballWay(), 39.0, 2)};
    double x, top, half, x1, top1, half1;
    { // before: a circle as wide as the ball is through the lens it was measured with
        const double d = std::sqrt(c0[0] * c0[0] + c0[1] * c0[1] + c0[2] * c0[2]), w = std::asin(std::min(1 / d, 1.0)), at = std::atan2(c0[1], c0[2]), s = std::sin(w), c = std::cos(at), r = F0 * s / std::sqrt(std::max(c * c - s * s, 1e-6)) * lerp(1, 0.925, sstep(29.0, 38.5, t));
        x = c0[0] / c0[2] * F0; top = std::tan(at - w) * F0; half = std::sqrt(std::max(2 * r * kDown - kDown * kDown, 1e-4));
    }
    look(c1, 0.40, x1, top1, half1);
    const double go = sstep(37.6, 38.95, t);
    x = lerp(x, x1, go); top = lerp(top, top1, go); half = lerp(half, half1, go);
    const double up = std::atan(top / F);
    double lo = 0.01, hi = 1.2;
    for (int i = 0; i < 40; ++i) { const double m = (lo + hi) / 2; (wide(F, up + m, m, top + kDown) < half ? lo : hi) = m; }
    const double w = (lo + hi) / 2, at = up + w, d = 1 / std::sin(w), end = sstep(38.8, 39.0, t);
    ball[1] = lerp(std::sin(at) * d, c1[1], end); ball[2] = lerp(std::cos(at) * d, c1[2], end); ball[0] = lerp(x / F * std::cos(at) * d, c1[0], end); ball[3] = F;
}

void Film::prepare(QRhiCommandBuffer* cb, QRhiResourceUpdateBatch*& u, double t, float fade, const Output& out, float alpha)
{
    drawn_ = false;
    if (!bodyP_ || !hdrRt_ || !finalP_) return;
    bake(cb, u);
    if (!u) u = rhi_->nextResourceUpdateBatch();
    const double W = inner_.width(), H = inner_.height(), k = std::min(W, H / 0.5625);
    const bool black = t >= 138.13 && t < 138.97;
    // The planet before the camera. With the light tube its lens is wider (0.40 picture widths long): only with that one do the planet's edge and
    // the light's arcs both come out as filmed. It changes in the flash that lights the tube.
    double F = 0.55 - 0.15 * sstep(38.82, 39.0, t) * (1 - sstep(101, 107.5, t)), ball[4] = {keyC(ballWay(), t, 0), keyC(ballWay(), t, 1), keyC(ballWay(), t, 2), F};
    if (t < 39.0) roundBall(ball, t); // (before the drop: round, not drawn out by the wide lens)
    auto K = [&](const Table& tab) { return key(tab, t); };

    // the corona, the planet, the moon (body)
    {
        float d[40 * 4] = {};
        float* o = d;
        const double m0 = keyC(kMoon, t, 0), m2 = keyC(kMoon, t, 2), m3 = m2, m1 = keyC(kMoon, t, 1) + keyC(kMoon, t, 3) - m2, m4 = keyC(kMoon, t, 4);
        const double /*round: filmed on the dome it is up to a sixth wider than high; its width and its lower edge stay*/ cr = sstep(16.1, 20.2, t) * (1 - sstep(38.75, 39.05, t)), moonOn = t < 39.1 ? 1 - sstep(38.8, 39.05, t) : 0;
        const double g = sstep(9.75, 10.4, t), mc2 = (m2 + m3) / 2 * lerp(1, 0.985, g);
        const std::array<double, 9> R = turnAt(t);
        o = put4(o, k, W, H, t);
        o = put4(o, 0, 0, 1, t < 9.85 ? 0 : sstep(9.85, 10.15, t));
        o = put4(o, 0, sstep(30, 39, t), 0, 0); // (y: the planet's whole edge shines a little)
        o = put4(o, R[0], R[1], R[2], 0); o = put4(o, R[3], R[4], R[5], 0); o = put4(o, R[6], R[7], R[8], 0);
        o = put4(o, 0, 0, 0, 1);
        o = put4(o, 0, 0, 0, 0);
        o = put4(o, 0, 0, 0, 0);
        static const Table kRimC = {{15.2, 0}, {16.3, 1}, {37.5, 1}, {39.2, 0}}, kSoft = {{80, 0}, {86, 0.06}, {92, 0.16}, {98, 0.50}, {104, 0.9}, {108, 1}, {109.5, 0}};
        static const Table kReach = {{14, 0.45}, {18, 0.08}, {37, 0.0}, {39, -0.10}, {46, -0.12}, {57, 0.04}, {62, 0.64}, {66, 0.36}, {74, 0.28}, {78, -0.05}, {86, 0.38}, {92, 0.27}, {98, 0.10}, {104, 0}}, kBlur = {{20, 0.5}, {38, 0.3}, {46, 0.25}, {54, 0.03}, {80, 0}, {86, 0.42}, {92, 0.42}, {98, 0.55}, {109, 0.55}, {110, 0}};
        static const Table kCreamX = {{30, 0.05}, {38, 0.42}, {48, 0.55}, {57, 0.84}, {62, 0.45}, {68, 0.70}, {76, 0.84}, {83, 0.62}, {88, 0.52}, {92, 0.76}, {98, 0.72}, {107, 0.25}}, kCreamY = {{30, -0.85}, {38, -0.55}, {48, -0.42}, {57, -0.05}, {62, 0.62}, {68, 0.45}, {76, 0.30}, {83, 0.52}, {88, 0.62}, {92, 0.42}, {98, 0.50}, {107, 0.75}};
        o = put4(o, K(k_night) * tune_[0], K(kCreamX), K(kCreamY), K(kRimC)); // (y, z: which side of the planet the light turns cream on; w: a cream rim all along its edge)
        o = put4(o, K(kSoft), sstep(9.6, 9.9, t) * (1 - sstep(110.2, 110.7, t)), K(kReach), K(kBlur)); // how hazy it is seen from close by; whether it has the first drop's light, how far round that reaches, how soft its clouds look
        o = put4(o, m0 / kPx, m1 / kPx, mc2 / kPx, 0);          // the corona
        o = put4(o, K(k_corGain), K(k_corBlue), K(k_corLen), K(k_veil));
        o = put4(o, m0 / kPx, m1 / kPx, m2 / kPx, m3 / kPx);
        o = put4(o, m4 * kD2R, moonOn, cr * lerp(0.56, 0.34, sstep(28, 37, t)), K(k_moonB));
        o = put4(o, 0, 0, 0, 0);
        o = put4(o, 0, 0, 0, K(k_moonFill));
        const double gi = 1 - sstep(2.4, 4.3, t), gm = (1 - sstep(0.8, 2.3, t)) * lerp(0.62, 0.45, sstep(-3, 0, t)), go = (1 - sstep(0.3, 1.6, t)) * lerp(0.4, 0.22, sstep(-3, 0, t));
        const Table* sides[6] = {&kSIDEINL, &kSIDEINR, &kSIDEMIDL, &kSIDEMIDR, &kSIDEOUTL, &kSIDEOUTR};
        const double dx[6] = {-0.5, 0.5, -0.5, 0.5, -0.5, 0.5}, gg[6] = {gi, gi, gm, gm, go, go};
        float* sp = o + 10 * 4;
        // Before the recording (the show's 11:58.5 to 12:12.5, as on YouTube): the copies come out of the moon's rim one after
        // the other, the inner ones first, and slide out to where the recording starts with them.
        const double born[3] = {sstep(-12.6, -10.4, t), sstep(-10.8, -8.6, t), sstep(-9.2, -7.0, t)};
        for (int i = 0; i < 6; ++i) {
            const double b = t < 0 ? born[i / 2] : 1, ease = 1 - (1 - b) * (1 - b);
            const double x = lerp(m0, keyC(*sides[i], t, 0), ease), y = lerp(m1, keyC(*sides[i], t, 1), ease), r = lerp(m2 * 0.97, keyC(*sides[i], t, 2), ease);
            o = put4(o, x / kPx, y / kPx, r / kPx, 0);
            sp = put4(sp, dx[i], -0.87, gg[i] * b * b, 0); // dim while it still lies on the moon
        }
        if (t < 0) prelude(d, t, k, W, H, m0, m1, m2, m3);
        // the planet as a ball, its sun, its look: the sun stands behind the viewer, a little to the side; after 1:47 behind the planet
        double L[3], day, warm, air, hot, wide = 0;
        if (t < 0) {
            const double full = sstep(-31.6, -28.8, t), share = lerp(keyC(kPre, t, 5), 0.97, full), ang = keyC(kPre, t, 4), z = clampd(2 * share - 1, -0.98, 0.98), r = std::sqrt(1 - z * z);
            L[0] = std::cos(ang) * r; L[1] = std::sin(ang) * r; L[2] = -z;
            day = 1.15; warm = 0; air = 1; hot = 0;
        } else {
            static const Table kSunZ = {{10, -0.6}, {36, -0.6}, {39, -0.32}, {47, -0.36}, {53, -0.5}, {70, -0.42}, {78, -0.3}, {90, -0.25}, {98, -0.42}, {104, -0.6}, {107, -0.5}, {109.4, 0.5}, {111, 0.8}, {163.6, 0.8}};
            static const Table kDay = {{10, 3.6}, {13.7, 3.2}, {14.9, 2.0}, {17.5, 1.6}, {38.5, 1.3}, {39, 0.92}, {50, 0.84}, {57, 0.78}, {64, 0.90}, {70, 1.05}, {78, 1.5}, {84, 1.9}, {96, 1.75}, {104, 1.5}, {107.4, 1.5}, {108.4, 1.25}, {109.2, 0.5}, {110, 0.09}, {110.7, 0}};
            const double a = K(k_sunA) * kD2R, z = K(kSunZ), r = std::sqrt(1 - z * z);
            L[0] = std::cos(a) * r; L[1] = std::sin(a) * r; L[2] = z;
            static const Table kWide = {{9.75, 0}, {10.4, 0.9}, {12, 1.2}, {14.5, 1.1}, {16.5, 0.55}, {18.5, 0.25}, {38, 0.18}, {40, 0.05}, {110, 0}}; // the blue light far round it, strongest while the moon leaves it
            static const Table kAir = {{10, 0.9}, {16, 0.8}, {38, 0.7}, {40, 0.28}, {163, 0.28}};
            static const Table kWarm = {{18, 0}, {38, 0.3}, {39.5, 0.6}, {48, 0.62}, {53, 0.55}, {57, 0.6}, {61, 0.6}, {66, 0.3}, {72, 0.25}, {76, 0.6}, {84, 0.9}, {92, 1}, {98, 0.6}, {104, 0.4}, {107, 0.7}, {109, 0.2}, {110.8, 0}, {124.1, 0}, {124.6, 0.72}, {153, 0.72}, {155, 0.2}, {156.6, 0.4}, {158, 0.85}}; // (at night: how far its clouds hide)
            day = K(kDay); warm = K(kWarm); air = K(kAir); wide = K(kWide); hot = K(k_hot);
        }
        float* w = d + 37 * 4;
        w = put4(w, ball[0], ball[1], ball[2], ball[3]);
        w = put4(w, L[0], L[1], L[2], wide * tune_[14]);
        put4(w, day * tune_[1], warm * tune_[2], air * tune_[3], hot * tune_[4] * (1 + 0.7 * sstep(155.5, 158, t)));
        u->updateDynamicBuffer(bodyU_.get(), 0, sizeof d, d);
    }
    tube(u, t, k, W, H, ball);
    aurora(u, t, k, W, H, ball);
    // glow, and the last numbers
    for (size_t i = 0; i < mip_.size(); ++i) {
        const QSize src = i == 0 ? inner_ : mip_[i - 1]->pixelSize();
        const float dn[4] = {1.f / src.width(), 1.f / src.height(), i == 0 ? 0.35f : 0.f, i == 0 ? 1.f + float(sstep(53, 58, t) - 0.92 * sstep(43, 45, t) * sstep(52.5, 51, t)) : 0.f}; // w: the picture's alpha is the light tube
        u->updateDynamicBuffer(downU_[i].get(), 0, 16, dn);
        const QSize s = mip_[i]->pixelSize();
        const float up[4] = {0.5f / s.width(), 0.5f / s.height(), 0.82f, 0};
        u->updateDynamicBuffer(upU_[i].get(), 0, 16, up);
    }
    {
        static const Table glow = {{0, .085}, {9, .10}, {11, .10}, {12.6, .040}, {15.5, .040}, {18, .07}, {38, .04}, {39, .10}, {46, .085}, {52, .05}, {56, .03}, {84, .02}, {108, .02}, {111, .04}, {125, .030}, {153, .030}, {163, .045}};
        const double beat = t > 38.8 && t < 51.5 ? std::fmod(t + 0.06 - kPulse0 + kBeat2, kBeat2) - 0.06 : 1; // (seen from outside, each beat throws blue light far round the tube)
        const double bl = key(glow, t) * kGlow * (t >= 0 ? tune_[5] : 1) * (1 + 0.9 * sstep(-0.05, 0.0, beat) * (1 - sstep(0.09, 0.20, beat)));
        const double fl = t >= 138.97 ? 0.9 * sstep(138.96, 139.02, t) * std::exp(-(t - 138.97) / 0.20) : 0; // the drop's second half comes in with a flash
        float d[16] = {};
        float* o = d;
        o = put4(o, bl, 1, fl, (black ? 0 : 1) * fade);
        o = put4(o, std::fmod(t, 1000.0), alpha, out.format == Output::Linear ? 1 : 0, out.white);
        o = put4(o, 0.0006, 0.0009, 0.0018, 0);
        o = put4(o, out.head, out.headFull, out.wide, out.format == Output::Bits8 ? 1.0 / 255 : 1.0 / 1023);
        u->updateDynamicBuffer(finalU_.get(), 0, sizeof d, d);
    }

    const bool curtains = auroraOn_ && auroraP_ && overP_;
    if (curtains) {
        cb->beginPass(halfRt_.get(), Qt::black, {1.f, 0}, u);
        u = nullptr;
        cb->setGraphicsPipeline(auroraP_.get());
        cb->setViewport(QRhiViewport(0, 0, float(half_->pixelSize().width()), float(half_->pixelSize().height())));
        cb->setShaderResources(auroraSrb_.get());
        cb->draw(3);
        cb->endPass();
    }
    cb->beginPass(hdrRt_.get(), Qt::black, {1.f, 0}, u);
    u = nullptr;
    cb->setViewport(QRhiViewport(0, 0, float(W), float(H)));
    cb->setGraphicsPipeline(bodyP_.get());
    cb->setShaderResources(bodySrb_.get());
    cb->draw(3);
    if (tubeOn_ && threadP_) {
        cb->setGraphicsPipeline(sheetP_.get()); cb->setShaderResources(tubeSrb_.get()); cb->draw(802, quint32(kSheets + 50)); // (and the faint outer skin of the funnel)
        cb->setGraphicsPipeline(threadP_.get()); cb->setShaderResources(tubeSrb_.get()); if (threads_ > 0) cb->draw(194, quint32(threads_));
    }
    if (curtains) { cb->setGraphicsPipeline(overP_.get()); cb->setShaderResources(overSrb_.get()); cb->draw(3); }
    cb->endPass();
    for (size_t i = 0; i < mip_.size() && downP_; ++i) {
        const QSize s = mip_[i]->pixelSize();
        cb->beginPass(mipRt_[i].get(), Qt::black, {1.f, 0});
        cb->setViewport(QRhiViewport(0, 0, float(s.width()), float(s.height())));
        cb->setGraphicsPipeline(downP_.get());
        cb->setShaderResources(downSrb_[i].get());
        cb->draw(3);
        cb->endPass();
    }
    for (size_t i = mip_.empty() ? 0 : mip_.size() - 1; i > 0 && upP_; --i) {
        const QSize s = mip_[i - 1]->pixelSize();
        cb->beginPass(mipRt_[i - 1].get(), Qt::black, {1.f, 0});
        cb->setViewport(QRhiViewport(0, 0, float(s.width()), float(s.height())));
        cb->setGraphicsPipeline(upP_.get());
        cb->setShaderResources(upSrb_[i].get());
        cb->draw(3);
        cb->endPass();
    }
    drawn_ = true;
}

namespace {
// As clampd, but it sets in gently: the tube's axis must bend nowhere all at once, or its outline shows a hump there.
double gently(double x, double lo, double hi, double k)
{
    const auto soft = [k](double y) { return y / k > 30 ? y : k * std::log1p(std::exp(y / k)); };
    return lo + soft(x - lo) - soft(x - hi);
}
}

// The light tube is one solid body from its first second to its last (FilmTube.inc): rings round an axis that passes beside the planet's middle, wide round the
// planet, narrow some way above it, and opening again far out into a funnel. The camera stands beside it at first, comes in through its wall (at about 0:54)
// and turns about in it. The rings' places before the camera, in planet radii: middle, facing, size (its logarithm).
void Film::arcs(double t, const double* ball, double (*mid)[3], double (*face)[3], double* size)
{
    // (through the wall, at 0:52.2 to 0:53.4, it really goes that fast)
    static const Table lie = steady(kLie, 43.4, 57.0, [](double s) { return .62 * sstep(43.4, 45.0, s) * (1 - sstep(51.0, 52.2, s)) + .16 * sstep(51.4, 52.2, s) * (1 - sstep(53.2, 54.0, s)) + .60 * sstep(53.4, 54.6, s) * (1 - sstep(55.6, 57.0, s)); });
    double q[18];
    for (int k = 0; k < 18; ++k) q[k] = keyC(lie, t, k);
    const double yaw = q[0] * kD2R, pitch = q[1] * kD2R, a[3] = {std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch)};
    const double ul = std::hypot(a[0], a[2]), u[3] = {-a[2] / ul, 0, a[0] / ul}, v[3] = {a[1] * u[2] - a[2] * u[1], a[2] * u[0] - a[0] * u[2], a[0] * u[1] - a[1] * u[0]};
    int w = 0;
    while (w < 2 && t > kWideAt[w + 1]) ++w;
    const double wm = sstep(kWideAt[w], kWideAt[w + 1], t);
    for (int i = 0; i < kRings; ++i) {
        const double h = keyC(kRise, t, i), by = gently((2 - h) / 2.5, -1, 1.5, 0.22), far1 = gently((h - 3.5) / 4, 0, 2, 0.22), far2 = gently((h - 4.5) / 4, 0, 3.4, 0.30), bent = (gently(h, -1.6, 7, 0.8) - 2.5) / 3,
                     mid1 = std::exp(-(h - 1.2) * (h - 1.2) / 2.25), mid2 = std::exp(-(h - 3.4) * (h - 3.4) / 2.25);
        const double lu = q[4] + by * q[6] + far1 * q[10], lv = q[5] + by * q[7] + far1 * q[11], bu = q[2] + bent * bent * q[8] + far2 * q[12] + mid1 * q[14] + mid2 * q[16], bv = q[3] + bent * bent * q[9] + far2 * q[13] + mid1 * q[15] + mid2 * q[17];
        const double len = std::sqrt(1 + lu * lu + lv * lv);
        for (int k = 0; k < 3; ++k) { mid[i][k] = ball[k] + bu * u[k] + bv * v[k] + h * a[k]; face[i][k] = (a[k] + lu * u[k] + lv * v[k]) / len; }
        size[i] = lerp(keyC(kWide, h, w), keyC(kWide, h, w + 1), wm);
    }
}

// A place on the tube's skin that stays the same while the circles above move along it (counted as they stand from 0:52.2 on, 0..8): the lines keep to it.
double own(double h)
{
    static const Table own_ = [] {
        Table k = {{-4, -2.4}};
        const auto& r = kRise.back();
        for (size_t i = 2; i + 2 < r.size(); ++i) k.push_back({r[i], (double(i) - 2) / 4});
        k.push_back({13, 9.1}); // (far out in the funnel there are more of them)
        k.push_back({18, 10.4});
        return k;
    }();
    return key(own_, h);
}

// The first drop: a tube of light threads beside the planet, narrow in the middle, wide at both ends; the camera flies round it and
// into it.
void Film::tube(QRhiResourceUpdateBatch* u, double t, double k, double W, double H, const double* ball)
{
    tubeOn_ = t > 38.66 && t < 83.9;
    if (!tubeOn_) return;
    static const Table gain = {{38.72, 0}, {38.78, 1}, {52, 1}, {60, 1}, {81.80, 1}, {82.0, 0.42}, {82.7, 0.20}, {83.5, 0}};
    static const Table fill = {{38.7, 1.0}, {41, 0.50}, {43.6, 0.48}, {45, 0.64}, {50, 0.62}, {51.5, 0.48}, {53, 0.36}, {56, 0.54}, {62, 0.66}, {72, 0.70}, {80, 0.66}, {83, 0.3}};
    static const Table many = {{38.7, 1}, {52, 1}, {56, 0.8}, {62, 0.62}, {70, 0.24}, {82, 0.22}};
    // The very first beat's light shoots up to the mouth in a fifth of a second; the later ones: kComes, kGoes (FilmTube.inc).
    static const Table reach = {{38.72, 1.5}, {38.80, 3.8}, {38.86, 5.2}, {38.93, 6.8}, {39.05, 8.6}};
    static const Table mouth = {{38.7, 7.5}, {50.4, 7.6}, {51.2, 7.8}, {52.8, 8.2}, {53, 8.2}, {57, 8.8}, {64, 8.4}, {78, 8.6}, {82, 7.6}, {83, 6.8}}; // the far mouth fades out as it passes the viewer
    float d[(3 * kRings + 6) * 4] = {};
    float* o = put4(d, k, W, H, t);
    double mid[kRings][3], face[kRings][3], size[kRings];
    arcs(t, ball, mid, face, size);
    for (int i = 0; i < kRings; ++i) o = put4(o, mid[i][0], mid[i][1], mid[i][2], keyC(kComes, t, i));
    for (int i = 0; i < kRings; ++i) o = put4(o, face[i][0], face[i][1], face[i][2], keyC(kGoes, t, i));
    o = put4(o, ball[0], ball[1], ball[2], ball[3]);
    o = put4(o, key(gain, t) * tune_[6], key(fill, t) * tune_[7], key(reach, t), key(many, t) * tune_[8]);
    threads_ = int(std::clamp(std::ceil(kThreads * key(many, t) * tune_[8] * lerp(0.34, 0.62, sstep(50.5, 54.0, t))), 0.0, double(kThreads))); // seen from outside a third of them are enough
    const double since = t < kPulse0 - 0.05 ? t - 38.925 : std::fmod(t + 0.06 - kPulse0, kBeat2) - 0.06;
    o = put4(o, since, key(mouth, t) + tune_[16] - 1, (t > 82.3 ? 0 : t < 39.53 ? 0.85 : 1) * tune_[9], sstep(50.5, 54.0, t));
    for (int i = 0; i < kRings; ++i) o = put4(o, size[i], own(keyC(kRise, t, i)), keyC(kRise, t, i), 0);
    // How the rings lie on it (film_hoop.glsl: laid), followed one by one in the recording (tools/eggfit/arcs2.py): how far they lean to one side; their near half stands up until the camera goes in.
    static const Table kLean = {{41, 0}, {43.8, .05}, {46.5, .18}, {47.4, .20}, {48.3, .08}, {49.2, -.27}, {50.1, -.33}, {51.0, -.36}, {51.9, -.45}, {54.0, 0}};
    static const Table leans = steady(kLean, 42.0, 53.6, [](double s) { return .60 * sstep(42.0, 44.0, s) * (1 - sstep(51.8, 53.6, s)); });
    o = put4(o, keyC(kWaist, t, 0), keyC(leans, t, 0), 1 - sstep(51.6, 53.0, t), 0); // where it is narrowest
    // where all its rings run together, beside the narrow part: right, left (parts of the picture's width from its upper left corner)
    static const Table kMeet = {{39.6, .681, .203, .484, .124}, {40.8, .695, .217, .495, .140}, {42.0, .718, .234, .514, .152}, {43.2, .752, .230, .543, .124}, {43.8, .768, .220, .570, .088}, {44.7, .789, .216, .612, .078}, {45.6, .816, .207, .659, .052}, {46.5, .846, .196, .694, .022},
        {47.4, .872, .180, .735, .0}, {48.3, .900, .190, .785, .003}, {49.2, .930, .203, .845, .014}, {50.1, .966, .205, .876, .006}, {51.0, 1.0, .214, .945, .014}};
    static const Table meets = steady(kMeet, 40.2, 50.9, [](double s) { return .55 * sstep(40.2, 42.0, s) * (1 - sstep(49.6, 50.9, s)); });
    put4(o, keyC(meets, t, 0) - .5, keyC(meets, t, 1) - .28125, keyC(meets, t, 2) - .5, keyC(meets, t, 3) - .28125);
    u->updateDynamicBuffer(tubeU_.get(), 0, sizeof d, d);
}

// The great banks of light of the second drop: when each is at its fullest, how long it takes to come and to go; which way it lies from the point where
// all of them meet (an angle from straight up), half its width, how far out it begins and how far it reaches; the colour of its head and of the rest.
struct Bank { double t, in, out, a, w, r, len, gain, head[3], rest[3]; };
const Bank kBanks[] = {
    {124.4, .3, 1.6, -.51, .050, .46, .30, .9, {.05, .40, 1.}, {.25, .70, .95}}, {124.4, .3, 1.2, -.62, .045, .36, .12, .7, {1.2, .12, .04}, {.5, .10, .10}}, {124.4, .3, 1.6, .42, .040, .47, .30, .9, {1.0, .35, .75}, {.25, .60, 1.1}},
    {124.91, .2, .3, .12, .130, .31, .45, 1.3, {2.2,.52,.9}, {.6,.72,1.6}},
    {124.976, .2, .3, -.76, .188, .33, .44, 1.45, {2.5,.80,.14}, {1.9,.52,.46}},
    {125.02, .2, .3, -.20, .146, .30, .54, 1.4, {1.7,.85,1.6}, {.23,.78,1.5}},
    {125.014, .2, .3, .50, .165, .34, .55, 1.5, {.12,1.36,2.5}, {.97,1.1,1.6}},
    {125.13, .2, .3, .164, .110, .44, .50, 1.2, {2.3, .80, .30}, {1.25, .85, 1.15}}, {125.13, .2, .3, -.30, .150, .30, .60, 1.1, {1.6, .60, 1.2}, {.75, .90, 1.5}}, {125.20, .2, .3, -.725, .100, .41, .45, 1.15, {2.5, .55, .05}, {1.0, .60, .80}},
    {125.20, .2, .3, .04, .110, .42, .50, 1.15, {2.2, .55, .75}, {.90, .85, 1.5}}, {125.27, .2, .3, .354, .100, .30, .60, 1.15, {2.4, .62, .24}, {1.2, .70, .95}}, {125.27, .2, .3, -.85, .200, .36, .50, .95, {.20, .80, 1.4}, {.42, .90, 1.2}},
    {125.5, .6, 2.0, -.88, .180, .42, .50, .95, {.08, .55, 1.}, {.40, .85, 1.1}}, {125.5, .6, 1.6, -1.06, .120, .28, .40, 1.05, {1.8, .28, .08}, {1.2, .50, .60}}, {125.5, .6, 1.8, .52, .180, .30, .40, .55, {.55, .25, .90}, {.50, .38, .95}}, {125.5, .6, 1.8, .02, .055, .33, .45, .8, {.12, .45, 1.1}, {.50, .75, 1.1}},
    {126.2, .2, .3, -1.02, .100, .36, .45, 1., {2.2, .42, .04}, {1.1, .28, .72}}, {126.2, .2, .3, .60, .130, .25, .65, .95, {1.05, .80, 1.25}, {.42, .74, 1.35}},
    {127.0, .9, 2.6, -.24, .090, .37, .50, 1., {1.9, .30, .07}, {1.3, .40, .20}}, {127.0, .9, 2.6, -.46, .110, .28, .50, .9, {1.2, .30, .20}, {.70, .68, 1.05}}, {127.0, .9, 2.0, .50, .090, .55, .40, .6, {.75, .22, .24}, {.60, .28, .34}}, {127.0, .9, 2.4, .28, .070, .42, .40, .6, {.06, .30, 1.}, {.25, .45, 1.}},
    {128.0, .2, .3, -.36, .085, .31, .50, 1.05, {2.5, .50, .06}, {.70, .72, 1.15}}, {128.0, .2, .3, .42, .170, .42, .50, .6, {.55, .34, 1.1}, {.52, .40, 1.15}},
    {130.0, .9, 2.2, -.42, .060, .37, .35, .9, {1.7, .25, .10}, {.70, .30, .36}}, {130.0, .9, 2.4, -.17, .035, .35, .55, .95, {1.0, .22, .55}, {1.1, .60, .55}}, {130.0, .9, 2.0, .58, .110, .40, .45, .85, {1.7, .42, .28}, {.85, .45, .58}},
    {132.5, .9, 2.0, -.24, .070, .32, .35, 1., {1.6, .25, .10}, {.90, .32, .34}}, {132.5, .9, 2.0, .13, .040, .55, .30, .9, {1.6, .45, .22}, {1.2, .50, .40}}, {132.5, .9, 2.0, .62, .110, .50, .40, .9, {.20, .65, 1.2}, {.45, .80, 1.1}}, {132.5, .9, 2.0, -.75, .130, .45, .30, .6, {.10, .40, .95}, {.35, .55, .85}},
    {133.98, .2, .3, -.40, .115, .30, .62, .96, {.35,.65,1.4}, {1.4,.75,.85}}, {134.0, .2, .3, .23, .080, .25, .60, 1.1, {1.9,.32,.85}, {.7,.86,1.6}},
    {135.0, .8, 1.8, -.52, .045, .45, .35, .9, {.06, .45, 1.2}, {.30, .60, 1.}}, {135.0, .8, 1.6, -.10, .030, .35, .16, .9, {.80, .12, .95}, {.25, .20, .80}}, {135.0, .8, 1.8, .62, .170, .33, .60, .75, {.40, .50, 1.2}, {.42, .42, .85}},
    {137.0, .8, 1.5, -.17, .090, .46, .32, 1., {.12, .50, 1.2}, {.45, .92, 1.15}}, {137.0, .8, 1.5, .13, .040, .60, .30, .95, {1.7, .45, .16}, {1.4, .55, .35}}, {137.0, .8, 1.5, .60, .070, .50, .36, .95, {.65, .18, 1.3}, {.48, .28, .90}}, {137.0, .8, 1.5, -.78, .130, .35, .34, .95, {1.5, .28, .60}, {1.6, .46, .18}},
    {139.3, .3, 1.5, -.36, .150, .42, .50, 1.05, {1.9, .38, .07}, {1.7, .46, .16}}, {139.3, .3, 1.5, -.70, .090, .48, .40, .95, {.30, .45, 1.3}, {.28, .78, 1.2}}, {139.3, .3, 1.5, -.70, .070, .42, .10, .9, {1.0, .15, 1.2}, {.60, .30, 1.2}}, {139.3, .3, 1.5, .08, .070, .38, .50, .95, {1.6, .32, .22}, {1.3, .46, .38}}, {139.3, .3, 1.5, .75, .200, .40, .50, .8, {.45, .40, 1.2}, {.58, .56, 1.1}},
    {141.0, .7, 1.3, -.57, .085, .32, .45, 1., {1.5, .38, 1.}, {.62, .80, 1.15}}, {141.0, .7, 1.3, -.20, .110, .42, .40, .7, {1.2, .13, .08}, {.60, .11, .14}}, {141.0, .7, 1.3, .10, .040, .33, .30, .95, {1.7, .22, .10}, {.40, .58, 1.1}}, {141.0, .7, 1.3, .80, .120, .45, .36, .95, {1.3, .48, .62}, {1.3, .56, .46}},
    {142.99, .2, .3, -.26, .095, .34, .42, .95, {2.,.31,.11}, {1.3,.48,.6}}, {143.0, .2, .3, .19, .16, .37, .55, 1.16, {1.7,.67,.72}, {1.5,.82,.81}},
    {143.2, .9, 1.7, .06, .240, .30, .70, .62, {.70, .45, 1.2}, {1.7, .72, .80}}, {143.2, .9, 1.7, -.62, .080, .34, .30, .95, {1.8, .28, .08}, {.90, .30, .28}}, {143.2, .9, 1.7, .62, .110, .38, .40, .6, {.70, .30, .85}, {.55, .28, .62}},
    {145.5, .9, 2.0, -.10, .270, .24, .80, 1.02, {1.5, .32, .34}, {1.3, .42, .33}}, {145.5, .9, 1.7, -.56, .100, .48, .28, 1.05, {2.0, .32, .01}, {1.5, .36, .16}}, {145.5, .9, 1.7, .56, .120, .48, .42, .95, {1.3, .08, .50}, {1.15, .17, .50}},
    {148.9, .9, 1.2, -.02, .210, .28, .70, .9, {1.4, .22, .24}, {1.2, .36, .28}}, {149.0, .9, 1.6, .62, .150, .40, .60, .95, {1.6, .27, .07}, {1.3, .31, .17}}, {149.0, .9, 1.2, -.55, .040, .42, .45, .8, {1.3, .03, .02}, {.70, .04, .05}},
    {150.4, .5, 1.3, -.20, .080, .30, .40, .95, {1.5, .04, .12}, {1.0, .17, .15}}, {150.4, .5, 1.3, .07, .070, .34, .40, .85, {1.6, .08, .04}, {.90, .17, .13}}, {150.4, .5, 1.3, .86, .130, .42, .60, .95, {1.7, .20, .04}, {1.3, .27, .17}},
    {152.0, .8, 1.1, -.35, .150, .36, .60, .95, {1.2, .05, .11}, {1.25, .28, .33}}, {152.0, .8, 1.1, .15, .130, .30, .60, .95, {1.3, .25, .27}, {1.2, .36, .36}}, {152.0, .8, 1.1, .76, .190, .40, .50, .5, {1.1, .13, .22}, {1.0, .26, .30}},
    {152.42, .2, .3, -.105, .085, .25, .70, 1.15, {2.0, .80, .58}, {1.6, .62, .52}}, {152.42, .2, .3, .040, .065, .24, .70, 1.1, {2.1, .42, .26}, {1.6, .42, .38}}, {152.42, .2, .3, -.30, .050, .27, .60, .9, {1.7, .35, .30}, {1.3, .35, .32}}, {152.42, .2, .3, .36, .080, .30, .60, .85, {1.6, .52, .40}, {1.3, .46, .42}},
    {153.10, .2, .3, -.50, .045, .33, .42, .95, {2.3,.08,.01}, {1.3,.30,.45}}, {153.10, .2, .3, .70, .052, .31, .4, .91, {1.5,.16,.23}, {1.4,.35,.52}},
    {153.2, .5, 1.0, -.03, .225, .25, .26, 1., {1.9, .50, .42}, {1.6, .52, .52}}, {153.3, .5, 1.0, -.22, .200, .33, .30, 1., {1.9, .42, .16}, {1.5, .50, .42}}, {153.3, .5, 1.0, .72, .260, .36, .30, 1., {1.8, .30, .16}, {1.4, .40, .36}}, {152.98, .5, 1.0, -.42, .150, .30, .30, 1., {1.6, .60, .62}, {1.6, .72, .70}}, {153.2, .5, 1.0, .03, .090, .28, .60, .95, {1.5, .26, .20}, {1.3, .75, .72}}};

// The second drop: single bursts on the song's accents, then the whole sky full of curtains, red from 2:22 on, dying down from 2:33.
void Film::aurora(QRhiResourceUpdateBatch* u, double t, double k, double W, double H, const double* ball)
{
    auroraOn_ = t > 110.3 && t < 160;
    if (!auroraOn_) return;
    // The accents: bundles of light that shoot out within a third of a second. When, how long, where the head is in the picture, which way it lies
    // (degrees from upright), half its width (as an angle), strength, colours of head and tail (see hue()), how much glowing cloud goes with it, how fast it flies.
    static const double comets[][11] = {
        {110.32, .42, .565, .30, 2, .16, 1.0, .68, .90, .9, .4}, {110.32, .42, .610, .30, 30, .13, 1.4, .80, .72, 1.4, .4}, {111.24, .36, .44, .30, -12, .27, 1.4, .80, .72, 1.6, .8}, {111.24, .38, .545, .36, 1, .10, 1.2, .68, .90, .4, .35},
        {111.29, .30, .57, .40, 6, .06, .9, .10, .50, 0, .3}, {111.26, .32, .785, .19, 30, .03, 1.1, .68, .90, .15, .3}, {112.10, .33, .64, .26, 14, .10, 1.3, .78, .90, .7, .5}, {112.10, .22, .795, .20, 30, .08, 1.1, .80, .50, 1.0, .5},
        {112.10, .22, .615, .36, 14, .03, 1.0, .68, .50, 0, .3}, {112.51, .08, .41, .14, -5, .02, .7, .68, .70, 0, .3}, {113.04, .33, .645, .345, 25, .035, 1.1, .68, .90, .35, .45}, {113.92, .36, .44, .30, -12, .27, 1.4, .80, .72, 1.6, .8},
        {113.92, .38, .545, .36, 1, .10, 1.2, .68, .90, .4, .35}, {113.97, .30, .57, .40, 6, .06, .9, .10, .50, 0, .3}, {113.92, .32, .785, .19, 30, .03, 1.1, .68, .90, .15, .3}, {114.83, .21, .675, .29, 28, .045, 1.2, .68, .90, .4, .6},
        {115.723, .36, .36, .29, -42, .10, 1.4, .80, .72, 1.5, .45}, {115.756, .30, .385, .26, -25, .10, .8, .68, .72, 1.0, .5}, {116.57, .24, .59, .36, 10, .09, 1.2, .70, .72, .5, .25}, {116.74, .30, .60, .37, 20, .17, 1.4, .80, .90, 1.5, .35},
        {116.76, .16, .455, .45, -12, .10, 1.0, .68, .90, .4, .2}, {116.76, .12, .37, .39, -48, .05, .9, .70, .45, .5, 1.0}, {116.83, .13, .47, .25, -6, .17, 1.1, .80, .80, 1.6, .8}, {116.88, .17, .35, .36, -40, .06, 1.1, .68, .50, .5, .7},
        {116.96, .20, .70, .17, 25, .13, 1.0, .80, .90, 1.3, .3}, {117.02, .22, .55, .37, 1, .06, 1.4, .80, .72, 1.1, .75}, {117.14, .26, .60, .37, 22, .06, 1.0, .78, .50, .2, .75}, {117.44, .30, .50, .30, -7, .28, 1.4, .80, .72, 1.6, .75},
        {117.44, .38, .42, .40, -26, .045, 1.1, .68, .90, .15, .4}, {117.45, .30, .205, .19, -45, .02, 1.0, .70, .90, 0, .3}, {118.37, .34, .355, .345, -40, .030, 1.25, .68, .90, .35, .55}, {119.23, .30, .35, .30, -38, .10, 1.4, .78, .90, 1.0, .5},
        {119.23, .26, .385, .35, -30, .02, 1.0, .68, .50, 0, .3}, {119.23, .14, .17, .16, -50, .10, 1.1, .80, .50, 1.0, .3}, {120.998, .30, .50, .30, -7, .28, 1.5, .80, .72, 1.6, .75}, {120.998, .38, .42, .40, -26, .045, 1.1, .68, .90, .15, .4},
        {121.002, .30, .205, .19, -45, .02, 1.0, .70, .90, 0, .3}, {121.82, .24, .35, .32, -42, .04, 1.3, .68, .90, .35, .7}, {122.23, .13, .41, .45, -45, .015, .55, .70, .70, 0, .8}, {122.76, .50, .43, .38, -38, .15, 1.5, .80, .72, 1.05, .3},
        {122.90, .16, .53, .48, -12, .10, 1.2, .70, .90, .4, .25}, {122.95, .15, .49, .32, -14, .20, 1.1, .80, .80, 1.6, .5}, {122.96, .13, .70, .34, 40, .10, 1.0, .68, .45, .9, .5}, {123.02, .16, .62, .36, 22, .08, .9, .05, .30, .5, .5},
        {123.16, .34, .475, .42, -26, .06, 1.4, .80, .78, .7, .35}, {123.32, .10, .53, .36, -4, .04, .8, .05, .50, .2, .5}, {123.50, .10, .54, .40, 14, .16, .8, .10, .50, 0, .5}, {123.57, .09, .385, .46, -42, .02, .9, .05, .50, 0, .6},
        {123.63, .09, .28, .37, -66, .05, 1.2, .68, .90, .2, .8}, {123.70, .10, .455, .39, -32, .05, 1.1, .68, .90, .25, .6}, {123.77, .10, .385, .25, -36, .05, 1.1, .10, .50, .3, .8}, {123.83, .11, .453, .40, -18, .03, .9, .05, .50, 0, .6},
        {123.90, .11, .32, .46, -68, .09, 1.2, .05, .50, .4, .6}, {124.02, .11, .47, .47, -4, .05, .8, .05, .90, 0, .5}, {124.10, .11, .45, .35, -27, .05, 1.2, .90, .90, .6, .7}, {124.17, .11, .355, .43, -62, .04, 1.2, .80, .68, .3, .7},
        {153.21, 0.18, 0.465, 0.365, -5, 0.13, 1.3, 0.40, 0.10, 1.3, .8}, {153.33, 0.18, 0.352, 0.395, -50, 0.09, 1.2, 0.30, 0.10, 0.9, .8}, {153.61, 0.20, 0.506, 0.413, 15, 0.12, 1.2, 0.90, 0.90, 1, .8},
        {153.81, 0.20, 0.567, 0.335, 3, 0.05, 1.3, 0.90, 0.90, 0.8, .8}, {153.91, 0.20, 0.520, 0.455, 0, 0.3, 1, 0.80, 0.90, 0.3, .8}, {154.11, 0.20, 0.589, 0.427, 22, 0.08, 1.2, 0.80, 0.10, 0.8, .8},
        {154.11, 0.20, 0.453, 0.330, -25, 0.05, 1.2, 0.40, 0.10, 0.3, .8}, {154.21, 0.16, 0.759, 0.387, 48, 0.06, 1.3, 0.30, 0.10, 0.9, .8}, {154.41, 0.24, 0.339, 0.406, -62, 0.16, 1.2, 0.30, 0.10, 1.1, .8},
        {154.41, 0.24, 0.451, 0.436, -22, 0.08, 1.2, 0.40, 0.10, 0.3, .8}, {154.41, 0.22, 0.584, 0.460, 57, 0.13, 1.3, 0.40, 0.10, 1, .8}, {154.51, 0.20, 0.598, 0.354, 8, 0.06, 1.3, 0.40, 0.30, 0.5, .8},
        {154.63, 0.20, 0.636, 0.374, 45, 0.11, 1.1, 0.30, 0.10, 0.6, .8}, {154.63, 0.20, 0.322, 0.399, -70, 0.07, 1.2, 0.30, 0.10, 0.8, .8}, {154.81, 0.16, 0.485, 0.435, -5, 0.04, 1.3, 0.40, 0.30, 0.2, .8},
        {154.91, 0.14, 0.472, 0.205, -5, 0.06, 1.3, 0.60, 0.30, 1.2, .8}, {155.01, 0.22, 0.445, 0.464, -12, 0.17, 1.1, 0.30, 0.10, 0.5, .8}, {155.11, 0.20, 0.381, 0.378, -38, 0.1, 1.3, 0.40, 0.10, 0.9, .8},
        {155.13, 0.16, 0.450, 0.234, -10, 0.07, 1.2, 0.40, 0.10, 1, .8}, {155.21, 0.18, 0.667, 0.458, 60, 0.06, 1.2, 0.40, 0.30, 0.7, .8}, {155.33, 0.18, 0.683, 0.379, 58, 0.1, 1, 0.30, 0.10, 0.7, .8},
        {155.51, 0.34, 0.518, 0.385, 2, 0.03, 1.3, 0.40, 0.10, 0.1, .8}, {155.71, 0.20, 0.414, 0.333, -15, 0.06, 1.3, 0.40, 0.30, 0.7, .8}, {155.73, 0.16, 0.797, 0.189, 45, 0.04, 1.1, 0.60, 0.90, 0.4, .8},
        {155.91, 0.20, 0.551, 0.422, 20, 0.035, 1.2, 0.40, 0.10, 0.15, .8}, {156.01, 0.20, 0.470, 0.333, -15, 0.06, 1.2, 0.30, 0.10, 0.5, .8}, {156.03, 0.20, 0.608, 0.375, 35, 0.05, 1.2, 0.60, 0.90, 0.4, .8},
        {156.11, 0.20, 0.601, 0.320, 25, 0.05, 1.1, 0.80, 0.90, 0.3, .8}, {156.21, 0.16, 0.585, 0.275, 5, 0.05, 1.2, 0.60, 0.30, 0.8, .8}, {156.41, 0.20, 0.738, 0.365, 50, 0.04, 1, 0.30, 0.10, 0.2, .8},
        {156.51, 0.16, 0.253, 0.364, -75, 0.06, 1.1, 0.60, 0.30, 0.7, .8}};
    static const Table on = {{124.12, 0}, {124.2, .05}, {124.46, .13}, {124.53, .35}, {124.57, 1.5}, {125.4, 1.1}, {126.5, .85}, {138.0, .95}, {138.12, .30}, {138.14, 0}, {138.96, 0}, {138.99, 1.8}, {140, 1.25}, {141.5, 1.25}, {142.3, 1.85}, {144.5, 1.5}, {147, .85}, {152.3, .85}, {152.85, 0.40}, {153.2, 0.20}, {153.6, 0.08}, {154.2, 0.03}, {156, 0}};
    static const Table many = {{124, 0.45}, {124.5, 0.70}, {126.2, 0.52}, {128, 0.34}, {134, 0.38}, {136.5, 0.55}, {138, 0.80}, {143, 0.62}, {145, 0.74}, {149.8, 0.76}, {150.6, 0.98}, {152.0, 0.92}, {152.6, 0.50}, {153.2, 0.30}, {156, 0.2}};
    const double x0 = 0.505, y0 = 0.680, since = std::fmod(t + 0.02 - kPulse0, kBeat2 / 4), big = std::fmod(t + 0.02 - kPulse0, kBeat2);
    const double haze = sstep(124.42, 124.62, t) * (1 - 0.8 * sstep(152.9, 155.8, t)) * (1 + 1.3 * sstep(152.95, 153.12, t) * sstep(153.38, 153.24, t)) * (1 + (t >= 138.97 ? 1.3 * sstep(138.96, 139.02, t) * std::exp(-(t - 138.97) * 5) : 0));
    float d[69 * 4] = {}, *o = put4(d, k, W, H, t);
    o = put4(o, x0, y0, key(on, t) * tune_[10], key(k_aurRed, t));
    o = put4(o, since, 0.35 + 0.35 * std::exp(-big * 3), haze * tune_[11], key(many, t) * tune_[12]);
    o = put4(o, ball[0], ball[1], ball[2], ball[3]);
    float* sky = o;
    o += 4;
    int n = 0;
    double flash = 0;
    int number = 0;
    for (const auto& c : comets) {
        const double age = t - c[0] - (c[0] < 124.1 ? 0.0 : 0.02), life = c[1], f = age / life;
        ++number;
        if (age < 0 || f > (t < 150 ? 1 : 2.1) || n == 14 || (c[0] > 150 && c[0] < 155.25)) continue;
        const double cloud = sstep(0.015, 0.09, age) * (1 - sstep(0.60 * life, 0.95 * life, age));
        const double th = c[4] * 3.14159265 / 180, go = c[10] * age;
        o = put4(o, c[2] + std::sin(th) * go, c[3] - std::cos(th) * go, th, c[5] * (1 + 0.8 * age));
        o = put4(o, c[6] * tune_[13], number + c[7], age, std::floor(life * (t < 150 ? 100 : 210)) * 4 + c[9] * tune_[13]); // (the shader takes it through its short life itself: flare)
        flash = std::max(flash, c[9] * cloud);
        ++n;
    }
    o = d + 33 * 4;
    // The great banks fly past like everything else there: 1 / r falls by the same amount every second. in, out are not used any more.
    int banks = 0;
    const auto fly = [&](double a, double w, double r, double len, double gain, const double* head, const double* rest, double seed, double age, double v) {
        // (film_aurora.frag lays the sky flatter towards the sides: the same bend here, so that the bank is where it was measured)
        const double px = r * std::sin(a), py = r * std::cos(a) + 0.255 * sstep(0.11, 0.59, std::abs(px)), far_ = std::hypot(px, py), i0 = 1 / far_, i1 = i0 - v * age;
        const double lit = gain * sstep(6.2, 4.6, i1) * sstep(0.75, 1.35, i1);
        if (lit < 0.004 || banks == 12) return;
        o = put4(o, std::atan2(px, py), w, i1, i0 - 1 / (far_ + len));
        o = put4(o, head[0], head[1], head[2], lit * tune_[10]);
        o = put4(o, rest[0], rest[1], rest[2], seed);
        ++banks;
    };
    const int rows = int(sizeof kBanks / sizeof *kBanks);
    double near_ = 9;
    for (const Bank& b : kBanks) {
        near_ = std::min(near_, std::abs(t - b.t));
        if (std::abs(t - b.t) < 0.6) fly(b.a, b.w, b.r, b.len, b.gain, b.head, b.rest, (b.gain > 1 ? -1 : 1) * (60 + b.a * 17 + b.t * 1.31), t - b.t, 17); // (a strength above 1: a whole sheet, not strands)
    }
    // and between them others come all the time, in the colours of their moment
    static const Table dense = {{124.0, 0}, {124.1, .45}, {124.4, .5}, {124.5, .85}, {137.95, .85}, {138.0, 0}, {138.6, 0}, {138.7, 1}, {152.6, 1}, {153.25, .38}, {154.35, 0}};
    const double step = 0.062;
    const auto rnd = [](double x) { const double y = std::sin(x * 127.1 + 11.7) * 43758.5453; return y - std::floor(y); };
    for (int i = int((t - 0.45) / step); i <= int(t / step); ++i) {
        const double at = i * step, age = t - at;
        if (age < 0 || rnd(i + 0.1) > key(dense, at)) continue;
        int first = 0, last = rows - 1;
        while (first < rows - 1 && kBanks[first].t < at - 1.6) ++first;
        while (last > first && kBanks[last].t > at + 1.6) --last;
        const Bank& b = kBanks[std::clamp(first + int(rnd(i + 0.37) * (last - first + 1)), 0, rows - 1)];
        const double x = 2 * rnd(i + 0.71) - 1, a = x * (0.55 + 0.55 * std::abs(x)), w = 0.030 + 0.11 * std::pow(rnd(i + 0.53), 1.6);
        static const double cold[4][3] = {{.20, .55, 1.30}, {.45, .62, 1.15}, {.62, .45, 1.10}, {.60, .78, 1.05}};
        const double* c0 = cold[int(rnd(i + 0.77) * 3.99)];
        const bool plain = at < 138 && b.head[0] > 1.2 && rnd(i + 0.83) < 0.93; // (early on only a few of them are orange)
        fly(a, w, 0.17, 0.10 + 0.12 * rnd(i + 0.17), (0.55 + 0.45 * rnd(i + 0.29)) * (1 - 0.7 * std::exp(-near_ * near_ / 0.012)), plain ? c0 : b.head, plain ? cold[3] : b.rest, 7 + (i % 997) * 1.37, age, 13 + 12 * rnd(i + 0.91));
    }
    put4(sky, tune_[15], n, flash, banks);
    u->updateDynamicBuffer(auroraU_.get(), 0, sizeof d, d);
}

void Film::draw(QRhiCommandBuffer* cb)
{
    if (!drawn_) return;
    cb->setGraphicsPipeline(finalP_.get());
    cb->setShaderResources(finalSrb_.get());
    cb->setViewport(QRhiViewport(0, 0, float(out_.width()), float(out_.height())));
    cb->draw(3);
}
