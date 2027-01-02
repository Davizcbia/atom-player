#include "Dome.h"
#include "Probe.h"
#include <QElapsedTimer>
#include <QFile>
#include <QFloat16>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <random>

namespace {
constexpr float F = 1371.f;
constexpr int kField = 64;
constexpr int kNumbers = 32 + 4 + 4 + 64 + 16 + 32 + 32 + 4 + 4 + 4 + 4 + 4; // dm.glsl, U
QShader shader(const char* name)
{
    QFile f(QStringLiteral(":/shaders/%1.qsb").arg(QLatin1String(name)));
    return f.open(QIODevice::ReadOnly) ? QShader::fromSerialized(f.readAll()) : QShader();
}
// Two fields that repeat, each a sum of waves: how high it is, and how it slopes. The slopes are 1 on the average.
std::array<std::vector<unsigned short>, 2> fields()
{
    std::array<std::vector<unsigned short>, 2> out;
    std::array<std::future<std::vector<unsigned short>>, 2> run;
    for (int f = 0; f < 2; ++f) run[size_t(f)] = std::async(std::launch::async, [f] {
        std::mt19937 rng(41u + unsigned(f)); std::uniform_real_distribution<float> uni(-1.f, 1.f);
        struct Wave { int k[3]; float a, phase; }; std::vector<Wave> all;
        while (all.size() < 60) { Wave w{}; for (int& k : w.k) k = int(std::lround(uni(rng) * 5.4f)); const float l = std::sqrt(float(w.k[0] * w.k[0] + w.k[1] * w.k[1] + w.k[2] * w.k[2])); if (l < 1.3f || l > 5.4f) continue; w.a = std::pow(l, -1.75f); w.phase = uni(rng) * 3.14159265f; all.push_back(w); }
        std::vector<float> v(size_t(kField) * kField * kField * 4, 0.f); const float step = 6.28318531f / kField;
        for (const Wave& w : all) for (int z = 0; z < kField; ++z) for (int y = 0; y < kField; ++y) {
            const float start = w.phase + step * float(w.k[2] * z + w.k[1] * y), turn = step * float(w.k[0]), c1 = std::cos(turn), s1 = std::sin(turn); float c = std::cos(start), s = std::sin(start); float* o = &v[(size_t(z) * kField + size_t(y)) * kField * 4];
            for (int x = 0; x < kField; ++x, o += 4) { o[3] += w.a * s; for (int i = 0; i < 3; ++i) o[i] += w.a * float(w.k[i]) * c; const float c2 = c * c1 - s * s1; s = s * c1 + c * s1; c = c2; } }
        double slope = 0, high = 0; for (size_t i = 0; i < v.size(); i += 4) { slope += double(v[i]) * v[i] + double(v[i + 1]) * v[i + 1] + double(v[i + 2]) * v[i + 2]; high += double(v[i + 3]) * v[i + 3]; }
        const float ks = float(1 / std::sqrt(slope * 4 / 3 / double(v.size()))), kh = float(1 / std::sqrt(high * 4 / double(v.size()))); std::vector<unsigned short> o(v.size());
        for (size_t i = 0; i < v.size(); ++i) { const qfloat16 h(v[i] * (i % 4 == 3 ? kh : ks)); memcpy(&o[i], &h, 2); } return o; });
    for (int f = 0; f < 2; ++f) out[size_t(f)] = run[size_t(f)].get();
    return out;
}
}

void Dome::load()
{
    if (asked_) return;
    asked_ = true;
    fields_ = std::async(std::launch::async, fields);
    for (int k = 1; k < DomeShot::Many; ++k) coming_[size_t(k)] = std::async(std::launch::async, [k] { return place(k); });
}

bool Dome::init(QRhi* rhi, QRhiRenderPassDescriptor* finalPass)
{
    rhi_ = rhi; finalPass_ = finalPass;
    if (!rhi->isFeatureSupported(QRhi::Compute)) { error = QStringLiteral("dome: the graphics card has no compute shaders"); return false; }
    u_.reset(rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, kNumbers * 4)); u_->create();
    finalU_.reset(rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, 48)); finalU_->create();
    using S = QRhiSampler;
    linear_.reset(rhi->newSampler(S::Linear, S::Linear, S::None, S::ClampToEdge, S::ClampToEdge)); linear_->create();
    mips_.reset(rhi->newSampler(S::Linear, S::Linear, S::Linear, S::ClampToEdge, S::ClampToEdge)); mips_->create();
    near_.reset(rhi->newSampler(S::Nearest, S::Nearest, S::None, S::ClampToEdge, S::ClampToEdge)); near_->create();
    round_.reset(rhi->newSampler(S::Linear, S::Linear, S::None, S::Repeat, S::Repeat, S::Repeat)); round_->create();
    for (auto* t : {&fa_, &fb_}) { t->reset(rhi->newTexture(QRhiTexture::RGBA16F, kField, kField, kField, 1, QRhiTexture::ThreeDimensional)); (*t)->create(); }
    cover_.reset(rhi->newTexture(QRhiTexture::RGBA8, QSize(1024, 1024), 1, QRhiTexture::MipMapped | QRhiTexture::UsedWithGenerateMips | QRhiTexture::sRGB)); cover_->create();
    return true;
}

void Dome::resize(const QSize& inner, const QSize& out)
{
    out_ = out;
    if (!rhi_ || !u_ || inner.isEmpty() || (inner == inner_ && hdrRt_)) return;
    inner_ = inner; hdrRt_.reset(); still_ = 0; warm_ = 0;
}

void Dome::step(QRhiResourceUpdateBatch*& u)
{
    if (!asked_) return;
    const auto now = std::chrono::seconds(0);
    auto batch = [&] { if (!u) u = rhi_->nextResourceUpdateBatch(); return u; };
    if (!field_ && fields_.valid() && (waits || fields_.wait_for(now) == std::future_status::ready)) {
        const auto f = fields_.get(); const quint32 one = kField * kField * 8;
        for (int k = 0; k < 2; ++k) { std::vector<QRhiTextureUploadEntry> slices; for (int z = 0; z < kField; ++z) { QRhiTextureSubresourceUploadDescription d(reinterpret_cast<const char*>(f[size_t(k)].data()) + size_t(z) * one, one); d.setDataStride(kField * 8); slices.push_back({z, 0, d}); } QRhiTextureUploadDescription d; d.setEntries(slices.begin(), slices.end()); batch()->uploadTexture((k ? fb_ : fa_).get(), d); }
        field_ = true;
    }
    constexpr size_t kPiece = 3u << 20;
    size_t left = waits ? size_t(1) << 40 : kPiece;
    for (int k = 1; k < DomeShot::Many && left; ++k) {
        const size_t i = size_t(k);
        if (there_[i]) continue;
        if (coming_[i].valid()) { if (!waits && coming_[i].wait_for(now) != std::future_status::ready) continue; got_[i] = coming_[i].get(); grainsOf_[i] = int(got_[i].grains.size() / 4); solidOf_[i] = int(got_[i].solid.size());
            home_[i].reset(rhi_->newBuffer(QRhiBuffer::Static, QRhiBuffer::StorageBuffer, quint32(got_[i].grains.size() * 4) + kName * 16)); mesh_[i].reset(rhi_->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer, quint32(got_[i].solid.size() * sizeof(Vertex))));
            if (!home_[i]->create() || !mesh_[i]->create()) { error = QStringLiteral("dome: no room on the card"); home_[i].reset(); got_[i] = {}; continue; }
            batch()->uploadStaticBuffer(mesh_[i].get(), got_[i].solid.data()); newDress_ = newDress_ || dress_.many > 0; }
        if (!home_[i]) continue;
        const size_t all = got_[i].grains.size() * 4, piece = std::min(left, all - sent_[i]);
        batch()->uploadStaticBuffer(home_[i].get(), quint32(sent_[i]), quint32(piece), reinterpret_cast<const char*>(got_[i].grains.data()) + sent_[i]); sent_[i] += piece; left -= piece;
        if (sent_[i] >= all && field_) { there_[i] = true; got_[i] = {}; }
        else if (sent_[i] >= all) left = 0;
    }
    // What is seen of the song before goes first (whole_), then the next takes its place: the picture with one picture of ours, the grains with the one after it.
    if (unseen_ < 9) ++unseen_;
    if (newDress_ && dress_.many > 0 && (!worn1_ || unseen_ > 2 || whole_ <= 0 || dressing_ != 0)) { // one place with every picture, the one that is seen first
        bool all = true; for (int k = 1; k < DomeShot::Many; ++k) all = all && home_[size_t(k)];
        if (all) {
            auto dressed = [&](int k) { batch()->uploadStaticBuffer(home_[size_t(k)].get(), quint32(grainsOf_[size_t(k)]) * 16, kName * 16, k == DomeShot::Giant || k == DomeShot::Pillars || k == DomeShot::Crater || k == DomeShot::Silk || k == DomeShot::Lamps || k == DomeShot::Neon || k == DomeShot::Nave || k == DomeShot::Fire || k == DomeShot::Gates || k == DomeShot::Cocoon ? dress_.statue.data() : dress_.name.data()); };
            if (dressing_ == 0) { first_ = was_ > 0 ? was_ : 1; batch()->uploadTexture(cover_.get(), dress_.cover); batch()->generateMips(cover_.get()); dressing_ = -2; }
            if (dressing_ < 0 && (waits || !worn1_ || ++dressing_ == 0)) { worn1_ = true; dressed(first_); worn_ = {dress_.wide, dress_.high, dress_.foot, float(dress_.shows) + (dress_.sign ? .25f : 0.f)}; dressing_ = 1; }
            else if (dressing_ > 0) { if (dressing_ == first_) ++dressing_; if (dressing_ < DomeShot::Many) dressed(dressing_++); }
            if (waits) for (; dressing_ < DomeShot::Many; ++dressing_) if (dressing_ != first_) dressed(dressing_);
            if (dressing_ >= DomeShot::Many) { newDress_ = false; dressing_ = 0; }
        }
    }
}

// What takes a moment the first time - the pictures it draws into, the shaders - is made ready while none of them is seen, one thing at a time.
void Dome::warm()
{
    if (resting_ || waits || !all() || inner_.isEmpty() || !error.isEmpty() || warm_ >= DomeShot::Many || ++still_ < 200 || still_ % 40) return;
    if (!hdrRt_) { make(); return; }
    if (++warm_ < DomeShot::Many && !srb_[size_t(warm_)] && !bindPlace(warm_)) srb_[size_t(warm_)].reset();
}

bool Dome::bindPlace(int which)
{
    using B = QRhiShaderResourceBinding; const auto C = B::ComputeStage; const size_t i = size_t(which);
    static const char* names[] = {"", "dm_gate.comp", "dm_vault.comp", "dm_giant.comp", "dm_bolt.comp", "dm_pillar.comp", "dm_cocoon.comp", "dm_gates.comp", "dm_crater.comp", "dm_silk.comp", "dm_lamps.comp", "dm_planets.comp", "dm_neon.comp", "dm_nave.comp", "dm_fire.comp", "dm_portal.comp"};
    srb_[i].reset(rhi_->newShaderResourceBindings());
    srb_[i]->setBindings({B::uniformBuffer(0, C, u_.get()), B::bufferLoad(1, C, home_[i].get()), B::bufferLoadStore(2, C, sum_.get()), B::sampledTexture(3, C, fa_.get(), round_.get()), B::sampledTexture(4, C, fb_.get(), round_.get()), B::sampledTexture(5, C, deep_.get(), near_.get()), B::sampledTexture(6, C, cover_.get(), mips_.get())});
    if (!srb_[i]->create()) return false;
    if (!grain_[i]) { grain_[i].reset(rhi_->newComputePipeline()); grain_[i]->setShaderStage({QRhiShaderStage::Compute, shader(names[which])}); grain_[i]->setShaderResourceBindings(srb_[i].get()); if (!grain_[i]->create()) { error = QStringLiteral("dome: %1 failed").arg(QLatin1String(names[which])); return false; } }
    return true;
}

// Two hundred to four hundred megabytes that only these places need: given back when none of them was seen for two minutes, and made again (about as long as one picture) when one comes.
void Dome::rest(double dt)
{
    idleFor_ += dt;
    if (waits || idleFor_ < (qEnvironmentVariableIsSet("ATOM_MEMORY") ? 3 : 120) || !hdrRt_ || warm_ < DomeShot::Many) return;
    for (auto& s : srb_) s.reset();
    solidSrb_.reset(); sumSrb_.reset(); mixSrb_.reset(); finalSrb_.reset(); downSrb_.clear(); upSrb_.clear(); mipRt_.clear(); mip_.clear();
    solidRt_.reset(); hdrRt_.reset(); manyC_.reset(); manyD_.reset(); depth_.reset(); solid_.reset(); deep_.reset(); grains_.reset(); sum_.reset(); hdr_.reset(); past_.reset();
    resting_ = true;
}

bool Dome::bindMix(const QSize& past)
{
    using B = QRhiShaderResourceBinding; const auto V = B::VertexStage, Fr = B::FragmentStage, C = B::ComputeStage;
    if (!past_ || past_->pixelSize() != past) { past_.reset(rhi_->newTexture(QRhiTexture::RGBA16F, past)); if (!past_->create()) return false; }
    if (!mixSrb_) mixSrb_.reset(rhi_->newShaderResourceBindings());
    mixSrb_->setBindings({B::uniformBuffer(0, V | Fr | C, u_.get()), B::sampledTexture(1, Fr, solid_.get(), linear_.get()), B::sampledTexture(2, Fr, grains_.get(), linear_.get()), B::sampledTexture(3, Fr, fa_.get(), round_.get()), B::sampledTexture(4, Fr, past_.get(), linear_.get())});
    return mixSrb_->create();
}

bool Dome::make()
{
    struct Took { double& to; QElapsedTimer t; explicit Took(double& d) : to(d) { t.start(); } ~Took() { to = double(t.nsecsElapsed()) / 1e6; } } took(tookMs);
    using B = QRhiShaderResourceBinding;
    using T = QRhiTexture;
    const auto V = B::VertexStage, Fr = B::FragmentStage, C = B::ComputeStage;
    auto fail = [&](const char* what) { error = QStringLiteral("dome: %1").arg(QLatin1String(what)); hdrRt_.reset(); return false; };
    const int want = wanted_ > 0 ? wanted_ : inner_.width() * inner_.height() < 4500000 ? 4 : 2;
    int samples = 1;
    for (int s : rhi_->supportedSampleCounts()) if (s <= want) samples = std::max(samples, s);
    samples = std::min(samples, 4);
    pic_ = inner_;
    for (auto& s : srb_) s.reset();
    auto target = [&](Own<T>& t, Own<QRhiTextureRenderTarget>& rt, Own<QRhiRenderPassDescriptor>& rp, const QSize& size) { t.reset(rhi_->newTexture(T::RGBA16F, size, 1, T::RenderTarget | T::UsedAsTransferSource)); if (!t->create()) return false; rt.reset(rhi_->newTextureRenderTarget(QRhiTextureRenderTargetDescription(QRhiColorAttachment(t.get())))); rp.reset(rt->newCompatibleRenderPassDescriptor()); rt->setRenderPassDescriptor(rp.get()); return rt->create(); };
    solid_.reset(rhi_->newTexture(T::RGBA16F, inner_, 1, T::RenderTarget)); deep_.reset(rhi_->newTexture(T::R16F, inner_, 1, T::RenderTarget));
    if (!solid_->create() || !deep_->create()) return fail("no room for what is solid");
    depth_.reset(rhi_->newRenderBuffer(QRhiRenderBuffer::DepthStencil, inner_, samples)); depth_->create();
    QRhiColorAttachment a(solid_.get()), b(deep_.get());
    if (samples > 1) { manyC_.reset(rhi_->newRenderBuffer(QRhiRenderBuffer::Color, inner_, samples, {}, T::RGBA16F)); manyC_->create(); manyD_.reset(rhi_->newRenderBuffer(QRhiRenderBuffer::Color, inner_, samples, {}, T::R16F)); manyD_->create(); a = QRhiColorAttachment(manyC_.get()); a.setResolveTexture(solid_.get()); b = QRhiColorAttachment(manyD_.get()); b.setResolveTexture(deep_.get()); }
    QRhiTextureRenderTargetDescription d; d.setColorAttachments({a, b}); d.setDepthStencilBuffer(depth_.get());
    solidRt_.reset(rhi_->newTextureRenderTarget(d)); solidRp_.reset(solidRt_->newCompatibleRenderPassDescriptor()); solidRt_->setRenderPassDescriptor(solidRp_.get());
    if (!solidRt_->create()) return fail("no picture of what is solid");
    grains_.reset(rhi_->newTexture(T::RGBA16F, pic_, 1, T::UsedWithLoadStore)); sum_.reset(rhi_->newBuffer(QRhiBuffer::Static, QRhiBuffer::StorageBuffer, quint32(pic_.width() * pic_.height()) * 16));
    if (!grains_->create() || !sum_->create()) return fail("no room for the grains");
    if (!target(hdr_, hdrRt_, hdrRp_, inner_)) return fail("no picture");
    auto bind = [&](Own<QRhiShaderResourceBindings>& s, std::initializer_list<B> list) { s.reset(rhi_->newShaderResourceBindings()); s->setBindings(list); return s->create(); };
    const B u = B::uniformBuffer(0, V | Fr | C, u_.get());
    bind(solidSrb_, {u, B::sampledTexture(3, Fr, fa_.get(), round_.get()), B::sampledTexture(6, Fr, cover_.get(), mips_.get())});
    bind(sumSrb_, {u, B::bufferLoadStore(2, C, sum_.get()), B::imageStore(3, C, grains_.get(), 0)});
    if (!bindMix(QSize(4, 4))) return fail("no room for the place before");
    sumC_.reset(rhi_->newComputePipeline()); sumC_->setShaderStage({QRhiShaderStage::Compute, shader("dm_sum.comp")}); sumC_->setShaderResourceBindings(sumSrb_.get()); if (!sumC_->create()) return fail("dm_sum failed");
    using G = QRhiGraphicsPipeline;
    auto pipe = [&](Own<G>& p, const char* v, const char* f, QRhiShaderResourceBindings* s, QRhiRenderPassDescriptor* rp, int blend) -> Own<G>& { // blend: 0 none, 1 added, 2 laid over
        p.reset(rhi_->newGraphicsPipeline()); p->setShaderStages({{QRhiShaderStage::Vertex, shader(v)}, {QRhiShaderStage::Fragment, shader(f)}}); G::TargetBlend t; if (blend) { t.enable = true; t.srcColor = t.srcAlpha = G::One; t.dstColor = t.dstAlpha = blend == 1 ? G::One : G::OneMinusSrcAlpha; } p->setTargetBlends({t}); p->setShaderResourceBindings(s); p->setRenderPassDescriptor(rp); return p; };
    pipe(solidP_, "dm_solid.vert", "dm_solid.frag", solidSrb_.get(), solidRp_.get(), 2);
    { G::TargetBlend over; over.enable = true; over.srcColor = over.srcAlpha = G::One; over.dstColor = over.dstAlpha = G::OneMinusSrcAlpha; G::TargetBlend plain; plain.enable = true; plain.srcColor = plain.dstColor = plain.srcAlpha = plain.dstAlpha = G::One; plain.opColor = plain.opAlpha = G::Max; solidP_->setTargetBlends({over, plain}); }
    solidP_->setSampleCount(samples); solidP_->setDepthTest(true); solidP_->setDepthWrite(false); solidP_->setDepthOp(G::LessOrEqual);
    { QRhiVertexInputLayout l; l.setBindings({{sizeof(Vertex)}}); l.setAttributes({{0, 0, QRhiVertexInputAttribute::Float3, 0}, {0, 1, QRhiVertexInputAttribute::Float4, 12}, {0, 2, QRhiVertexInputAttribute::Float2, 28}}); solidP_->setVertexInputLayout(l); }
    if (!solidP_->create()) return fail("dm_solid failed");
    if (!pipe(mixP_, "full.vert", "dm_mix.frag", mixSrb_.get(), hdrRp_.get(), 0)->create()) return fail("dm_mix failed");
    mip_.clear(); mipRt_.clear(); downU_.clear(); upU_.clear(); downSrb_.clear(); upSrb_.clear();
    QSize s = inner_;
    for (int i = 0; i < 7 && s.height() > 12; ++i) {
        s = QSize(std::max(1, s.width() / 2), std::max(1, s.height() / 2)); mip_.emplace_back(rhi_->newTexture(T::RGBA16F, s, 1, T::RenderTarget)); if (!mip_.back()->create()) return fail("no room for the glow");
        QRhiTextureRenderTarget* rt = rhi_->newTextureRenderTarget(QRhiTextureRenderTargetDescription(QRhiColorAttachment(mip_.back().get())), QRhiTextureRenderTarget::PreserveColorContents); mipRt_.emplace_back(rt); if (i == 0) mipRp_.reset(rt->newCompatibleRenderPassDescriptor()); rt->setRenderPassDescriptor(mipRp_.get()); if (!rt->create()) return fail("no glow");
        for (auto* list : {&downU_, &upU_}) { list->emplace_back(rhi_->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, 16)); list->back()->create(); }
        downSrb_.emplace_back(); upSrb_.emplace_back();
        bind(downSrb_.back(), {B::uniformBuffer(0, Fr, downU_.back().get()), B::sampledTexture(1, Fr, i == 0 ? hdr_.get() : mip_[size_t(i) - 1].get(), linear_.get())}); bind(upSrb_.back(), {B::uniformBuffer(0, Fr, upU_.back().get()), B::sampledTexture(1, Fr, mip_[size_t(i)].get(), linear_.get())});
    }
    if (!pipe(downP_, "full.vert", "film_down.frag", downSrb_[0].get(), mipRp_.get(), 0)->create()) return fail("film_down failed");
    if (!pipe(upP_, "full.vert", "film_up.frag", upSrb_[0].get(), mipRp_.get(), 1)->create()) return fail("film_up failed");
    bind(finalSrb_, {B::uniformBuffer(0, Fr, finalU_.get()), B::sampledTexture(1, Fr, hdr_.get(), linear_.get()), B::sampledTexture(2, Fr, mip_[0].get(), linear_.get())});
    pipe(finalP_, "full.vert", "dm_final.frag", finalSrb_.get(), finalPass_, 2);
    { G::TargetBlend over; over.enable = true; over.srcColor = G::SrcAlpha; over.dstColor = G::OneMinusSrcAlpha; over.srcAlpha = G::One; over.dstAlpha = G::OneMinusSrcAlpha; finalP_->setTargetBlends({over}); }
    if (!finalP_->create()) return fail("dm_final failed");
    return true;
}

void Dome::prepare(QRhiCommandBuffer* cb, QRhiResourceUpdateBatch*& u, const DomeShot& s, const Output& out, float alpha)
{
    drawn_ = false; idleFor_ = 0; resting_ = false; unseen_ = unseen_ > 2 ? 9 : 0; // (9: this is its first picture)
    if (!rhi_ || !u_ || inner_.isEmpty()) return;
    step(u);
    if (!ready(s.which)) return;
    if (!u) u = rhi_->nextResourceUpdateBatch();
    if (!hdrRt_ && !make()) return;
    const size_t w = size_t(s.which);
    if (!srb_[w] && !bindPlace(s.which)) { srb_[w].reset(); return; }
    // Two scenes go on in a second place, with a drop or a bar: that one's shader is made ready before, not in that moment.
    here_ = was_ == s.which ? here_ + 1 : 0;
    if (here_ == 90 && past_->pixelSize() != inner_ && !bindMix(inner_)) bindMix(QSize(4, 4));
    if (here_ == 90) if (const int next = s.which == DomeShot::Cocoon ? DomeShot::Gates : s.which == DomeShot::Gates ? DomeShot::Cocoon : s.which == DomeShot::Giant ? DomeShot::Neon : s.which == DomeShot::Neon ? DomeShot::Giant : 0; next && ready(next) && !srb_[size_t(next)] && !bindPlace(next)) srb_[size_t(next)].reset();
    if (s.pass > 0 && was_ > 0 && was_ != s.which && s.t - tWas_ < .1 && past_->pixelSize() == inner_) { u->copyTexture(past_.get(), hdr_.get()); passes_ = s.which; } else if (passes_ != s.which || s.pass <= 0) passes_ = 0;
    if (unseen_ > 2) { whole_ = 1; unseen_ = 0; } else whole_ = std::clamp(whole_ + s.dt / (newDress_ && dressing_ <= 0 ? -.38f : .60f), 0.f, 1.f);
    // the camera
    float n[kNumbers] = {}; const float aspect = float(inner_.width()) / float(std::max(1, inner_.height())), f = F * s.zoom / 540 * std::min(1.f, aspect / 1.45f) /* a narrow window sees all of its width */, shift = (540 - s.horizon) / 540, side = f / aspect * (s.eye[0] - s.aim[0]) / std::max(3.f, s.aim[1] + s.eye[2]);
    { const float cy = std::cos(s.turn[0]), sy = std::sin(s.turn[0]), cp = std::cos(s.turn[1]), sp = std::sin(s.turn[1]); // turned round a point in the middle of the place, so that it stays where it is
      const float mid = 13.7f, X[3] = {cy, 0, -sy}, Z[3] = {-sy * cp, -sp, -cy * cp}, Y[3] = {-sy * sp, cp, -cy * sp}, e[3] = {s.eye[0] + mid * sy * cp, s.eye[1] + mid * sp, s.eye[2] - mid + mid * cy * cp}; const float near = .1f, far = 300, k = far / (far - near), b = -near * k;
      for (int c = 0; c < 4; ++c) { const float x = c < 3 ? X[c] : -(X[0] * e[0] + X[1] * e[1] + X[2] * e[2]), y = c < 3 ? Y[c] : -(Y[0] * e[0] + Y[1] * e[1] + Y[2] * e[2]), z = c < 3 ? Z[c] : -(Z[0] * e[0] + Z[1] * e[1] + Z[2] * e[2]); n[c * 4] = f / aspect * x + side * z; n[c * 4 + 1] = f * y + shift * z; n[c * 4 + 2] = k * z + (c == 3 ? b : 0); n[c * 4 + 3] = z; } }
    const double gone = s.t - tWas_; const bool same = was_ == s.which && gone > 0 && gone < .1; const float open = same ? float(std::min(1.0, (1 / 100.0) / gone)) : 0.f; // the shutter is open for a hundredth of a second
    for (int k = 0; k < 16; ++k) n[16 + k] = same ? n[k] + (vpWas_[k] - n[k]) * open : n[k];
    float* o = n + 32; auto put = [&](double a, double b, double c, double d) { *o++ = float(a); *o++ = float(b); *o++ = float(c); *o++ = float(d); };
    const quint32 all = quint32(grainsOf_[w] + kName);
    put(pic_.width(), pic_.height(), all, open / 60); put(std::fmod(s.t, 7200.0), pic_.height() / 1080.0 * std::min(1.f, aspect / 1.45f) /* a narrow window is further away: its grains are smaller too */, worn_[0], s.grains);
    memcpy(o, s.fx, sizeof s.fx); o += 32; for (int k = 0; k < 32; ++k) { const float now = (&s.fx[0][0])[k], was = (&fxWas_[0][0])[k]; *o++ = same ? now + (was - now) * open : now; }
    for (int k = 0; k < 4; ++k) put(s.tone[k][0], s.tone[k][1], s.tone[k][2], k == 0 ? double(s.which) : k == 1 ? worn_[3] : k == 2 ? worn_[1] : worn_[2]);
    memcpy(o, s.lamp, sizeof s.lamp); o += 32; memcpy(o, s.glow, sizeof s.glow); o += 32; put(s.haze[0], s.haze[1], s.haze[2], s.bloom); put(s.beat[0], s.beat[1], s.beat[2], s.aim[1]); put(s.gate[0], s.gate[1], s.gate[2], s.gate[3]); put(s.beat2[0], s.beat2[1], s.beat2[2], s.beat2[3]); put(s.hat, passes_ ? s.pass : 0, s.dive, whole_ * whole_ * (3 - 2 * whole_));
    for (int k = 0; k < 8; ++k) if (n[32 + 8 + 64 + 16 + k * 4 + 2] <= 0) { n[32 + 8 + 64 + 16 + k * 4 + 2] = 1; } for (int k = 0; k < 8; ++k) if (n[32 + 8 + 64 + 16 + k * 4 + 3] <= 0) n[32 + 8 + 64 + 16 + k * 4 + 3] = 1;
    memcpy(vpWas_, n, sizeof vpWas_); memcpy(fxWas_, s.fx, sizeof fxWas_); tWas_ = s.t; was_ = s.which;
    u->updateDynamicBuffer(u_.get(), 0, sizeof n, n);
    for (size_t i = 0; i < mip_.size(); ++i) { const QSize from = i == 0 ? inner_ : mip_[i - 1]->pixelSize(), to = mip_[i]->pixelSize(); const float dn[4] = {1.f / float(from.width()), 1.f / float(from.height()), i == 0 ? .55f : 0.f, 0}, up[4] = {.5f / float(to.width()), .5f / float(to.height()), .82f, 0}; u->updateDynamicBuffer(downU_[i].get(), 0, 16, dn); u->updateDynamicBuffer(upU_[i].get(), 0, 16, up); }
    const float finest = out.format == Output::Bits8 ? 1 / 255.f : 1 / 1023.f, fin[12] = {s.bloom, s.fade, s.open, s.over, float(std::fmod(s.t, 600.0)), alpha, out.format == Output::Linear ? 1.f : 0.f, out.white, out.head, out.headFull, out.wide, finest};
    u->updateDynamicBuffer(finalU_.get(), 0, sizeof fin, fin);
    auto full = [&](QRhiTextureRenderTarget* rt, QRhiGraphicsPipeline* p, QRhiShaderResourceBindings* sr) { cb->beginPass(rt, Qt::black, {1.f, 0}, u); u = nullptr; cb->setGraphicsPipeline(p); cb->setViewport(QRhiViewport(0, 0, float(rt->pixelSize().width()), float(rt->pixelSize().height()))); cb->setShaderResources(sr); cb->draw(3); cb->endPass(); };
    cb->beginPass(solidRt_.get(), QColor(0, 0, 0, 0), {1.f, 0}, u); u = nullptr;
    cb->setGraphicsPipeline(solidP_.get()); cb->setViewport(QRhiViewport(0, 0, float(inner_.width()), float(inner_.height()))); cb->setShaderResources(solidSrb_.get()); { const QRhiCommandBuffer::VertexInput v(mesh_[w].get(), 0); cb->setVertexInput(0, 1, &v); } cb->draw(quint32(solidOf_[w])); cb->endPass(); Probe::at(rhi_, cb, "solid");
    cb->beginComputePass(); cb->setComputePipeline(grain_[w].get()); cb->setShaderResources(srb_[w].get()); cb->dispatch(int((all + 255) / 256), 1, 1); if (Probe::on()) { cb->endComputePass(); Probe::at(rhi_, cb, "grains"); cb->beginComputePass(); }
    cb->setComputePipeline(sumC_.get()); cb->setShaderResources(sumSrb_.get()); cb->dispatch((pic_.width() + 15) / 16, (pic_.height() + 15) / 16, 1); cb->endComputePass(); Probe::at(rhi_, cb, "sum");
    full(hdrRt_.get(), mixP_.get(), mixSrb_.get()); Probe::at(rhi_, cb, "mix");
    for (size_t i = 0; i < mip_.size(); ++i) full(mipRt_[i].get(), downP_.get(), downSrb_[i].get());
    for (size_t i = mip_.size() - 1; i > 0; --i) full(mipRt_[i - 1].get(), upP_.get(), upSrb_[i].get());
    Probe::at(rhi_, cb, "glow");
    drawn_ = true;
}

void Dome::draw(QRhiCommandBuffer* cb)
{
    if (!drawn_ || !finalP_) return;
    cb->setGraphicsPipeline(finalP_.get()); cb->setViewport(QRhiViewport(0, 0, float(out_.width()), float(out_.height()))); cb->setShaderResources(finalSrb_.get()); cb->draw(3);
}
