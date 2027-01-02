#include "Calm.h"
#include <QColor>
#include <QFile>

namespace { QShader shader(const char* name) { QFile f(QStringLiteral(":/shaders/%1.qsb").arg(QLatin1String(name))); return f.open(QIODevice::ReadOnly) ? QShader::fromSerialized(f.readAll()) : QShader(); } }

void Calm::drop() { last_.reset(); sumUp_.reset(); for (int k = 0; k < 2; ++k) { sumSrb_[k].reset(); lastSrb_[k].reset(); sumRt_[k].reset(); sum_[k].reset(); } sumPass_.reset(); fullRt_.reset(); full_.reset(); numbers_.reset(); smooth_.reset(); fresh_ = true; }

QRhiRenderTarget* Calm::begin(QRhi* rhi, QRhiRenderPassDescriptor* pass, QRhiRenderTarget* target)
{
    if (target->resourceType() != QRhiResource::TextureRenderTarget) return nullptr;
    const auto how = static_cast<QRhiTextureRenderTarget*>(target)->description();
    if (how.cbeginColorAttachments() == how.cendColorAttachments() || !how.cbeginColorAttachments()->texture()) return nullptr;
    const QRhiTexture::Format format = how.cbeginColorAttachments()->texture()->format(); const QSize size = target->pixelSize();
    if (full_ && full_->pixelSize() == size && full_->format() == format) return fullRt_.get();
    drop();
    full_.reset(rhi->newTexture(format, size, 1, QRhiTexture::RenderTarget)); if (!full_->create()) { drop(); return nullptr; }
    fullRt_.reset(rhi->newTextureRenderTarget({QRhiColorAttachment(full_.get())})); fullRt_->setRenderPassDescriptor(pass); if (!fullRt_->create()) { drop(); return nullptr; }
    for (int k = 0; k < 2; ++k) {
        sum_[k].reset(rhi->newTexture(QRhiTexture::RGBA16F, QSize(6, 4), 1, QRhiTexture::RenderTarget)); sum_[k]->create();
        sumRt_[k].reset(rhi->newTextureRenderTarget({QRhiColorAttachment(sum_[k].get())})); if (!k) sumPass_.reset(sumRt_[0]->newCompatibleRenderPassDescriptor()); sumRt_[k]->setRenderPassDescriptor(sumPass_.get()); sumRt_[k]->create();
    }
    numbers_.reset(rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, 16)); numbers_->create();
    smooth_.reset(rhi->newSampler(QRhiSampler::Linear, QRhiSampler::Linear, QRhiSampler::None, QRhiSampler::ClampToEdge, QRhiSampler::ClampToEdge)); smooth_->create();
    using B = QRhiShaderResourceBinding;
    auto bound = [&](Own<QRhiShaderResourceBindings>& to, QRhiTexture* other) { to.reset(rhi->newShaderResourceBindings()); to->setBindings({B::uniformBuffer(0, B::FragmentStage, numbers_.get()), B::sampledTexture(1, B::FragmentStage, full_.get(), smooth_.get()), B::sampledTexture(2, B::FragmentStage, other, smooth_.get())}); to->create(); };
    for (int k = 0; k < 2; ++k) { bound(sumSrb_[k], sum_[1 - k].get()); bound(lastSrb_[k], sum_[k].get()); }
    auto made = [&](Own<QRhiGraphicsPipeline>& to, const char* frag, QRhiShaderResourceBindings* srb, QRhiRenderPassDescriptor* rp) {
        to.reset(rhi->newGraphicsPipeline()); to->setShaderStages({{QRhiShaderStage::Vertex, shader("full.vert")}, {QRhiShaderStage::Fragment, shader(frag)}}); to->setVertexInputLayout({}); to->setShaderResourceBindings(srb); to->setRenderPassDescriptor(rp); return to->create(); };
    if (!made(sumUp_, "calm_sum.frag", sumSrb_[0].get(), sumPass_.get()) || !made(last_, "calm.frag", lastSrb_[0].get(), pass)) { drop(); return nullptr; }
    return fullRt_.get();
}

void Calm::end(QRhiCommandBuffer* cb, QRhiRenderTarget* target, float dt, bool linear, float white)
{
    QRhiResourceUpdateBatch* u = target->rhi()->nextResourceUpdateBatch();
    const float n[4] = {dt, linear ? 1.f : 0.f, white, fresh_ ? 1.f : 0.f}; fresh_ = false;
    u->updateDynamicBuffer(numbers_.get(), 0, 16, n);
    turn_ ^= 1;
    cb->beginPass(sumRt_[turn_].get(), Qt::black, {1.f, 0}, u);
    cb->setGraphicsPipeline(sumUp_.get()); cb->setViewport(QRhiViewport(0, 0, 6, 4)); cb->setShaderResources(sumSrb_[turn_].get()); cb->draw(3);
    cb->endPass();
    const QSize s = target->pixelSize();
    cb->beginPass(target, Qt::black, {1.f, 0});
    cb->setGraphicsPipeline(last_.get()); cb->setViewport(QRhiViewport(0, 0, float(s.width()), float(s.height()))); cb->setShaderResources(lastSrb_[turn_].get()); cb->draw(3);
    cb->endPass();
}
