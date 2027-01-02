#include "Stage.h"
#include <QFile>
#include <QMatrix4x4>
#include <cmath>
#include <random>

namespace {
constexpr float kThreads = 480; // also in paint.comp
constexpr int kDrawData = 152;  // numbers for paint.comp
constexpr int kLightData = 64 + Look::kNodes * 8;  // numbers for light.frag
QShader shader(const char* name)
{
    QFile f(QStringLiteral(":/shaders/%1.qsb").arg(QLatin1String(name)));
    return f.open(QIODevice::ReadOnly) ? QShader::fromSerialized(f.readAll()) : QShader();
}
}

bool Stage::init(QRhi* rhi, QRhiRenderPassDescriptor* finalPass, int count)
{
    rhi_ = rhi;
    finalPass_ = finalPass;
    if (!rhi->isFeatureSupported(QRhi::Compute) || !rhi->isFeatureSupported(QRhi::DrawIndirect)) { error = QStringLiteral("this graphics card cannot run compute shaders"); return false; }

    many_.reset(rhi->newBuffer(QRhiBuffer::Static, QRhiBuffer::IndirectBuffer | QRhiBuffer::StorageBuffer, 32));
    simU_.reset(rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, 240 + Look::kNodes * 32));
    drawU_.reset(rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, kDrawData * 4));
    screenU_.reset(rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, 16));
    finalU_.reset(rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, 96));
    lightU_.reset(rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, kLightData * 4));
    layU_.reset(rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, 16));
    if (!lightU_->create() || !layU_->create()) { error = QStringLiteral("no memory for the light"); return false; }
    if (!simU_->create() || !drawU_->create() || !many_->create() || !finalU_->create() || !screenU_->create()) {
        error = QStringLiteral("no memory for the particles");
        return false;
    }
    sampler_.reset(rhi->newSampler(QRhiSampler::Linear, QRhiSampler::Linear, QRhiSampler::None, QRhiSampler::ClampToEdge, QRhiSampler::ClampToEdge));
    sampler_->create();

    body_.reset(rhi->newTexture(QRhiTexture::RGBA32F, QSize(kField, kField)));
    logo_.reset(rhi->newTexture(QRhiTexture::RGBA32F, QSize(kLogo, kLogo)));
    if (!body_->create() || !logo_->create()) { error = QStringLiteral("no memory for the subject"); return false; }

    if (!solid_.init(rhi)) { error = QStringLiteral("no memory for the screens"); return false; }

    using B = QRhiShaderResourceBinding;
    if (!make(hold_, count)) { error = QStringLiteral("no memory for the particles"); return false; }
    sim_.reset(rhi->newComputePipeline());
    sim_->setShaderStage({QRhiShaderStage::Compute, shader("sim.comp")});
    sim_->setShaderResourceBindings(hold_.sim.get());
    if (!sim_->create()) { error = QStringLiteral("the simulation shader failed"); return false; }

    paint_.reset(rhi->newComputePipeline());
    paint_->setShaderStage({QRhiShaderStage::Compute, shader("paint.comp")});
    paint_->setShaderResourceBindings(hold_.paint.get());
    if (!paint_->create()) { error = QStringLiteral("the painting shader failed"); return false; }

    // The particles start scattered and fly in.
    const int many = hold_.count;
    std::vector<float> start(size_t(many) * 8);
    std::mt19937 rng(7);
    std::uniform_real_distribution<float> uni(-1.f, 1.f);
    for (int i = 0; i < many; ++i) {
        float* p = &start[size_t(i) * 8];
        p[0] = uni(rng) * 4; p[1] = uni(rng) * 2.5f; p[2] = uni(rng) * 3 - 1; p[3] = 1;
        p[4] = p[5] = p[6] = 0; p[7] = uni(rng) * 0.5f + 0.5f;
    }
    pending_.assign(size_t(many) * 8, 0.f);
    QRhiResourceUpdateBatch* u = rhi->nextResourceUpdateBatch();
    u->uploadStaticBuffer(hold_.particles.get(), start.data());
    u->uploadStaticBuffer(hold_.home[0].get(), pending_.data());
    u->uploadStaticBuffer(hold_.home[1].get(), pending_.data());
    QRhiCommandBuffer* cb = nullptr;
    if (rhi->beginOffscreenFrame(&cb) == QRhi::FrameOpSuccess) { cb->resourceUpdate(u); rhi->endOffscreenFrame(); }
    else u->release();
    return true;
}

bool Stage::make(Hold& h, int count)
{
    using B = QRhiShaderResourceBinding;
    h = {};
    count = std::max(256, count / 256 * 256);
    const quint32 bytes = quint32(count) * 32;
    h.particles.reset(rhi_->newBuffer(QRhiBuffer::Static, QRhiBuffer::StorageBuffer, bytes));
    for (auto& one : h.home) one.reset(rhi_->newBuffer(QRhiBuffer::Static, QRhiBuffer::StorageBuffer, bytes));
    h.dots.reset(rhi_->newBuffer(QRhiBuffer::Static, QRhiBuffer::VertexBuffer | QRhiBuffer::StorageBuffer, bytes));
    h.hide.reset(rhi_->newBuffer(QRhiBuffer::Static, QRhiBuffer::VertexBuffer | QRhiBuffer::StorageBuffer, bytes / 2));
    if (!h.particles->create() || !h.home[0]->create() || !h.home[1]->create() || !h.dots->create() || !h.hide->create()) { h = {}; return false; }
    h.sim.reset(rhi_->newShaderResourceBindings());
    h.sim->setBindings({B::bufferLoadStore(0, B::ComputeStage, h.particles.get()), B::bufferLoadStore(1, B::ComputeStage, h.home[0].get()),
                        B::bufferLoadStore(2, B::ComputeStage, h.home[1].get()), B::uniformBuffer(3, B::ComputeStage, simU_.get()),
                        B::sampledTexture(4, B::ComputeStage, body_.get(), sampler_.get()),
                        B::sampledTexture(5, B::ComputeStage, logo_.get(), sampler_.get())});
    h.paint.reset(rhi_->newShaderResourceBindings());
    h.paint->setBindings({B::bufferLoad(0, B::ComputeStage, h.particles.get()), B::bufferLoad(1, B::ComputeStage, h.home[0].get()), B::bufferLoad(2, B::ComputeStage, h.home[1].get()),
                          B::uniformBuffer(3, B::ComputeStage, drawU_.get()), B::bufferLoadStore(4, B::ComputeStage, h.dots.get()),
                          B::bufferLoadStore(5, B::ComputeStage, h.hide.get()), B::bufferLoadStore(6, B::ComputeStage, many_.get())});
    if (!h.sim->create() || !h.paint->create()) { h = {}; return false; }
    h.count = count;
    return true;
}

std::vector<int> Stage::smooths() const
{
    std::vector<int> out;
    for (int s : rhi_->supportedSampleCounts()) if (s == 1 || s == 2 || s == 4 || s == 8) out.push_back(s);
    std::sort(out.begin(), out.end());
    return out;
}

bool Stage::setNext(CoverData cover)
{
    const int count = int(cover.homes.size() / 8);
    coming_ = {};
    comingSent_ = 0;
    if (count < 256 || !make(coming_, count)) return false;
    comingCover_ = std::move(cover);
    return true;
}

void Stage::takeNext()
{
    if (!nextReady()) return;
    if (!start_) {
        startU_.reset(rhi_->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, 16));
        if (!startU_->create()) return;
    }
    using B = QRhiShaderResourceBinding;
    startSrb_.reset(rhi_->newShaderResourceBindings());
    startSrb_->setBindings({B::bufferLoadStore(0, B::ComputeStage, coming_.particles.get()), B::uniformBuffer(3, B::ComputeStage, startU_.get())});
    startSrb_->create();
    if (!start_) {
        start_.reset(rhi_->newComputePipeline());
        start_->setShaderStage({QRhiShaderStage::Compute, shader("start.comp")});
        start_->setShaderResourceBindings(startSrb_.get());
        if (!start_->create()) { start_.reset(); coming_ = {}; return; }
    }
    hold_ = std::move(coming_);
    coming_ = {};
    scatter_ = true;
    first_ = false; // its places are on the card already
    to_ = 0;
    mix_ = 0;
    havePending_ = false;
    haveBody_ = true;
    pending_ = {};
    take(comingCover_, 0);
    gainOf_[1] = gainOf_[0];
    markOf_[1] = markOf_[0];
    comingCover_ = {};
}

bool Stage::useFilm(const QString& path, bool quick)
{
    filmOk_ = film_.load(path) && film_.init(rhi_, finalPass_);
    if (!filmOk_) { error = film_.error; return false; }
    film_.setBakeRate(quick ? 384 : 2); // pictures for checking: all the clouds at once
    if (!size_.isEmpty()) film_.resize(size_, out_);
    return true;
}

bool Stage::usePhoenix(const QString& folder, bool quick)
{
    phoenixOk_ = phoenix_.load(folder) && phoenix_.init(rhi_, finalPass_);
    if (!phoenixOk_) { error = phoenix_.error; return false; }
    phoenix_.waits = quick;
    if (!size_.isEmpty()) phoenix_.resize(size_, out_);
    return true;
}

bool Stage::useGoBack(const QString& folder, bool quick)
{
    goBackOk_ = goBack_.load(folder) && goBack_.init(rhi_, finalPass_);
    if (!goBackOk_) { error = goBack_.error; return false; }
    goBack_.waits = quick;
    goBack_.bySong = true;
    if (!size_.isEmpty()) goBack_.resize(size_, out_);
    return true;
}

bool Stage::useDome(bool quick)
{
    if (!dome.init(rhi_, finalPass_)) { error = dome.error; return false; }
    dome.waits = quick;
    if (!size_.isEmpty()) dome.resize(size_, out_);
    return true;
}

void Stage::resize(const QSize& pixels)
{
    out_ = pixels;
    const float most = 8192.f / std::max(1, std::max(pixels.width(), pixels.height())), scale = scale_ > 1 ? std::max(1.f, std::min(scale_, most)) : scale_;
    const QSize inner = std::abs(scale - 1) < 0.001f ? pixels : QSize(std::max(1, qRound(pixels.width() * scale)), std::max(1, qRound(pixels.height() * scale)));
    if (phoenixOk_ && !pixels.isEmpty()) phoenix_.resize(inner, pixels);
    if (goBackOk_ && !pixels.isEmpty()) goBack_.resize(inner, pixels);
    if (!pixels.isEmpty()) dome.resize(inner, pixels);
    if (filmOk_ && !pixels.isEmpty()) film_.resize(inner, pixels);
    if (inner == size_ || pixels.isEmpty()) return;
    size_ = inner;
    ++made_;
    fresh_ = true;
    using B = QRhiShaderResourceBinding;
    depth_.reset(rhi_->newRenderBuffer(QRhiRenderBuffer::DepthStencil, size_));
    depth_->create();
    accum_.reset(rhi_->newTexture(QRhiTexture::RGBA16F, size_, 1, QRhiTexture::RenderTarget));
    accum_->create();
    QRhiTextureRenderTargetDescription into(QRhiColorAttachment(accum_.get()));
    into.setDepthStencilBuffer(depth_.get());
    accumRt_.reset(rhi_->newTextureRenderTarget(into, QRhiTextureRenderTarget::PreserveColorContents)); // what was drawn stays, and fades
    accumPass_.reset(accumRt_->newCompatibleRenderPassDescriptor());
    accumRt_->setRenderPassDescriptor(accumPass_.get());
    accumRt_->create();
    QSize s = size_;
    for (int i = 0; i < 5; ++i) {
        s = QSize(std::max(1, s.width() / 2), std::max(1, s.height() / 2));
        level_[i].reset(rhi_->newTexture(QRhiTexture::RGBA16F, s, 1, QRhiTexture::RenderTarget));
        level_[i]->create();
        levelRt_[i].reset(rhi_->newTextureRenderTarget(QRhiTextureRenderTargetDescription(QRhiColorAttachment(level_[i].get()))));
        if (i == 0) levelPass_.reset(levelRt_[0]->newCompatibleRenderPassDescriptor());
        levelRt_[i]->setRenderPassDescriptor(levelPass_.get());
        levelRt_[i]->create();
    }

    glow_.reset(rhi_->newTexture(QRhiTexture::RGBA16F, level_[0]->pixelSize(), 1, QRhiTexture::RenderTarget));
    glow_->create();
    glowRt_.reset(rhi_->newTextureRenderTarget(QRhiTextureRenderTargetDescription(QRhiColorAttachment(glow_.get()))));
    glowRt_->setRenderPassDescriptor(levelPass_.get());
    glowRt_->create();
    glowSrb_.reset(rhi_->newShaderResourceBindings());
    glowSrb_->setBindings({B::sampledTexture(1, B::FragmentStage, level_[0].get(), sampler_.get()), B::sampledTexture(2, B::FragmentStage, level_[1].get(), sampler_.get()),
                           B::sampledTexture(3, B::FragmentStage, level_[2].get(), sampler_.get()), B::sampledTexture(4, B::FragmentStage, level_[3].get(), sampler_.get()),
                           B::sampledTexture(5, B::FragmentStage, level_[4].get(), sampler_.get())});
    glowSrb_->create();

    drawSrb_.reset(rhi_->newShaderResourceBindings());
    drawSrb_->setBindings({B::uniformBuffer(0, B::VertexStage, screenU_.get())});
    drawSrb_->create();
    fadeSrb_.reset(rhi_->newShaderResourceBindings());
    fadeSrb_->create();
    bindSolid();
    for (int i = 0; i < 5; ++i) {
        downSrb_[i].reset(rhi_->newShaderResourceBindings());
        downSrb_[i]->setBindings({B::sampledTexture(1, B::FragmentStage, i == 0 ? accum_.get() : level_[i - 1].get(), sampler_.get())});
        downSrb_[i]->create();
    }

    light_.reset(rhi_->newTexture(QRhiTexture::RGBA16F, level_[0]->pixelSize(), 1, QRhiTexture::RenderTarget));
    light_->create();
    lightRt_.reset(rhi_->newTextureRenderTarget(QRhiTextureRenderTargetDescription(QRhiColorAttachment(light_.get()))));
    lightRt_->setRenderPassDescriptor(levelPass_.get());
    lightRt_->create();
    lightSrb_.reset(rhi_->newShaderResourceBindings());
    lightSrb_->setBindings({B::uniformBuffer(0, B::FragmentStage, lightU_.get())});
    lightSrb_->create();
    laySrb_.reset(rhi_->newShaderResourceBindings());
    laySrb_->setBindings({B::uniformBuffer(0, B::FragmentStage, layU_.get()), B::sampledTexture(1, B::FragmentStage, light_.get(), sampler_.get())});
    laySrb_->create();
    if (!earth_) {
        around_.reset(rhi_->newSampler(QRhiSampler::Linear, QRhiSampler::Linear, QRhiSampler::Linear, QRhiSampler::Repeat, QRhiSampler::ClampToEdge));
        around_->create();
        earth_.reset(rhi_->newTexture(QRhiTexture::RGBA8, QSize(1, 1)));
        earth_->create();
        moon_.reset(rhi_->newTexture(QRhiTexture::RGBA8, QSize(1, 1)));
        moon_->create();
    }
    bindPane();

    const QShader full = shader("full.vert");
    draw_.reset(rhi_->newGraphicsPipeline());
    QRhiGraphicsPipeline::TargetBlend add;
    add.enable = true;
    add.srcColor = add.dstColor = add.srcAlpha = add.dstAlpha = QRhiGraphicsPipeline::One;
    draw_->setTargetBlends({add});
    draw_->setTopology(QRhiGraphicsPipeline::TriangleStrip);
    draw_->setShaderStages({{QRhiShaderStage::Vertex, shader("atom.vert")}, {QRhiShaderStage::Fragment, shader("atom.frag")}});
    QRhiVertexInputLayout in;
    in.setBindings({{32, QRhiVertexInputBinding::PerInstance}});
    in.setAttributes({{0, 0, QRhiVertexInputAttribute::Float4, 0}, {0, 1, QRhiVertexInputAttribute::Half2, 16}, {0, 2, QRhiVertexInputAttribute::Half2, 20}, {0, 3, QRhiVertexInputAttribute::Half4, 24}});
    draw_->setVertexInputLayout(in);
    draw_->setDepthTest(true);
    draw_->setDepthWrite(false);
    draw_->setDepthOp(QRhiGraphicsPipeline::LessOrEqual);
    draw_->setShaderResourceBindings(drawSrb_.get());
    draw_->setRenderPassDescriptor(accumPass_.get());
    if (!draw_->create()) error = QStringLiteral("the particle shader failed");
    mask_.reset(rhi_->newGraphicsPipeline());
    QRhiGraphicsPipeline::TargetBlend cut;
    cut.colorWrite = {};
    mask_->setTargetBlends({cut});
    mask_->setTopology(QRhiGraphicsPipeline::TriangleStrip);
    mask_->setShaderStages({{QRhiShaderStage::Vertex, shader("mask.vert")}, {QRhiShaderStage::Fragment, shader("mask.frag")}});
    in.setBindings({{16, QRhiVertexInputBinding::PerInstance}});
    in.setAttributes({{0, 0, QRhiVertexInputAttribute::Float4, 0}});
    mask_->setVertexInputLayout(in);
    mask_->setDepthTest(true);
    mask_->setDepthWrite(true);
    mask_->setDepthOp(QRhiGraphicsPipeline::Less);
    mask_->setShaderResourceBindings(drawSrb_.get());
    mask_->setRenderPassDescriptor(accumPass_.get());
    if (!mask_->create()) error = QStringLiteral("the figure shader failed");

    auto plain = [&](Own<QRhiGraphicsPipeline>& p, const char* frag, QRhiShaderResourceBindings* srb, QRhiRenderPassDescriptor* pass) {
        p.reset(rhi_->newGraphicsPipeline());
        p->setShaderStages({{QRhiShaderStage::Vertex, full}, {QRhiShaderStage::Fragment, shader(frag)}});
        p->setShaderResourceBindings(srb);
        p->setRenderPassDescriptor(pass);
        if (!p->create()) error = QStringLiteral("a shader failed: %1").arg(QLatin1String(frag));
    };
    // The last picture, dimmed: what moving particles leave behind. Nothing else: the room is black.
    fade_.reset(rhi_->newGraphicsPipeline());
    QRhiGraphicsPipeline::TargetBlend dim;
    dim.enable = true;
    dim.srcColor = dim.srcAlpha = QRhiGraphicsPipeline::Zero;
    dim.dstColor = QRhiGraphicsPipeline::ConstantColor;
    dim.dstAlpha = QRhiGraphicsPipeline::ConstantAlpha;
    fade_->setFlags(QRhiGraphicsPipeline::UsesBlendConstants);
    fade_->setTargetBlends({dim});
    fade_->setShaderStages({{QRhiShaderStage::Vertex, full}, {QRhiShaderStage::Fragment, shader("fade.frag")}});
    fade_->setShaderResourceBindings(fadeSrb_.get());
    fade_->setRenderPassDescriptor(accumPass_.get());
    if (!fade_->create()) error = QStringLiteral("a shader failed: fade");
    plain(lightUp_, "light.frag", lightSrb_.get(), levelPass_.get());
    lay_.reset(rhi_->newGraphicsPipeline());
    lay_->setTargetBlends({add});
    lay_->setDepthTest(true);
    lay_->setDepthWrite(false);
    lay_->setDepthOp(QRhiGraphicsPipeline::Less);
    lay_->setShaderStages({{QRhiShaderStage::Vertex, shader("lay.vert")}, {QRhiShaderStage::Fragment, shader("lay.frag")}});
    lay_->setShaderResourceBindings(laySrb_.get());
    lay_->setRenderPassDescriptor(accumPass_.get());
    if (!lay_->create()) error = QStringLiteral("a shader failed: lay");
    pane_.reset(rhi_->newGraphicsPipeline());
    pane_->setTargetBlends({add});
    pane_->setDepthTest(true);
    pane_->setDepthWrite(false);
    pane_->setDepthOp(QRhiGraphicsPipeline::Less);
    pane_->setShaderStages({{QRhiShaderStage::Vertex, shader("lay.vert")}, {QRhiShaderStage::Fragment, shader("pane.frag")}});
    pane_->setShaderResourceBindings(paneSrb_.get());
    pane_->setRenderPassDescriptor(accumPass_.get());
    if (!pane_->create()) error = QStringLiteral("a shader failed: pane");
    if (!sandU_) { sandU_.reset(rhi_->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, 80)); sandU_->create(); }
    sandSrb_.reset(rhi_->newShaderResourceBindings());
    sandSrb_->setBindings({B::uniformBuffer(0, B::FragmentStage, sandU_.get()), B::sampledTexture(1, B::FragmentStage, body_.get(), sampler_.get())});
    sandSrb_->create();
    sandP_.reset(rhi_->newGraphicsPipeline());
    sandP_->setTargetBlends({add});
    sandP_->setShaderStages({{QRhiShaderStage::Vertex, full}, {QRhiShaderStage::Fragment, shader("sand.frag")}});
    sandP_->setShaderResourceBindings(sandSrb_.get());
    sandP_->setRenderPassDescriptor(accumPass_.get());
    if (!sandP_->create()) error = QStringLiteral("a shader failed: sand");
    plain(down_, "down.frag", downSrb_[0].get(), levelPass_.get());
    also_.reset(rhi_->newGraphicsPipeline()); // the same, added to what is there
    also_->setTargetBlends({add});
    also_->setShaderStages({{QRhiShaderStage::Vertex, full}, {QRhiShaderStage::Fragment, shader("down.frag")}});
    also_->setShaderResourceBindings(alsoSrb_.get());
    also_->setRenderPassDescriptor(levelPass_.get());
    if (!also_->create()) error = QStringLiteral("a shader failed: down, added");
    plain(sum_, "glow.frag", glowSrb_.get(), levelPass_.get());
    plain(final_, "final.frag", finalSrb_.get(), finalPass_);
}

void Stage::setScale(float s)
{
    s = std::clamp(s, 0.25f, 1.5f);
    if (std::abs(s - scale_) < 0.001f) return;
    scale_ = s;
    if (!out_.isEmpty()) resize(out_);
}

void Stage::bindPane()
{
    using B = QRhiShaderResourceBinding;
    paneSrb_.reset(rhi_->newShaderResourceBindings());
    paneSrb_->setBindings({B::uniformBuffer(0, B::FragmentStage, lightU_.get()), B::uniformBuffer(1, B::FragmentStage, layU_.get()),
                           B::sampledTexture(2, B::FragmentStage, earth_.get(), around_.get()), B::sampledTexture(3, B::FragmentStage, moon_.get(), around_.get())});
    paneSrb_->create();
}

void Stage::bindSolid()
{
    using B = QRhiShaderResourceBinding;
    finalSrb_.reset(rhi_->newShaderResourceBindings());
    finalSrb_->setBindings({B::uniformBuffer(0, B::FragmentStage, finalU_.get()), B::sampledTexture(1, B::FragmentStage, accum_.get(), sampler_.get()),
                            B::sampledTexture(2, B::FragmentStage, glow_.get(), sampler_.get()), B::sampledTexture(3, B::FragmentStage, solid_.picture(), sampler_.get())});
    finalSrb_->create();
    alsoSrb_.reset(rhi_->newShaderResourceBindings());
    alsoSrb_->setBindings({B::sampledTexture(1, B::FragmentStage, solid_.picture(), sampler_.get())});
    alsoSrb_->create();
}

void Stage::setCover(CoverData cover)
{
    if (int(cover.homes.size()) != hold_.count * 8) return;
    const int into = first_ ? 0 : 1 - to_;
    pending_ = std::move(cover.homes);
    sent_ = 0;
    havePending_ = true;
    take(cover, into);
    if (first_) { gainOf_[1] = gainOf_[0]; markOf_[1] = markOf_[0]; plainOf_[1] = plainOf_[0]; }
}

void Stage::take(const CoverData& cover, int into)
{
    solid_.setCover(cover.picture);
    solid_.setSigns(cover.signs.sheet);
    pendingBody_ = cover.body;
    aspect_ = cover.aspect;
    centre_ = cover.centre;
    reach_ = cover.reach;
    setLogos(cover.logos);
    // How bright one particle is, so that all of them together are as bright as the flat cover.
    gainOf_[into] = cover.area / (std::max(1, cover.front) * 0.77f);
    plainOf_[into] = cover.plain;
    markOf_[into] = cover.mark ? 1.f : 0.f;
}

void Stage::setLogos(const std::vector<Logo>& logos)
{
    logos_.clear();
    for (const Logo& l : logos) if (l.found && l.points.size() == size_t(kLogo) * kLogo * 4) logos_.push_back(l);
    hasLogo_ = !logos_.empty();
    logoNow_ = -1;
}

// What light.frag needs to know. Where the galaxies are is told twice: here and in sim.comp (the same numbers).
bool Stage::lightData(const Look& look, const QMatrix4x4& whole, const QMatrix4x4& view, const QVector3D& eye, float* to) const
{
    const int s = look.shape;
    const bool place = (s == 2 || s == 5 || s == 6 || s == 8 || s == 11 || s == 12 || s == 13 || s == 17 || s == 19 || s == 20 || s == 22 || s == 23 || s == 25 || s >= 26) && look.world > 0.002f;
    if ((!place && look.core < 0.003f) || look.dim > 0.999f) return false;
    auto withUs = [&](const QVector3D& p) { // as in sim.comp: the far things turn with the camera, nearly all the way
        const float a = look.yaw * 0.85f, b = -look.pitch * 0.85f, y = p.y() * std::cos(b) - p.z() * std::sin(b), z = p.y() * std::sin(b) + p.z() * std::cos(b);
        return QVector3D(p.x() * std::cos(a) + z * std::sin(a), y, z * std::cos(a) - p.x() * std::sin(a));
    };
    auto on = [&](const QVector3D& p) { const QVector4D q = whole * QVector4D(p, 1); return QVector2D(q.x() / q.w(), -q.y() / q.w()); };
    const float sign = whole(1, 1) < 0 ? 1.f : -1.f; // up on the screen, whichever way the graphics card counts
    const QVector2D end = on(s == 11 ? QVector3D(0, 0.05f, -1.2f) : withUs(s == 25 ? QVector3D(0, -2.2f, -12) : QVector3D(0, s == 19 ? 0.05f : 0.03f, -16))), mid = on(QVector3D(0, look.own > 0.5f ? look.lift + 0.06f : 0.f, -0.35f));
    const float wide = float(size_.width()) / float(size_.height());
    auto row = [&](int k, float a, float b, float c, float d) { to[k * 4] = a; to[k * 4 + 1] = b; to[k * 4 + 2] = c; to[k * 4 + 3] = d; };
    row(0, end.x(), sign * end.y(), wide, std::tan(kFovDegrees * 0.5f * 3.14159265f / 180));
    row(1, float(look.shape), place ? look.world : 0.f, std::min(1.6f, look.bright) * (1 - look.dim) * (1 - look.dim), float(time_)); // the same time as in sim.comp: the lamps turn with it
    row(2, float(std::fmod(look.beatAt, 256.0)), look.bass, look.wide, look.wave[0]);
    row(3, mid.x(), sign * mid.y(), look.core, 0.30f + 0.34f * look.build);
    row(4, look.palette[0].x(), look.palette[0].y(), look.palette[0].z(), look.travel);
    row(5, look.palette[1].x(), look.palette[1].y(), look.palette[1].z(), look.wave[1]);
    row(6, look.palette[2].x(), look.palette[2].y(), look.palette[2].z(), look.twins[0]);
    row(7, eye.x(), eye.y(), eye.z(), look.sweep);
    row(8, view(0, 0), view(0, 1), view(0, 2), look.twins[2]);
    row(9, view(1, 0), view(1, 1), view(1, 2), look.twins[3]);
    row(10, -view(2, 0), -view(2, 1), -view(2, 2), look.colorSet);
    row(15, look.wave[2], look.wave[3], look.worldAge, look.melt);
    for (int k = 0; k < 2; ++k) {
        const bool second = k == 1;
        const float side = second ? 1.f : -1.f, over = look.twins[1], open = look.twins[0], a = over * 1.5f, t = over * (second ? 0.10f : 0.60f) * side;
        const float ca = std::cos(a), sa = std::sin(a), ct = std::cos(t), st = std::sin(t);
        QVector3D n = (second ? QVector3D(-0.86f, 0.10f, 0.60f) : QVector3D(0.78f, 0.30f, 0.64f)).normalized();
        n = QVector3D(n.x() * ca - n.y() * sa, n.x() * sa + n.y() * ca, n.z());
        n = QVector3D(n.x(), n.y() * ct - n.z() * st, n.y() * st + n.z() * ct);
        n = (n * (1 - over) + QVector3D(0, second ? -1.f : 1.f, 0) * over).normalized(); // one above the other they are parallel
        QVector3D c = second ? QVector3D(1.62f * (1 - over) + 0.02f, 0.48f + 0.74f * sa, -1.6f + 0.2f * over) : QVector3D(-1.66f * std::sqrt(std::max(ca, 0.f)) + 0.46f * over, 0.45f - 1.78f * sa * sa, -1.4f);
        c.setX(side * 1.25f + (c.x() - side * 1.25f) * open);
        c.setY(0.30f + (c.y() - 0.30f) * open);
        const float s0 = second ? 1.68f : 1.76f, s1 = second ? 2.2f : 2.1f;
        c = withUs(c);
        n = withUs(n);
        row(11 + k, c.x(), c.y(), c.z(), s0 + (s1 - s0) * over);
        row(13 + k, n.x(), n.y(), n.z(), k == 0 ? look.floorY : float(look.waves));
    }
    if (s == 26) {
        // Where the subject is, or the artist's mark (half its width as in sim.comp).
        const float g = look.ghost, wide = hasLogo_ ? std::min(0.72f, 0.28f / std::max(logoTall_, 0.05f)) : 0.f;
        row(11, centre_.x() * look.homeScale * (1 - g), (look.lift + look.homeScale * centre_.y()) * (1 - g) - 0.34f * g, wide, g * look.sign);
        row(12, look.ring[0], look.ring[1], look.ring[2], look.ring[3]);
        row(13, 0, look.ringLean, look.ringLong, look.floorY);
    }
    if (s == 27) for (int k = 0; k < 4; ++k) to[12 * 4 + k] = look.rope[k];
    if (s == 28) {
        for (int k = 0; k < 4; ++k) to[12 * 4 + k] = look.nodes[k];
        memcpy(to + 64, look.node, sizeof look.node);
        memcpy(to + 64 + Look::kNodes * 4, look.lamp, sizeof look.lamp);
    }
    if (s == 29) for (int k = 0; k < 4; ++k) to[12 * 4 + k] = look.charge[k];
    if (s >= 30) {
        const float wide = hasLogo_ ? std::min(1.15f, 0.52f / std::max(logoTall_, 0.05f)) : 0.f; // the artist's mark, as in sim.comp
        row(11, 0.05f, wide, wide * logoTall_, look.ghost * look.sign);
        for (int k = 0; k < 4; ++k) to[12 * 4 + k] = (s == 30 ? look.shell : s == 31 ? look.field : look.arcs)[k];
        memcpy(to + 64, look.node, sizeof look.node);
        memcpy(to + 64 + Look::kNodes * 4, look.lamp, sizeof look.lamp);
    }
    if (s == 33) { // the easter egg: the show's clock and its beats (Conductor::running)
        row(11, 0, 0, 0, 0);
        for (int k = 0; k < 12; ++k) to[12 * 4 + k] = look.egg[k];
        to[12 * 4 + 8] = worlds_ ? 1.f : 0.f; // the earth and the moon have been read
    }
    return true;
}

void Stage::frame(QRhiCommandBuffer* cb, QRhiRenderTarget* target, const Look& look, float dt, Over* over)
{
    QRhiRenderTarget* const first = calmly_ ? calm_.begin(rhi_, finalPass_, target) : nullptr;
    show(cb, first ? first : target, look, dt, over);
    if (first) calm_.end(cb, target, dt, output_.format == Output::Linear, output_.white);
}

void Stage::show(QRhiCommandBuffer* cb, QRhiRenderTarget* target, const Look& look, float dt, Over* over)
{
    if (!draw_ || size_.isEmpty()) return;
    dt = std::clamp(dt, 0.0005f, 1 / 30.f);
    time_ += dt;
    ++frames_;
    QRhiResourceUpdateBatch* u = rhi_->nextResourceUpdateBatch();
    if (scatter_) {
        scatter_ = false;
        const float n[4] = {float(hold_.count), 0, 0, 0};
        u->updateDynamicBuffer(startU_.get(), 0, sizeof n, n);
        cb->beginComputePass(u);
        cb->setComputePipeline(start_.get());
        cb->setShaderResources(startSrb_.get());
        cb->dispatch(hold_.count / 256, 1, 1);
        cb->endComputePass();
        u = rhi_->nextResourceUpdateBatch();
    }
    // Many particles are many bytes: more than the usual number goes to the card in pieces, a few pictures long, so none of them is late.
    constexpr size_t kPiece = 8u << 20;
    if (havePending_ && first_) { first_ = false; to_ = 0; mix_ = 0; havePending_ = false; haveBody_ = true; u->uploadStaticBuffer(hold_.home[0].get(), pending_.data()); u->uploadStaticBuffer(hold_.home[1].get(), pending_.data()); }
    else if (havePending_) {
        const size_t all = pending_.size() * 4, piece = all <= (20u << 20) ? all : std::min(kPiece, all - sent_);
        u->uploadStaticBuffer(hold_.home[1 - to_].get(), quint32(sent_), quint32(piece), reinterpret_cast<const char*>(pending_.data()) + sent_);
        sent_ += piece;
        if (sent_ >= all) { havePending_ = false; haveBody_ = true; to_ = 1 - to_; }
    } else if (coming_.count > 0 && !nextReady()) {
        const size_t all = size_t(coming_.count) * 32, piece = std::min(kPiece, all - comingSent_);
        u->uploadStaticBuffer(coming_.home[0].get(), quint32(comingSent_), quint32(piece), reinterpret_cast<const char*>(comingCover_.homes.data()) + comingSent_);
        comingSent_ += piece;
        if (nextReady()) comingCover_.homes = {};
    }
    if (haveBody_ && !havePending_) {
        haveBody_ = false;
        pending_ = {};
        QRhiTextureSubresourceUploadDescription field(pendingBody_.data(), quint32(pendingBody_.size() * sizeof(float)));
        u->uploadTexture(body_.get(), QRhiTextureUploadDescription({0, 0, field}));
        haveLogo_ = true;
    }
    if (!logos_.empty() && logoNow_ != look.markPick % int(logos_.size())) {
        logoNow_ = look.markPick % int(logos_.size());
        pendingLogo_ = logos_[logoNow_].points;
        logoTall_ = logos_[logoNow_].tall;
        haveLogo_ = true;
    }
    if (haveLogo_ && pendingLogo_.size() != size_t(kLogo) * kLogo * 4) pendingLogo_.assign(size_t(kLogo) * kLogo * 4, 0.f);
    if (haveLogo_) {
        haveLogo_ = false;
        QRhiTextureSubresourceUploadDescription mark(pendingLogo_.data(), quint32(pendingLogo_.size() * sizeof(float)));
        u->uploadTexture(logo_.get(), QRhiTextureUploadDescription({0, 0, mark}));
    }
    if (!pendingEarth_.isNull() && !pendingMoon_.isNull()) {
        auto put = [&](Own<QRhiTexture>& t, QImage& from) {
            t.reset(rhi_->newTexture(QRhiTexture::RGBA8, from.size(), 1, QRhiTexture::MipMapped | QRhiTexture::UsedWithGenerateMips));
            t->create();
            u->uploadTexture(t.get(), from);
            u->generateMips(t.get());
            from = QImage();
        };
        put(earth_, pendingEarth_);
        put(moon_, pendingMoon_);
        bindPane();
        worlds_ = true;
    }
    mix_ = std::clamp(mix_ + (to_ ? dt : -dt) / 2.8f, 0.f, 1.f);

    // Half the view where the cover stands.
    const float half = std::tan(kFovDegrees * 0.5f * 3.14159265f / 180), wideOf = float(size_.width()) / float(size_.height());
    const float corner = half * wideOf * kCameraDistance, still = markOf_[0] + (markOf_[1] - markOf_[0]) * mix_;
    air_ = sand_[0] > 0 ? 0.f : std::min(1.f, air_ + dt / 2);
    const float sand = sand_[0] > 0 ? 10 + std::max(sand_[1], -5.f) : -air_ * still; // corner: half the width
    const float* four = look.shape == 26 ? look.ring : look.shape == 27 ? look.rope : look.shape == 28 ? look.nodes : look.shape == 29 ? look.charge : look.shape == 30 ? look.shell : look.shape == 31 ? look.field : look.shape == 32 ? look.arcs : look.shape == 33 ? look.egg : look.twins;
    float simData[60 + Look::kNodes * 8] = {
        float(time_), dt, mix_, float(frames_ % 4096),
        look.spring, look.damping, look.release, look.sandOrder,
        look.flow, look.flowScale, look.flowSpeed, look.swirl,
        look.burst, look.kick, look.gravity, look.floorY,
        look.homeScale, look.depthScale, look.pull, float(hold_.count),
        look.threads, kThreads, look.threadLength, look.threadSet,
        look.world, float(look.shape), look.worldAge, look.strands,
        look.bass, look.lift, aspect_, look.yaw,
        look.own, look.pitch, centre_.x(), centre_.y(),
        centre_.z(), reach_.x(), reach_.y(), share_,
        hasLogo_ ? 1.f : 0.f, hasLogo_ ? look.sign : 0.f, look.mark, look.ghost,
        logoTall_, look.travel, look.melt, look.run,
        look.wave[0], look.wave[1], look.wave[2], look.wave[3],
        four[0], four[1], four[2], four[3],
        look.ringLean, look.ringLong, sand > 0 ? corner : look.surfs, sand};
    memcpy(simData + 60, look.node, sizeof look.node);
    memcpy(simData + 60 + Look::kNodes * 4, look.lamp, sizeof look.lamp);
    u->updateDynamicBuffer(simU_.get(), 0, look.shape == 28 || look.shape >= 30 ? sizeof simData : 240, simData);

    const float w = float(size_.width()), h = float(size_.height());
    QMatrix4x4 view, proj = rhi_->clipSpaceCorrMatrix();
    proj.perspective(kFovDegrees, w / h, 0.05f, 100.f);
    const QVector3D eye(look.distance * std::sin(look.yaw) * std::cos(look.pitch), look.distance * std::sin(look.pitch), look.distance * std::cos(look.yaw) * std::cos(look.pitch));
    view.lookAt(eye, QVector3D(0, 0, 0), QVector3D(0, 1, 0));
    const float decay = fresh_ ? 0.f : std::exp(-dt / std::max(0.001f, look.trail));
    fresh_ = false;
    // Pixels per unit where the cover stands: turns "as bright as the cover" into a number per dot.
    const float perUnit = h * (1 / std::tan(kFovDegrees * 0.5f * 3.14159265f / 180)) * 0.5f / kCameraDistance;
    const float gain = (gainOf_[0] + (gainOf_[1] - gainOf_[0]) * mix_) * perUnit * perUnit;
    float drawData[kDrawData];
    memcpy(drawData, view.constData(), 64);
    memcpy(drawData + 16, proj.constData(), 64);
    // Only some of the particles: the last tenth of them comes and goes softly (paint.comp), so the light is that of a twentieth fewer.
    const float share = share_ < 1 ? share_ * 0.95f : 1.f, dense = float(hold_.count) * share_ / 600000.f;
    float rest[120] = {
        w, h, look.size * h / 1080.f, gain,
        look.bright * dim_ * (1 - decay) / share, look.shutter, look.distance, look.aperture,
        look.tintColor.x(), look.tintColor.y(), look.tintColor.z(), look.tint,
        look.hotColor.x(), look.hotColor.y(), look.hotColor.z(), look.heat,
        mix_, float(time_), look.twinkle, look.fog,
        look.crush, look.sparkle, look.freeDim, look.floorY,
        look.sparkEven, look.floorGlow, look.white, look.even,
        look.world, float(look.shape), look.strands, look.threads,
        look.palette[0].x(), look.palette[0].y(), look.palette[0].z(), look.relief,
        look.palette[1].x(), look.palette[1].y(), look.palette[1].z(), look.bass,
        look.palette[2].x(), look.palette[2].y(), look.palette[2].z(), look.calm,
        look.sun.x(), look.sun.y(), look.sun.z(), look.homeScale,
        look.own, look.lift, look.depthScale, look.colorSet + 1000.f * look.sweep,
        hasLogo_ ? 1.f : 0.f, hasLogo_ ? look.sign : 0.f, look.mark, look.ghost,
        float(hold_.count), look.trace, look.dust, look.run};
    for (int k = 0; k < 6; ++k) for (int c = 0; c < 4; ++c) { rest[60 + k * 4 + c] = look.ball[k][c]; rest[84 + k * 4 + c] = look.ballColor[k][c]; }
    for (int c = 0; c < 4; ++c) rest[108 + c] = four[c];
    rest[112] = share_;
    rest[113] = look.shape == 33 ? 1.f : 0.f; // the easter egg: nothing of the cover is seen
    rest[114] = sand;
    rest[115] = corner;
    rest[116] = std::min(1.f, dense); // as many as the looks were made with, or fewer
    rest[117] = plainOf_[0] + (plainOf_[1] - plainOf_[0]) * mix_;
    if (look.shape == 19) rest[108] = look.wide;
    if (look.shape == 22) rest[108] = look.worldAge;
    if (look.shape == 20) rest[108] = float(std::fmod(look.beatAt, 256.0));
    memcpy(drawData + 32, rest, sizeof rest);
    u->updateDynamicBuffer(drawU_.get(), 0, sizeof drawData, drawData);
    const float screen[4] = {w, h, 0, 0};
    u->updateDynamicBuffer(screenU_.get(), 0, sizeof screen, screen);
    const quint32 none[8] = {4, 0, 0, 0, 4, 0, 0, 0}; // paint.comp counts up the second numbers
    u->uploadStaticBuffer(many_.get(), none);
    const float finalData[24] = {look.glow, look.flash, 0.55f, output_.format == Output::Bits8 ? 0.012f : 0.007f, float(std::fmod(time_, 100.0)), look.split, w, h,
                                 look.flashColor.x(), look.flashColor.y(), look.flashColor.z(), look.dim, look.wall && look.solid > 0.002f ? 1.f : 0.f, 0, 0, 0,
                                 output_.format == Output::Linear ? 1.f : 0.f, output_.white, output_.head, output_.headFull, output_.wide, 0, 0, 0};
    u->updateDynamicBuffer(finalU_.get(), 0, sizeof finalData, finalData);

    const bool sandy = sand > 0 && sand_[1] < 1.45f;
    if (sandy) {
        const float n[20] = {eye.x(), eye.y(), eye.z(), sand_[1], view(0, 0), view(0, 1), view(0, 2), corner, view(1, 0), view(1, 1), view(1, 2), sand_[2],
                             -view(2, 0), -view(2, 1), -view(2, 2), 1 - decay, half * wideOf, half, h, sand_[3]};
        u->updateDynamicBuffer(sandU_.get(), 0, sizeof n, n);
    }
    float lightNumbers[kLightData] = {};
    const bool lights = lightData(look, proj * view, view, eye, lightNumbers);
    if (lights) {
        const float own[4] = {1 - decay, h, 0, 0};
        u->updateDynamicBuffer(lightU_.get(), 0, sizeof lightNumbers, lightNumbers);
        u->updateDynamicBuffer(layU_.get(), 0, sizeof own, own);
    }
    if (solid_.frame(cb, u, size_, look, proj * view, eye, float(time_))) bindSolid();
    if (over) {
        if (!u) u = rhi_->nextResourceUpdateBatch(); // the wall of screens has been drawn already and took the other one with it
        over->upload(u, *this, out_);
    }
    // The easter egg's film part: alone, the particles are not worked out at all.
    const bool bird = phoenixOk_ && look.shape == 33 && look.phoenix, whirl = goBackOk_ && look.shape == 33 && look.goBack, egg = bird || whirl || (filmOk_ && look.shape == 33 && !look.phoenix && !look.goBack), filmAlone = egg && look.film > 0.999f;
    if (!bird) phoenix_.discs.rest();
    if (filmAlone) {
        if (bird) phoenix_.prepare(cb, u, look.filmAt, look.filmFade, output_, 1.f);
        else if (whirl) goBack_.prepare(cb, u, look.filmAt, look.filmFade, output_, 1.f);
        else film_.prepare(cb, u, look.filmAt, look.filmFade, output_, 1.f);
        if (u) { cb->resourceUpdate(u); u = nullptr; }
        cb->beginPass(target, Qt::black, {1.f, 0});
        if (bird) phoenix_.draw(cb); else if (whirl) goBack_.draw(cb); else film_.draw(cb);
        if (over) over->draw(cb);
        cb->endPass();
        return;
    }
    // The places after the Sphere shows: alone, the particles are not worked out either.
    const bool domed = look.dome && look.domeOn > 0.001f && look.domeShot && look.domeShot->which && dome.ready(look.domeShot->which) && !(look.shape == 33 && look.film > 0.001f);
    if (!domed) { dome.step(u); dome.warm(); dome.rest(dt); }
    if (domed && look.domeOn > 0.999f) {
        dome.prepare(cb, u, *look.domeShot, output_, 1.f);
        if (u) { cb->resourceUpdate(u); u = nullptr; }
        cb->beginPass(target, Qt::black, {1.f, 0});
        dome.draw(cb);
        if (over) { cb->setViewport(QRhiViewport(0, 0, float(out_.width()), float(out_.height()))); over->draw(cb); }
        cb->endPass();
        return;
    }
    cb->beginComputePass(u);
    cb->setComputePipeline(sim_.get());
    cb->setShaderResources(hold_.sim.get());
    cb->dispatch(hold_.count / 256, 1, 1);
    cb->endComputePass();
    cb->beginComputePass();
    cb->setComputePipeline(paint_.get());
    cb->setShaderResources(hold_.paint.get());
    cb->dispatch(hold_.count / 256, 1, 1);
    cb->endComputePass();

    if (lights) {
        cb->beginPass(lightRt_.get(), Qt::black, {1.f, 0});
        cb->setViewport(QRhiViewport(0, 0, float(light_->pixelSize().width()), float(light_->pixelSize().height())));
        cb->setGraphicsPipeline(lightUp_.get());
        cb->setShaderResources(lightSrb_.get());
        cb->draw(3);
        cb->endPass();
    }
    cb->beginPass(accumRt_.get(), Qt::black, {1.f, 0});
    cb->setViewport(QRhiViewport(0, 0, w, h));
    cb->setGraphicsPipeline(fade_.get());
    cb->setBlendConstants(QColor::fromRgbF(decay, decay, decay, decay));
    cb->setShaderResources();
    cb->draw(3);
    // First how far away the subject is (nothing to see), then every particle that is not behind it.
    auto particles = [&](QRhiGraphicsPipeline* how, QRhiBuffer* which, quint32 command) {
        const QRhiCommandBuffer::VertexInput input(which, 0);
        cb->setGraphicsPipeline(how);
        cb->setShaderResources(drawSrb_.get());
        cb->setVertexInput(0, 1, &input);
        cb->drawIndirect(many_.get(), command * 16, 1);
    };
    particles(mask_.get(), hold_.hide.get(), 1);
    if (lights) { cb->setGraphicsPipeline(lay_.get()); cb->setShaderResources(laySrb_.get()); cb->draw(3); }
    if (lights && look.world > 0.002f && (look.shape == 28 || look.shape == 31 || look.shape == 33)) { cb->setGraphicsPipeline(pane_.get()); cb->setShaderResources(paneSrb_.get()); cb->draw(3); }
    if (sandy) { cb->setGraphicsPipeline(sandP_.get()); cb->setShaderResources(sandSrb_.get()); cb->draw(3); }
    particles(draw_.get(), hold_.dots.get(), 0);
    cb->endPass();

    for (int i = 0; i < 5; ++i) {
        const QSize s = level_[i]->pixelSize();
        cb->beginPass(levelRt_[i].get(), Qt::black, {1.f, 0});
        cb->setViewport(QRhiViewport(0, 0, float(s.width()), float(s.height())));
        cb->setGraphicsPipeline(down_.get());
        cb->setShaderResources(downSrb_[i].get());
        cb->draw(3);
        if (i == 0 && solid_.on()) { cb->setGraphicsPipeline(also_.get()); cb->setShaderResources(alsoSrb_.get()); cb->draw(3); }
        cb->endPass();
    }

    cb->beginPass(glowRt_.get(), Qt::black, {1.f, 0});
    cb->setViewport(QRhiViewport(0, 0, float(glow_->pixelSize().width()), float(glow_->pixelSize().height())));
    cb->setGraphicsPipeline(sum_.get());
    cb->setShaderResources(glowSrb_.get());
    cb->draw(3);
    cb->endPass();

    QRhiResourceUpdateBatch* fu = nullptr;
    if (bird && look.film > 0.001f) phoenix_.prepare(cb, fu, look.filmAt, look.filmFade, output_, look.film);
    else if (whirl && look.film > 0.001f) goBack_.prepare(cb, fu, look.filmAt, look.filmFade, output_, look.film);
    else if (egg && look.film > 0.001f) film_.prepare(cb, fu, look.filmAt, look.filmFade, output_, look.film);
    else if (filmOk_ && filmWanted_) film_.bake(cb, fu); // its clouds, a little at a time from the start, so they are there when the song is (about 3 s)
    if (domed) dome.prepare(cb, fu, *look.domeShot, output_, look.domeOn);
    if (fu) cb->resourceUpdate(fu);
    cb->beginPass(target, Qt::black, {1.f, 0});
    cb->setViewport(QRhiViewport(0, 0, float(out_.width()), float(out_.height())));
    cb->setGraphicsPipeline(final_.get());
    cb->setShaderResources(finalSrb_.get());
    cb->draw(3);
    if (egg && look.film > 0.001f) { if (bird) phoenix_.draw(cb); else if (whirl) goBack_.draw(cb); else film_.draw(cb); }
    if (domed) dome.draw(cb);
    if (over) over->draw(cb);
    cb->endPass();
}
