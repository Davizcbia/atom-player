#pragma once
#include <memory>
#include <rhi/qrhi.h>

// "Fewer flashes", over everything that is shown: scenes, easter eggs, the side bar. The picture is made into a texture first; how bright each part of it is may only rise slowly
// (shaders/calm_sum.frag), so what would flash is turned down to a quiver. Off, nothing of this exists and the picture goes straight to the screen.
class Calm {
public:
    QRhiRenderTarget* begin(QRhi* rhi, QRhiRenderPassDescriptor* pass, QRhiRenderTarget* target); // what to draw into instead; null: it cannot be had
    void end(QRhiCommandBuffer* cb, QRhiRenderTarget* target, float dt, bool linear, float white);
    void drop();
private:
    template <class T> using Own = std::unique_ptr<T>;
    Own<QRhiTexture> full_, sum_[2];
    Own<QRhiTextureRenderTarget> fullRt_, sumRt_[2];
    Own<QRhiRenderPassDescriptor> sumPass_;
    Own<QRhiBuffer> numbers_;
    Own<QRhiSampler> smooth_;
    Own<QRhiShaderResourceBindings> sumSrb_[2], lastSrb_[2];
    Own<QRhiGraphicsPipeline> sumUp_, last_;
    int turn_ = 0;
    bool fresh_ = true;
};
