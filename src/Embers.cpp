#include "Embers.h"
#include "Probe.h"
#include <QFile>
#include <QFloat16>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <random>

namespace {
constexpr int kEddy = 64;                                  // of the air's eddies: so many places along each side of a cube that repeats
constexpr int kWay = 420 * 3 * 25 * 4;                     // em.glsl: TM, sides, TS, TV
constexpr quint32 kGrains = 2560 * 1024, kStars = 420 * 1024;
QShader shader(const char* name)
{
    QFile f(QStringLiteral(":/shaders/%1.qsb").arg(QLatin1String(name)));
    return f.open(QIODevice::ReadOnly) ? QShader::fromSerialized(f.readAll()) : QShader();
}
// A field without sources that repeats: waves of every size, each across its own direction. The larger, the stronger.
std::vector<unsigned> eddies()
{
    std::mt19937 rng(11);
    std::uniform_real_distribution<float> uni(-1.f, 1.f);
    struct Wave { int k[3]; float a[3], phase; };
    std::vector<Wave> all;
    while (all.size() < 90) {
        const float top = all.size() < 34 ? 2.6f : all.size() < 62 ? 4.6f : 8.0f;
        Wave w{};
        for (int& k : w.k) k = int(std::lround(uni(rng) * top));
        const float l = std::sqrt(float(w.k[0] * w.k[0] + w.k[1] * w.k[1] + w.k[2] * w.k[2]));
        if (l < 1 || l > top) continue;
        const float b[3] = {uni(rng), uni(rng), uni(rng)};
        const float c[3] = {b[1] * w.k[2] - b[2] * w.k[1], b[2] * w.k[0] - b[0] * w.k[2], b[0] * w.k[1] - b[1] * w.k[0]};
        const float n = std::sqrt(c[0] * c[0] + c[1] * c[1] + c[2] * c[2]);
        if (n < .1f) continue;
        for (int i = 0; i < 3; ++i) w.a[i] = c[i] / n * std::pow(l, -0.95f);
        w.phase = uni(rng) * 3.14159265f;
        all.push_back(w);
    }
    std::vector<float> v(size_t(kEddy) * kEddy * kEddy * 4, 0.f);
    double power = 0;
    const float step = 6.28318531f / kEddy;
    for (const Wave& w : all) for (int z = 0; z < kEddy; ++z) for (int y = 0; y < kEddy; ++y) {
        const float start = w.phase + step * float(w.k[2] * z + w.k[1] * y), turn = step * float(w.k[0]), c1 = std::cos(turn), s1 = std::sin(turn);
        float c = std::cos(start), s = std::sin(start);
        float* o = &v[(size_t(z) * kEddy + size_t(y)) * kEddy * 4];
        for (int x = 0; x < kEddy; ++x, o += 4) { o[0] += w.a[0] * s; o[1] += w.a[1] * s; o[2] += w.a[2] * s; const float c2 = c * c1 - s * s1; s = s * c1 + c * s1; c = c2; }
    }
    for (float x : v) power += double(x) * x;
    const float k = float(1 / std::sqrt(power / (double(v.size()) * 3 / 4)));
    std::vector<unsigned> o(v.size() / 4); // ten bits for each direction, -4 .. 4 (em_grain.glsl, eddyAt)
    for (size_t i = 0; i < o.size(); ++i) for (int c = 0; c < 3; ++c) o[i] |= unsigned(std::clamp(std::lround(double(v[i * 4 + size_t(c)] * k) / 8 * 1023 + 511), 0l, 1023l)) << (c * 10);
    return o;
}
}

void Embers::load()
{
    if (!asked_) eddies_ = std::async(std::launch::async, eddies);
    asked_ = true;
}

std::array<float, Embers::Many> Embers::at(double t) const
{
    std::array<float, Many> o{1, 1, .6f, .12f, .08f, .10f, .07f, .7f, 2.2f, .25f, .05f, 0, 1.1f, 4.2f, .00062f, 1, .6f, .2f, .5f, .3f, .3f, .004f, 0, .5f};
    if (rows.empty()) return o;
    size_t i = 0;
    while (i + 1 < rows.size() && rows[i + 1].t <= t) ++i;
    const size_t j = std::min(i + 1, rows.size() - 1);
    const double w = j > i ? std::clamp((t - rows[i].t) / (rows[j].t - rows[i].t), 0.0, 1.0) : 0, f = w * w * (3 - 2 * w);
    for (size_t k = 0; k < Many; ++k) o[k] = float(rows[i].v[k] + (rows[j].v[k] - rows[i].v[k]) * f);
    return o;
}

bool Embers::init(QRhi* rhi, QRhiBuffer* phoenix, QRhiTexture* pose, QRhiSampler* near)
{
    rhi_ = rhi; phoenix_ = phoenix; pose_ = pose; near_ = near;
    if (!rhi->isFeatureSupported(QRhi::Compute)) { error = QStringLiteral("the graphics card has no compute shaders"); return false; }
    u_.reset(rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, 128));
    way_.reset(rhi->newBuffer(QRhiBuffer::Static, QRhiBuffer::StorageBuffer, kWay * 16));
    eddy_.reset(rhi->newTexture(QRhiTexture::RGB10A2, kEddy, kEddy, kEddy, 1, QRhiTexture::ThreeDimensional));
    round_.reset(rhi->newSampler(QRhiSampler::Linear, QRhiSampler::Linear, QRhiSampler::None, QRhiSampler::Repeat, QRhiSampler::Repeat, QRhiSampler::Repeat));
    linear_.reset(rhi->newSampler(QRhiSampler::Linear, QRhiSampler::Linear, QRhiSampler::Linear, QRhiSampler::ClampToEdge, QRhiSampler::ClampToEdge));
    if (!u_->create() || !way_->create() || !eddy_->create() || !round_->create() || !linear_->create()) { error = QStringLiteral("no room for the embers"); return false; }
    return true;
}

bool Embers::resize(const QSize& inner, QRhiTexture* deep)
{
    using B = QRhiShaderResourceBinding;
    inner_ = inner; ready_ = false; airP_.reset(); airFlat_.reset();
    pic_ = inner.height() > 1440 ? QSize(inner.width() * 1440 / inner.height(), 1440) : inner;
    sum_.reset(rhi_->newBuffer(QRhiBuffer::Static, QRhiBuffer::StorageBuffer, quint32(pic_.width() * pic_.height()) * 12));
    picture_.reset(rhi_->newTexture(QRhiTexture::RGBA16F, pic_, 1, QRhiTexture::UsedWithLoadStore | QRhiTexture::MipMapped | QRhiTexture::UsedWithGenerateMips));
    night_.reset(rhi_->newTexture(QRhiTexture::RGBA16F, pic_, 1, QRhiTexture::UsedWithLoadStore));
    if (!sum_->create() || !picture_->create() || !night_->create()) { error = QStringLiteral("no room for the embers' picture"); return false; }
    auto make = [&](Own<QRhiShaderResourceBindings>& s, Own<QRhiComputePipeline>& p, const char* name, std::initializer_list<B> b) {
        s.reset(rhi_->newShaderResourceBindings());
        s->setBindings(b);
        p.reset(rhi_->newComputePipeline());
        p->setShaderStage({QRhiShaderStage::Compute, shader(name)});
        p->setShaderResourceBindings(s.get());
        if (s->create() && p->create()) return true;
        error = QStringLiteral("the shader %1 failed").arg(QLatin1String(name));
        return false;
    };
    const auto c = B::ComputeStage;
    const B u = B::uniformBuffer(0, c, phoenix_), pose = B::sampledTexture(1, c, pose_, near_), own = B::uniformBuffer(2, c, u_.get());
    if (!make(waySrb_, wayC_, "em_trail.comp", {u, pose, own, B::bufferLoadStore(3, c, way_.get())})) return false;
    if (!make(moveSrb_, moveC_, "em_move.comp", {u, pose, own, B::bufferLoad(3, c, way_.get()), B::bufferLoadStore(4, c, sum_.get()), B::sampledTexture(5, c, eddy_.get(), round_.get()), B::sampledTexture(6, c, deep, near_)})) return false;
    if (!make(sumSrb_, sumC_, "em_sum.comp", {u, pose, own, B::bufferLoadStore(4, c, sum_.get()), B::imageStore(5, c, picture_.get(), 0)})) return false;
    if (!make(starSrb_, starC_, "em_star.comp", {u, pose, own, B::bufferLoadStore(4, c, sum_.get())})) return false;
    if (!make(nightSrb_, nightC_, "em_night.comp", {u, pose, own, B::bufferLoadStore(4, c, sum_.get()), B::imageStore(5, c, night_.get(), 0)})) return false;
    airSrb_.reset(rhi_->newShaderResourceBindings());
    airSrb_->setBindings({B::sampledTexture(0, B::FragmentStage, picture_.get(), linear_.get()), B::uniformBuffer(2, B::FragmentStage, u_.get())});
    return airSrb_->create();
}

bool Embers::prepare(QRhiRenderPassDescriptor* pass, int samples, QRhiRenderPassDescriptor* flat)
{
    if (airP_) return true;
    auto one = [&](Own<QRhiGraphicsPipeline>& p, QRhiRenderPassDescriptor* to, int n) {
    p.reset(rhi_->newGraphicsPipeline());
    p->setShaderStages({{QRhiShaderStage::Vertex, shader("full.vert")}, {QRhiShaderStage::Fragment, shader("em_air.frag")}});
    QRhiGraphicsPipeline::TargetBlend lay;
    lay.enable = true;
    lay.srcColor = lay.srcAlpha = QRhiGraphicsPipeline::One; lay.dstColor = lay.dstAlpha = QRhiGraphicsPipeline::OneMinusSrcAlpha;
    p->setTargetBlends({lay});
    p->setSampleCount(n);
    p->setShaderResourceBindings(airSrb_.get());
    p->setRenderPassDescriptor(to);
    if (!p->create()) { error = QStringLiteral("the shader em_air failed"); p.reset(); return false; }
    return true;
    };
    return one(airP_, pass, samples) && (!flat || one(airFlat_, flat, 1));
}

void Embers::run(QRhiCommandBuffer* cb, QRhiResourceUpdateBatch*& u, double t, bool fire)
{
    ready_ = false;
    if (!sum_ || !wayC_) return;
    if (eddies_.valid() && !waits && eddies_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) fire = false;
    if (!u) u = rhi_->nextResourceUpdateBatch();
    if (fire && eddies_.valid()) {
        const auto e = eddies_.get();
        std::vector<QRhiTextureUploadEntry> slices;
        const quint32 one = kEddy * kEddy * 4;
        for (int z = 0; z < kEddy; ++z) { QRhiTextureSubresourceUploadDescription d(reinterpret_cast<const char*>(e.data()) + size_t(z) * one, one); d.setDataStride(kEddy * 4); slices.push_back({z, 0, d}); }
        QRhiTextureUploadDescription d; d.setEntries(slices.begin(), slices.end());
        u->uploadTexture(eddy_.get(), d);
    }
    auto v = at(t);
    // While it flies far off the fire is silk: fine, close and bright, with few grains one sees by themselves (laid beside the recording at the same size, 2026-12-28:
    // ours was coarse, thin and dull there). Close by it stays as it was.
    auto up = [&](double a, double b) { const double x = std::clamp((t - a) / (b - a), 0.0, 1.0); return x * x * (3 - 2 * x); };
    const double silk = std::clamp(up(12, 15) * (1 - up(37, 38.6)) + up(65, 66.5) * (1 - up(112, 113.2)) + up(134.5, 137) * (1 - up(229, 230.4)) + up(235, 237), 0.0, 1.0);
    v[Amount] *= float(1 + 0.65 * silk); v[Haze] *= float(1 + 0.45 * silk);
    static const QByteArray trial = qgetenv("ATOM_SHARE"); if (!trial.isEmpty()) share = trial.toFloat();
    static const double sparks = qEnvironmentVariableIsSet("ATOM_SPARKS") ? qgetenv("ATOM_SPARKS").toDouble() : .10; // of so many grains one sees each by itself, the others are the haze between them
    const quint32 many = quint32(double(kGrains) * std::clamp(share, 0.05f, 1.f)) / 256 * 256;
    // One grain's light: all of them together shine as much, however many there are and however large each is drawn.
    const double light = v[Amount] * 0.21 / (double(many) * 3.14159 * v[Grain] * v[Grain]) * 1.0;
    const float d[32] = {
        float(pic_.width()), float(pic_.height()), float(many), float(light),
        float((std::floor(t * 60) + 1) / 60), v[Amount], float(std::min(.5, sparks * (1 - .62 * silk) * std::pow(v[Amount] / 3, .7) / (double(many) / kGrains))), float(double(pic_.height()) / inner_.height()),
        v[Faces], v[Tips], v[Tail], v[Loose], v[Broad], v[Fine], 1 / std::max(.05f, v[Size]), v[Drag],
        v[Take], v[Throw], v[Rise], 0, v[Short], v[Long], v[Grain], v[Uneven],
        v[Heat], v[Veil], v[From], v[Flicker], v[Wild], v[Blur], v[Swirl], v[Haze]};
    u->updateDynamicBuffer(u_.get(), 0, sizeof d, d);
    cb->beginComputePass(u);
    u = nullptr;
    const int wide = (pic_.width() + 15) / 16, high = (pic_.height() + 15) / 16;
    cb->setComputePipeline(starC_.get()); cb->setShaderResources(starSrb_.get()); cb->dispatch(int(kStars / 256), 1, 1);
    cb->setComputePipeline(nightC_.get()); cb->setShaderResources(nightSrb_.get()); cb->dispatch(wide, high, 1);
    if (!fire) { cb->endComputePass(); return; }
    auto step = [&](const char* n) { if (Probe::on()) { cb->endComputePass(); Probe::at(rhi_, cb, n); cb->beginComputePass(); } };
    step("stars");
    cb->setComputePipeline(wayC_.get()); cb->setShaderResources(waySrb_.get()); cb->dispatch((kWay + 127) / 128, 1, 1); step("way");
    cb->setComputePipeline(moveC_.get()); cb->setShaderResources(moveSrb_.get()); cb->dispatch(int(many / 256), 1, 1); step("grains");
    cb->setComputePipeline(sumC_.get()); cb->setShaderResources(sumSrb_.get()); cb->dispatch(wide, high, 1);
    u = rhi_->nextResourceUpdateBatch();
    u->generateMips(picture_.get()); // the haze between the grains
    cb->endComputePass();
    ready_ = true;
}

void Embers::draw(QRhiCommandBuffer* cb, bool flat)
{
    QRhiGraphicsPipeline* p = flat ? airFlat_.get() : airP_.get();
    if (!ready_ || !p) return;
    cb->setGraphicsPipeline(p);
    cb->setShaderResources(airSrb_.get());
    cb->draw(3);
}
