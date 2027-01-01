#include "GoBack.h"
#include <QFile>
#include <QFloat16>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <random>

namespace {
constexpr int kAround = 960, kRings = 520; // of the cloth (gb_cloth.vert)
constexpr int kWeb = 96, kAir = 48;
constexpr quint32 kGrains = 3072 * 1024;
constexpr double kPi = 3.14159265358979;
QShader shader(const char* name)
{
    QFile f(QStringLiteral(":/shaders/%1.qsb").arg(QLatin1String(name)));
    return f.open(QIODevice::ReadOnly) ? QShader::fromSerialized(f.readAll()) : QShader();
}
unsigned short half(float v) { const qfloat16 h(v); unsigned short b; std::memcpy(&b, &h, 2); return b; }

struct Wave { int k[3]; float a, phase; };
std::vector<Wave> wavesUpTo(int n, float least, float top, float fall, unsigned seed)
{
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> uni(-1.f, 1.f);
    std::vector<Wave> all;
    while (int(all.size()) < n) {
        Wave w{};
        for (int& k : w.k) k = int(std::lround(uni(rng) * top));
        const float l = std::sqrt(float(w.k[0] * w.k[0] + w.k[1] * w.k[1] + w.k[2] * w.k[2]));
        if (l < least || l > top) continue;
        w.a = std::pow(l, fall) * (.6f + .4f * std::abs(uni(rng)));
        w.phase = uni(rng) * float(kPi);
        all.push_back(w);
    }
    return all;
}
// Where matter gathers when everything drifts down the slope of a random field for a while: sheets, threads and knots. xyz: how far each place
// drifts, w: how thick it gets there (0 .. 1). It repeats.
std::vector<unsigned short> web()
{
    const auto all = wavesUpTo(210, 1.f, 8.5f, -1.75f, 5);
    std::vector<float> v(size_t(kWeb) * kWeb * kWeb * 4, 0.f);
    const float step = float(2 * kPi / kWeb);
    for (const Wave& w : all) for (int z = 0; z < kWeb; ++z) for (int y = 0; y < kWeb; ++y) {
        const float l = std::sqrt(float(w.k[0] * w.k[0] + w.k[1] * w.k[1] + w.k[2] * w.k[2])), start = w.phase + step * float(w.k[2] * z + w.k[1] * y), turn = step * float(w.k[0]), c1 = std::cos(turn), s1 = std::sin(turn);
        float c = std::cos(start), s = std::sin(start);
        float* o = &v[(size_t(z) * kWeb + size_t(y)) * kWeb * 4];
        for (int x = 0; x < kWeb; ++x, o += 4) { for (int i = 0; i < 3; ++i) o[i] += w.a * float(w.k[i]) / l * s; o[3] -= w.a * l * c; const float c2 = c * c1 - s * s1; s = s * c1 + c * s1; c = c2; }
    }
    double p = 0, d = 0;
    for (size_t i = 0; i < v.size(); i += 4) { p += double(v[i]) * v[i] + double(v[i + 1]) * v[i + 1] + double(v[i + 2]) * v[i + 2]; d += double(v[i + 3]) * v[i + 3]; }
    const float kp = float(1 / std::sqrt(p / (double(v.size()) / 4))), kd = float(1 / std::sqrt(d / (double(v.size()) / 4)));
    std::vector<unsigned short> o(v.size());
    for (size_t i = 0; i < v.size(); i += 4) { for (size_t c = 0; c < 3; ++c) o[i + c] = half(v[i + c] * kp); o[i + 3] = half(std::clamp(.38f + .26f * v[i + 3] * kd, 0.f, 1.f)); }
    return o;
}
std::vector<unsigned short> air() // three fields of soft noise, repeating
{
    std::vector<float> v(size_t(kAir) * kAir * kAir * 4, 0.f);
    const float step = float(2 * kPi / kAir);
    for (int i = 0; i < 3; ++i) for (const Wave& w : wavesUpTo(46, 1.f, 5.2f, -1.0f, 21 + unsigned(i))) for (int z = 0; z < kAir; ++z) for (int y = 0; y < kAir; ++y) {
        const float start = w.phase + step * float(w.k[2] * z + w.k[1] * y), turn = step * float(w.k[0]), c1 = std::cos(turn), s1 = std::sin(turn);
        float c = std::cos(start), s = std::sin(start);
        float* o = &v[(size_t(z) * kAir + size_t(y)) * kAir * 4];
        for (int x = 0; x < kAir; ++x, o += 4) { o[i] += w.a * s; const float c2 = c * c1 - s * s1; s = s * c1 + c * s1; c = c2; }
    }
    double p = 0;
    for (float x : v) p += double(x) * x;
    const float k = float(1 / std::sqrt(p / (double(v.size()) * .75)));
    std::vector<unsigned short> o(v.size());
    for (size_t i = 0; i < v.size(); ++i) o[i] = half(v[i] * k);
    return o;
}
}

// show.txt: a line for each thing that changes: its name, then second and number, second and number ... Between them it goes smoothly, and never past them.
bool GoBack::load(const QString& folder)
{
    QFile f(folder + QStringLiteral("/show.txt"));
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) { error = QStringLiteral("no show.txt"); return false; }
    track_.clear();
    for (const QByteArray& line : f.readAll().split('\n')) {
        const QList<QByteArray> w = line.left(line.indexOf('#') < 0 ? line.size() : line.indexOf('#')).simplified().split(' ');
        if (w.size() < 3) continue;
        std::vector<Key> k;
        for (qsizetype i = 1; i + 1 < w.size(); i += 2) k.push_back({w[i].toDouble(), w[i + 1].toDouble(), 0});
        for (size_t i = 1; i < k.size(); ++i) if (k[i].t <= k[i - 1].t) { error = QStringLiteral("show.txt: %1 goes back in time at %2").arg(QString::fromUtf8(w[0])).arg(k[i].t); track_.clear(); return false; }
        const size_t n = k.size();
        std::vector<double> d(n, 0.0);
        for (size_t i = 0; i + 1 < n; ++i) d[i] = (k[i + 1].v - k[i].v) / (k[i + 1].t - k[i].t);
        for (size_t i = 1; i + 1 < n; ++i) { // Fritsch and Carlson
            if (d[i - 1] * d[i] <= 0) continue;
            const double a = k[i].t - k[i - 1].t, b = k[i + 1].t - k[i].t;
            k[i].slope = 3 * (a + b) / ((2 * b + a) / d[i - 1] + (b + 2 * a) / d[i]);
        }
        track_[QString::fromUtf8(w[0])] = std::move(k);
    }
    song_.read(folder + QStringLiteral("/song.bin")); // without it the song is not kept to by its sound
    return true;
}

double GoBack::at(const char* name, double t) const
{
    const QString n = QLatin1String(name);
    if (const auto h = hold.find(n); h != hold.end()) return h->second;
    const auto it = track_.find(n);
    if (it == track_.end()) return 0;
    const std::vector<Key>& k = it->second;
    if (t <= k.front().t) return k.front().v;
    if (t >= k.back().t) return k.back().v;
    size_t i = size_t(std::upper_bound(k.begin(), k.end(), t, [](double x, const Key& a) { return x < a.t; }) - k.begin()) - 1;
    const double h = k[i + 1].t - k[i].t, x = (t - k[i].t) / h, y = x * x, z = y * x;
    return (2 * z - 3 * y + 1) * k[i].v + (z - 2 * y + x) * h * k[i].slope + (3 * y - 2 * z) * k[i + 1].v + (z - y) * h * k[i + 1].slope;
}

void GoBack::camera(double t, float* vp, float* rest, bool out) const
{
    // After a burst: in the hall all of it comes from one point low in the middle, over the stage, and flies up and to both sides (official recording, 72.7 to 74 s), not from the middle of the picture all round.
    const double low = out ? .93 : at("low", t);
    // We stand `near` from the slab's middle, `lift` above it, and look down by `pitch` (up, if it is below 0: as in the hall). Then the picture is moved
    // until the slab's middle lies at `side`, `low` in it.
    const double d = at("near", t), e = at("lift", t) * kPi / 180, p = at("pitch", t) * kPi / 180, roll = at("roll", t) * kPi / 180, f = .45 * at("zoom", t);
    const double aspect = double(inner_.width()) / std::max(1, inner_.height());
    const double eye[3] = {0, d * std::sin(e), d * std::cos(e)}, Z[3] = {0, -std::sin(p), -std::cos(p)}, X0[3] = {1, 0, 0}, Y0[3] = {0, std::cos(p), -std::sin(p)};
    double X[3], Y[3];
    for (int i = 0; i < 3; ++i) { X[i] = X0[i] * std::cos(roll) + Y0[i] * std::sin(roll); Y[i] = Y0[i] * std::cos(roll) - X0[i] * std::sin(roll); }
    auto dot = [&](const double* v) { return v[0] * eye[0] + v[1] * eye[1] + v[2] * eye[2]; };
    const double mz = std::max(.1, -dot(Z)), cx = at("side", t) + f * dot(X) / mz, cy = low - f * aspect * dot(Y) / mz;
    const double n = .05, most = 60, a = most / (most - n), b = -n * most / (most - n), sx = 2 * cx - 1, sy = 1 - 2 * cy;
    auto col = [&](int c, double x, double y, double z, double one) { // the column of the matrix for one of x, y, z, 1 (seen from us)
        vp[c * 4] = float(2 * f * x + sx * z); vp[c * 4 + 1] = float(2 * f * aspect * y + sy * z); vp[c * 4 + 2] = float(a * z + b * one); vp[c * 4 + 3] = float(z);
    };
    for (int c = 0; c < 3; ++c) col(c, X[c], Y[c], Z[c], 0);
    col(3, -dot(X), -dot(Y), -dot(Z), 1);
    if (!rest) return;
    for (int i = 0; i < 3; ++i) { rest[i] = float(eye[i]); rest[4 + i] = float(X[i]); rest[8 + i] = float(Y[i]); rest[12 + i] = float(Z[i]); }
    rest[3] = float(f); rest[7] = float(cx); rest[11] = float(cy); rest[15] = 0;
}

void GoBack::shape(double t, float* row) const
{
    // How far each ring has turned: it turned faster the nearer the middle it was, and while the cloth is drawn into the hole every ring comes nearer.
    const double from = 14, step = .1, q = at("pull", t);
    const int n = int(std::max(0.0, std::ceil((t - from) / step)));
    std::vector<std::array<double, 3>> past(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i) { const double w = i == n - 1 ? t - (from + (n - 1) * step) : step, s = from + i * step + w / 2, a = at("core", s); past[size_t(i)] = {at("swirl", s) * w, q - at("pull", s), a * a}; }
    const double bulge = at("bulge", t), wide = at("broad", t), deep = at("deep", t), mouth = at("mouth", t), steep = at("steep", t), rim = at("rim", t), blunt = std::max(2.0, at("blunt", t)), skirt = at("skirt", t);
    std::vector<double> turn(512);
    for (int i = 0; i < 512; ++i) {
        const double x = i / 511.0, r = 1.5 * x * x, r2 = r * r;
        double w = 0;
        for (const auto& p : past) w += p[0] / (r2 + p[1] + p[2]);
        turn[size_t(i)] = w;
        const double c = std::pow(1 + r2 / (mouth * mouth), -steep);
        row[i * 4 + 1] = float(bulge * std::exp(-std::pow(r / wide, blunt)) - deep * c + rim * std::exp(-(r - 2.2 * mouth) * (r - 2.2 * mouth) / (mouth * mouth * 1.4)) - skirt * std::pow(std::max(0.0, r - .62), 2));
    }
    const double still = turn[485]; // the corners themselves turn only as `yaw` says
    for (int i = 0; i < 512; ++i) {
        row[i * 4] = float(turn[size_t(i)] - still);
        const double r = 1.5 * std::pow(i / 511.0, 2), r0 = 1.5 * std::pow(std::max(0, i - 1) / 511.0, 2), r1 = 1.5 * std::pow(std::min(511, i + 1) / 511.0, 2);
        const double shear = std::abs(turn[size_t(std::min(511, i + 1))] - turn[size_t(std::max(0, i - 1))]) / std::max(1e-6, r1 - r0) * r, x = std::clamp((r - .25 * mouth) / (1.6 * mouth), 0.0, 1.0);
        row[i * 4 + 2] = float((1 + (x * x * (3 - 2 * x) - 1) * std::min(1.0, deep / .2)) / std::sqrt(1 + shear * shear * .10)); // no waves in the hole, once there is one
        { const double y = std::clamp((r / mouth - .70) / .65, 0.0, 1.0); row[i * 4 + 3] = float(y * y * (3 - 2 * y)); } // outside the hole's mouth
    }
}

// The squares as the recording shows them being twisted: towards the hole they grow smaller and slant more, but each stays a brick, never a stripe.
// Drawn into the hole as real cloth they would be stretched without end. So their pattern is worked out by itself, ring after ring from the edge inwards:
// no ring may slip against the next by more than `brick`, nor be drawn out by more than 1 / `squash`.
void GoBack::bricks(double t, const float* cloth, float* row) const
{
    const double slip = at("brick", t), least = at("squash", t), more = at("coil", t), pull = at("pull", t), out = at("outside", t), mouth = at("mouth", t);
    auto step = [](double a, double b, double x) { x = std::clamp((x - a) / (b - a), 0.0, 1.0); return x * x * (3 - 2 * x); };
    auto soft = [](double a, double b) { a = std::max(a, 1e-9); return b / std::pow(1 + std::pow(b / a, 4), .25); }; // the smaller of the two, without a corner
    double wound = 0, own = 0, ln = 0, ln0 = 0;
    for (int i = 511; i >= 0; --i) {
        const double x = std::max(i, 1) / 511.0, r = 1.5 * x * x;
        if (i == 511) { wound = own = cloth[i * 4]; ln = ln0 = .5 * std::log(r * r + pull); }
        else {
            const double x1 = (i + 1) / 511.0, r1 = 1.5 * x1 * x1, d = std::log(std::max(r1 / r, 1.0));
            const double turn = std::max(0.0, double(cloth[i * 4]) - cloth[(i + 1) * 4]), coil = more * (1 / (r * r + .10) - 1 / (r1 * r1 + .10)), m = .5 * (r + r1), s = m * m / (m * m + pull);
            // At first it slips most by the hole and hardly at the edge; once the hole stands open the slope round it is what is wound, small and tight, and the squares on its inner wall stay large.
            const double slope = step(.80 * mouth, 1.5 * mouth, m), here = slip * ((1 - out) * (.42 + 1.0 / (1 + m * m / .20)) + out * (.34 + 1.05 * slope)) * d;
            wound += soft(turn + coil, here); own += soft(turn, here);
            const double drawn = std::pow(std::pow(s, 4) + std::pow(least, 4), .25); ln0 -= drawn * d;
            ln -= (drawn + out * .30 * slope * step(1.30, 1.05, m)) * d;
        }
        row[i * 4] = float(wound); row[i * 4 + 1] = float(std::exp(ln)); row[i * 4 + 2] = float(own); row[i * 4 + 3] = float(std::exp(ln0));
    }
}

bool GoBack::init(QRhi* rhi, QRhiRenderPassDescriptor* finalPass)
{
    rhi_ = rhi;
    finalPass_ = finalPass;
    if (!rhi->isFeatureSupported(QRhi::Compute)) { error = QStringLiteral("the graphics card has no compute shaders"); return false; }
    u_.reset(rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, 656)); u_->create();
    finalU_.reset(rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, 48)); finalU_->create();
    index_.reset(rhi->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::IndexBuffer, quint32(kAround) * kRings * 24)); index_->create();
    using S = QRhiSampler;
    linear_.reset(rhi->newSampler(S::Linear, S::Linear, S::None, S::ClampToEdge, S::ClampToEdge)); linear_->create();
    mips_.reset(rhi->newSampler(S::Linear, S::Linear, S::Linear, S::ClampToEdge, S::ClampToEdge)); mips_->create();
    near_.reset(rhi->newSampler(S::Nearest, S::Nearest, S::None, S::ClampToEdge, S::ClampToEdge)); near_->create();
    round_.reset(rhi->newSampler(S::Linear, S::Linear, S::None, S::Repeat, S::Repeat, S::Repeat)); round_->create();
    table_.reset(rhi->newTexture(QRhiTexture::RGBA32F, QSize(512, 4))); table_->create();
    webT_.reset(rhi->newTexture(QRhiTexture::RGBA16F, kWeb, kWeb, kWeb, 1, QRhiTexture::ThreeDimensional)); webT_->create();
    airT_.reset(rhi->newTexture(QRhiTexture::RGBA16F, kAir, kAir, kAir, 1, QRhiTexture::ThreeDimensional)); airT_->create();
    return true;
}

void GoBack::resize(const QSize& inner, const QSize& out)
{
    out_ = out;
    if (!rhi_ || !u_ || inner.isEmpty() || (inner == inner_ && hdrRt_)) return;
    inner_ = inner;
    hdrRt_.reset(); // made again when it is needed
}

bool GoBack::make()
{
    using B = QRhiShaderResourceBinding;
    using T = QRhiTexture;
    const auto V = B::VertexStage, F = B::FragmentStage, C = B::ComputeStage;
    auto fail = [&](const char* what) { error = QStringLiteral("go back: %1").arg(QLatin1String(what)); hdrRt_.reset(); return false; };
    const int want = wanted_ > 0 ? wanted_ : inner_.width() * inner_.height() < 4500000 ? 4 : 2;
    int samples = 1;
    for (int n : rhi_->supportedSampleCounts()) if (n <= want) samples = std::max(samples, n);
    pic_ = inner_.height() > 1440 ? QSize(inner_.width() * 1440 / inner_.height(), 1440) : inner_;
    auto target = [&](Own<T>& t, Own<QRhiTextureRenderTarget>& rt, Own<QRhiRenderPassDescriptor>& rp, T::Format f, const QSize& s) {
        t.reset(rhi_->newTexture(f, s, 1, T::RenderTarget));
        if (!t->create()) return false;
        rt.reset(rhi_->newTextureRenderTarget(QRhiTextureRenderTargetDescription(QRhiColorAttachment(t.get()))));
        rp.reset(rt->newCompatibleRenderPassDescriptor());
        rt->setRenderPassDescriptor(rp.get());
        return rt->create();
    };
    if (!wavesRt_ && !target(waves_, wavesRt_, wavesRp_, T::R16F, QSize(1024, 1024))) return fail("no room for the waves");
    scene_.reset(rhi_->newTexture(T::RGBA16F, inner_, 1, T::RenderTarget));
    deep_.reset(rhi_->newTexture(T::R16F, inner_, 1, T::RenderTarget));
    if (!scene_->create() || !deep_->create()) return fail("no room for the slab");
    depth_.reset(rhi_->newRenderBuffer(QRhiRenderBuffer::DepthStencil, inner_, samples)); depth_->create();
    QRhiColorAttachment a(scene_.get()), b(deep_.get());
    if (samples > 1) {
        manyC_.reset(rhi_->newRenderBuffer(QRhiRenderBuffer::Color, inner_, samples, {}, T::RGBA16F)); manyC_->create();
        manyD_.reset(rhi_->newRenderBuffer(QRhiRenderBuffer::Color, inner_, samples, {}, T::R16F)); manyD_->create();
        a = QRhiColorAttachment(manyC_.get()); a.setResolveTexture(scene_.get());
        b = QRhiColorAttachment(manyD_.get()); b.setResolveTexture(deep_.get());
    }
    QRhiTextureRenderTargetDescription d;
    d.setColorAttachments({a, b});
    d.setDepthStencilBuffer(depth_.get());
    sceneRt_.reset(rhi_->newTextureRenderTarget(d));
    sceneRp_.reset(sceneRt_->newCompatibleRenderPassDescriptor());
    sceneRt_->setRenderPassDescriptor(sceneRp_.get());
    if (!sceneRt_->create()) return fail("no picture of the slab");
    grains_.reset(rhi_->newTexture(T::RGBA16F, pic_, 1, T::UsedWithLoadStore | T::MipMapped | T::UsedWithGenerateMips));
    sum_.reset(rhi_->newBuffer(QRhiBuffer::Static, QRhiBuffer::StorageBuffer, quint32(pic_.width() * pic_.height()) * 12));
    if (!grains_->create() || !sum_->create()) return fail("no room for the grains");
    if (!target(hdr_, hdrRt_, hdrRp_, T::RGBA16F, inner_)) return fail("no picture");

    auto bind = [&](Own<QRhiShaderResourceBindings>& s, std::initializer_list<B> list) { s.reset(rhi_->newShaderResourceBindings()); s->setBindings(list); return s->create(); };
    const B u = B::uniformBuffer(0, V | F | C, u_.get());
    bind(waveSrb_, {u}); bind(skySrb_, {u});
    bind(clothSrb_, {u, B::sampledTexture(1, V | F, table_.get(), near_.get()), B::sampledTexture(2, V, waves_.get(), linear_.get())});
    bind(mixSrb_, {u, B::sampledTexture(1, F, scene_.get(), linear_.get()), B::sampledTexture(2, F, deep_.get(), near_.get()), B::sampledTexture(3, F, grains_.get(), mips_.get()), B::sampledTexture(4, F, airT_.get(), round_.get()), B::sampledTexture(5, F, table_.get(), near_.get())});
    bind(grainSrb_, {u, B::bufferLoadStore(3, C, sum_.get()), B::sampledTexture(4, C, webT_.get(), round_.get()), B::sampledTexture(5, C, deep_.get(), near_.get()), B::sampledTexture(6, C, table_.get(), near_.get())});
    bind(sumSrb_, {u, B::bufferLoadStore(3, C, sum_.get()), B::imageStore(4, C, grains_.get(), 0)});
    auto compute = [&](Own<QRhiComputePipeline>& p, const char* name, QRhiShaderResourceBindings* s) { p.reset(rhi_->newComputePipeline()); p->setShaderStage({QRhiShaderStage::Compute, shader(name)}); p->setShaderResourceBindings(s); return p->create(); };
    if (!compute(grainC_, "gb_grain.comp", grainSrb_.get()) || !compute(sumC_, "gb_sum.comp", sumSrb_.get())) return fail("the grains' shaders failed");
    auto pipe = [&](Own<QRhiGraphicsPipeline>& p, const char* v, const char* f, QRhiShaderResourceBindings* s, QRhiRenderPassDescriptor* rp, int many, int targets, bool depth, bool strip = false, bool blend = false) {
        p.reset(rhi_->newGraphicsPipeline());
        p->setShaderStages({{QRhiShaderStage::Vertex, shader(v)}, {QRhiShaderStage::Fragment, shader(f)}});
        QRhiGraphicsPipeline::TargetBlend add;
        if (blend) { add.enable = true; add.srcColor = add.dstColor = add.srcAlpha = add.dstAlpha = QRhiGraphicsPipeline::One; }
        if (targets == 2) p->setTargetBlends({add, add}); else p->setTargetBlends({add});
        p->setTopology(strip ? QRhiGraphicsPipeline::TriangleStrip : QRhiGraphicsPipeline::Triangles);
        p->setDepthTest(depth); p->setDepthWrite(depth); p->setDepthOp(QRhiGraphicsPipeline::Less);
        p->setSampleCount(many);
        p->setShaderResourceBindings(s);
        p->setRenderPassDescriptor(rp);
        return p->create();
    };
    if (!pipe(waveP_, "full.vert", "gb_wave.frag", waveSrb_.get(), wavesRp_.get(), 1, 1, false)) return fail("gb_wave failed");
    if (!pipe(skyP_, "full.vert", "gb_sky.frag", skySrb_.get(), sceneRp_.get(), samples, 2, false)) return fail("gb_sky failed");
    if (!pipe(clothP_, "gb_cloth.vert", "gb_cloth.frag", clothSrb_.get(), sceneRp_.get(), samples, 2, true)) return fail("gb_cloth failed");
    if (!pipe(sideP_, "gb_side.vert", "gb_side.frag", clothSrb_.get(), sceneRp_.get(), samples, 2, true, true)) return fail("gb_side failed");
    if (!pipe(mixP_, "full.vert", "gb_mix.frag", mixSrb_.get(), hdrRp_.get(), 1, 1, false)) return fail("gb_mix failed");
    mip_.clear(); mipRt_.clear(); downU_.clear(); upU_.clear(); downSrb_.clear(); upSrb_.clear();
    QSize s = inner_;
    for (int i = 0; i < 7 && s.height() > 12; ++i) {
        s = QSize(std::max(1, s.width() / 2), std::max(1, s.height() / 2));
        mip_.emplace_back(rhi_->newTexture(T::RGBA16F, s, 1, T::RenderTarget));
        if (!mip_.back()->create()) return fail("no room for the glow");
        QRhiTextureRenderTarget* rt = rhi_->newTextureRenderTarget(QRhiTextureRenderTargetDescription(QRhiColorAttachment(mip_.back().get())), QRhiTextureRenderTarget::PreserveColorContents);
        mipRt_.emplace_back(rt);
        if (i == 0) mipRp_.reset(rt->newCompatibleRenderPassDescriptor());
        rt->setRenderPassDescriptor(mipRp_.get());
        if (!rt->create()) return fail("no glow");
        for (auto* list : {&downU_, &upU_}) { list->emplace_back(rhi_->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, 16)); list->back()->create(); }
        downSrb_.emplace_back(); upSrb_.emplace_back();
        bind(downSrb_.back(), {B::uniformBuffer(0, F, downU_.back().get()), B::sampledTexture(1, F, i == 0 ? hdr_.get() : mip_[size_t(i) - 1].get(), linear_.get())});
        bind(upSrb_.back(), {B::uniformBuffer(0, F, upU_.back().get()), B::sampledTexture(1, F, mip_[size_t(i)].get(), linear_.get())});
    }
    if (!pipe(downP_, "full.vert", "film_down.frag", downSrb_[0].get(), mipRp_.get(), 1, 1, false)) return fail("film_down failed");
    if (!pipe(upP_, "full.vert", "film_up.frag", upSrb_[0].get(), mipRp_.get(), 1, 1, false, false, true)) return fail("film_up failed");
    bind(finalSrb_, {B::uniformBuffer(0, F, finalU_.get()), B::sampledTexture(1, F, hdr_.get(), linear_.get()), B::sampledTexture(2, F, mip_[0].get(), linear_.get())});
    finalP_.reset(rhi_->newGraphicsPipeline());
    finalP_->setShaderStages({{QRhiShaderStage::Vertex, shader("full.vert")}, {QRhiShaderStage::Fragment, shader("gb_final.frag")}});
    QRhiGraphicsPipeline::TargetBlend over;
    over.enable = true;
    over.srcColor = QRhiGraphicsPipeline::SrcAlpha; over.dstColor = QRhiGraphicsPipeline::OneMinusSrcAlpha; over.srcAlpha = QRhiGraphicsPipeline::One; over.dstAlpha = QRhiGraphicsPipeline::OneMinusSrcAlpha;
    finalP_->setTargetBlends({over});
    finalP_->setShaderResourceBindings(finalSrb_.get());
    finalP_->setRenderPassDescriptor(finalPass_);
    if (!finalP_->create()) return fail("gb_final failed");
    return true;
}

void GoBack::prepare(QRhiCommandBuffer* cb, QRhiResourceUpdateBatch*& u, double t, float fade, const Output& out, float alpha)
{
    drawn_ = false;
    if (!rhi_ || !u_ || inner_.isEmpty() || track_.empty()) return;
    if (!u) u = rhi_->nextResourceUpdateBatch();
    if (!uploaded_) {
        uploaded_ = true;
        std::vector<quint32> ix;
        ix.reserve(size_t(kAround) * kRings * 6);
        for (quint32 i = 0; i < quint32(kRings); ++i) for (quint32 j = 0; j < quint32(kAround); ++j) { const quint32 a = i * (kAround + 1) + j, b = a + kAround + 1; for (quint32 k : {a, b, a + 1, a + 1, b, b + 1}) ix.push_back(k); }
        u->uploadStaticBuffer(index_.get(), ix.data());
    }
    if (!skyThere_) {
        if (!web_.valid()) { web_ = std::async(std::launch::async, web); air_ = std::async(std::launch::async, air); } // when it is first needed: under a second, and the song begins in the dark
        const auto now = std::chrono::seconds(0);
        if (!web_.valid() || !air_.valid() || (!waits && (web_.wait_for(now) != std::future_status::ready || air_.wait_for(now) != std::future_status::ready))) return;
        auto give = [&](QRhiTexture* t3, const std::vector<unsigned short>& v, int n) {
            std::vector<QRhiTextureUploadEntry> slices;
            const quint32 one = quint32(n * n * 8);
            for (int z = 0; z < n; ++z) { QRhiTextureSubresourceUploadDescription d(reinterpret_cast<const char*>(v.data()) + size_t(z) * one, one); d.setDataStride(quint32(n * 8)); slices.push_back({z, 0, d}); }
            QRhiTextureUploadDescription d; d.setEntries(slices.begin(), slices.end());
            u->uploadTexture(t3, d);
        };
        give(webT_.get(), web_.get(), kWeb); give(airT_.get(), air_.get(), kAir);
        skyThere_ = true;
    }
    if (!hdrRt_ && !make()) return;

    if (bySong) t = at("song", t);
    // At every drop all grains fly out of one point again: from the first on, what has to do with that goes by the time since the last (after.*).
    double drop = -1;
    int burst = -1;
    if (const auto d = track_.find(QStringLiteral("drops")); d != track_.end()) for (const Key& k : d->second) if (k.t <= t) { drop = k.t; ++burst; }
    // All of them burst in the one way the show does, equally fast: a fan that flies up from the stage. Only where its plumes lie and how red it is differs a little from one to the next.
    struct Blast { double chance, side, red; };
    static constexpr Blast kBlasts[] = {{0, -35, .42}, {1.37, -22, .36}, {2.61, -46, .44}, {3.93, -30, .34}, {5.18, -14, .40}, {3.31, -40, .38}, {7.72, -26, .46}, {9.05, -36, .40}};
    const Blast& blast = kBlasts[burst < 0 ? 0 : size_t(burst) % std::size(kBlasts)];
    const bool out_ = drop > 0;
    auto sky = [&](const char* name, double s) { return out_ ? at((QByteArray("after.") + name).constData(), s - drop) : at(name, s); };
    // After a burst every line in the sky is a grain's own way: they are followed for longer, and the cloud among them is there for the first blink only (the show's lines are drawn by
    // grains, ours looked like fog).
    const double ago = out_ ? t - drop : 0, open = shutter * std::max(1.0, sky("open", t) * (out_ ? 1 + 3.0 * std::exp(-ago / .60) : 1)), t0 = t - open;
    auto since = [&](double s) { return out_ ? std::max(s, drop) : s; }; // everything jumps at a drop: no smear from before it
    float d[164] = {};
    camera(t, d, d + 32, out_); camera(t0, d + 16, nullptr, out_);
    float* o = d + 48;
    auto put = [&](double a, double b, double c, double e) { *o++ = float(a); *o++ = float(b); *o++ = float(c); *o++ = float(e); };
    const quint32 many = quint32(double(kGrains) * std::clamp(share_, .05f, 1.f)) / 256 * 256;
    std::vector<float> table(512 * 4 * 4);
    shape(t, table.data()); shape(t0, table.data() + 2048); bricks(t, table.data(), table.data() + 6144);
    // how far the grains in the column have fallen by a second, and by the moment so much of the sky was gone
    double fallen[2] = {}, down = 0, was = 0;
    int next = 0;
    for (double s = 24; s < 73; s += .05) {
        const double v = at("fall", s + .025) * .05, gone = at("sink", s + .05);
        for (int k = 0; k < 2; ++k) fallen[k] += v * std::clamp(((k ? t0 : t) - s) / .05, 0.0, 1.0);
        while (next < 512 && next * 128 / 511.0 <= gone) { const double a = next * 128 / 511.0; table[size_t(4096 + next * 4)] = float(down + v * (gone > was ? std::clamp((a - was) / (gone - was), 0.0, 1.0) : 1)); ++next; }
        down += v; was = gone;
    }
    for (; next < 512; ++next) table[size_t(4096 + next * 4)] = float(down + 100);
    const double mouth = at("mouth", t), hy = table[size_t(std::clamp(int(std::sqrt(mouth * .7 / 1.5) * 511), 0, 511)) * 4 + 1];
    put(inner_.width(), inner_.height(), pic_.width(), pic_.height());
    put(t, open, at("clock", t), many);
    put(at("yaw", t) * kPi / 180, at("yaw", t0) * kPi / 180, at("squares", t), at("sides", t));
    put(at("pull", t), at("pull", t0), at("swell", t), at("wrinkle", t));
    put(hy, mouth, at("foot", t), at("spread", t));
    put(out_ ? 0 : at("sink", t), out_ ? 0 : at("sink", t0), fallen[0], at("spin", t));
    // the grains fly out at the drop; as many times brighter as there are fewer to be seen
    put(sky("fly", t), sky("fly", since(t0)), sky("sky", t) * at("dim", t) * (out_ ? (.42 + .58 * std::clamp((t - drop) / .24, 0.0, 1.0)) * (1 + 1.1 * std::exp(-std::pow((t - drop - .42) / .42, 2.0))) : 1) * kGrains / double(many), sky("haze", t));
    put(at("ball", t), at("ballsize", t), at("column", t), at("high", t));
    put(at("key", t), at("round", t), at("behind", t), at("glow", t));
    d[47] = float((at("lidr", t) > .01 ? std::max(hy, double(table[size_t(std::clamp(int(std::sqrt(at("lidr", t) / 1.5) * 511), 0, 511)) * 4 + 1])) : hy) + at("fireup", t));
    put(at("halo", t), out_ ? 1 : at("mist", t), fallen[1], out_ ? 1 : at("rest", t));
    const double way = at("wideway", t) * kPi / 180;
    put(std::sin(way), std::cos(way), at("skew", t), sky("melt", t) * (out_ ? .30 : 1));
    put(t, out_ ? 1 : at("few", t), out_ ? 0 : at("hot", t), at("below", t));
    put(at("snow", t), at("snow", t0), at("clear", t), at("reach", t));
    // The drums of the song's first part, 136 a minute: how long ago the last two were, and how much is made of them (every fourth more).
    const double first = at("song", 21.244 - .035), every = .441176 * .98640, since2 = (t - first) / every, k = std::floor(since2);
    auto loud = [&](double n) { return n < 0 ? 0.0 : at("drum", first + n * every + .01) * (std::fmod(n, 4.0) == 0 ? 1.0 : .68); };
    put((since2 - k) * every, (since2 - k + 1) * every, loud(k), loud(k - 1));
    put(at("breath", t), at("breath", t0), at("drift", t), at("fold", t));
    // the white-hot surface: as high as the cloth is at the ring `lidr`
    auto high = [&](double r) { return double(table[size_t(std::clamp(int(std::sqrt(r / 1.5) * 511), 0, 511)) * 4 + 1]); };
    int top = 0;
    for (int i = 1; i < 512; ++i) if (table[size_t(i) * 4 + 1] > table[size_t(top) * 4 + 1]) top = i;
    const double ring = at("lidr", t), level = high(ring);
    put(ring > .01 ? level : -9, std::clamp(ring / .08, 0.0, 1.0) * at("lid", t), 1.5 * std::pow(top / 511.0, 2), at("foldway", t));
    put(at("fog", t), at("fogtop", t), at("fogwarm", t), out_ ? .7 * at("after.cloud", t - drop) * std::clamp((.17 - ago) / .11, 0.0, 1.0) : 0); // w: the clouds just after they fly out
    put(out_ ? 1 : 0, blast.chance, 0, 0);
    put(std::cos(blast.side * kPi / 180), std::sin(blast.side * kPi / 180), blast.red, .88);
    static_assert(sizeof d == 656);
    u->updateDynamicBuffer(u_.get(), 0, sizeof d, d);
    QRhiTextureSubresourceUploadDescription td(table.data(), quint32(table.size() * 4));
    u->uploadTexture(table_.get(), QRhiTextureUploadDescription({0, 0, td}));
    for (size_t i = 0; i < mip_.size(); ++i) {
        const QSize from = i == 0 ? inner_ : mip_[i - 1]->pixelSize(), to = mip_[i]->pixelSize();
        const float dn[4] = {1.f / float(from.width()), 1.f / float(from.height()), i == 0 ? .8f : 0.f, 0}, up[4] = {.5f / float(to.width()), .5f / float(to.height()), .86f, 0};
        u->updateDynamicBuffer(downU_[i].get(), 0, 16, dn);
        u->updateDynamicBuffer(upU_[i].get(), 0, 16, up);
    }
    const float step = out.format == Output::Bits8 ? 1 / 255.f : 1 / 1023.f;
    const float fin[12] = {float(at("bloom", t)), fade, 0, 0, float(t), alpha, out.format == Output::Linear ? 1.f : 0.f, out.white, out.head, out.headFull, out.wide, step};
    u->updateDynamicBuffer(finalU_.get(), 0, sizeof fin, fin);

    const bool slab = at("slab", t) > .5;
    auto full = [&](QRhiTextureRenderTarget* rt, QRhiGraphicsPipeline* p, QRhiShaderResourceBindings* s) {
        cb->beginPass(rt, Qt::black, {1.f, 0}, u); u = nullptr;
        cb->setGraphicsPipeline(p); cb->setViewport(QRhiViewport(0, 0, float(rt->pixelSize().width()), float(rt->pixelSize().height()))); cb->setShaderResources(s); cb->draw(3); cb->endPass();
    };
    if (slab) full(wavesRt_.get(), waveP_.get(), waveSrb_.get());
    cb->beginPass(sceneRt_.get(), Qt::black, {1.f, 0}, u); u = nullptr;
    cb->setViewport(QRhiViewport(0, 0, float(inner_.width()), float(inner_.height())));
    cb->setGraphicsPipeline(skyP_.get()); cb->setShaderResources(skySrb_.get()); cb->draw(3);
    if (slab) {
        cb->setGraphicsPipeline(clothP_.get()); cb->setShaderResources(clothSrb_.get());
        cb->setVertexInput(0, 0, nullptr, index_.get(), 0, QRhiCommandBuffer::IndexUInt32);
        cb->drawIndexed(quint32(kAround) * kRings * 6);
        if (at("sides", t) > .002) { cb->setGraphicsPipeline(sideP_.get()); cb->setShaderResources(clothSrb_.get()); cb->draw((kAround + 1) * 2); }
    }
    cb->endPass();
    cb->beginComputePass();
    cb->setComputePipeline(grainC_.get()); cb->setShaderResources(grainSrb_.get()); cb->dispatch(int(many / 256), 1, 1);
    cb->setComputePipeline(sumC_.get()); cb->setShaderResources(sumSrb_.get()); cb->dispatch((pic_.width() + 15) / 16, (pic_.height() + 15) / 16, 1);
    QRhiResourceUpdateBatch* after = rhi_->nextResourceUpdateBatch();
    after->generateMips(grains_.get());
    cb->endComputePass(after);
    full(hdrRt_.get(), mixP_.get(), mixSrb_.get());
    for (size_t i = 0; i < mip_.size(); ++i) full(mipRt_[i].get(), downP_.get(), downSrb_[i].get());
    for (size_t i = mip_.size() - 1; i > 0; --i) full(mipRt_[i - 1].get(), upP_.get(), upSrb_[i].get());
    drawn_ = true;
}

void GoBack::draw(QRhiCommandBuffer* cb)
{
    if (!drawn_ || !finalP_) return;
    cb->setGraphicsPipeline(finalP_.get());
    cb->setViewport(QRhiViewport(0, 0, float(out_.width()), float(out_.height())));
    cb->setShaderResources(finalSrb_.get());
    cb->draw(3);
}
