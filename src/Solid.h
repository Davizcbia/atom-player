#pragma once
#include "Conductor.h"
#include <QImage>
#include <QMatrix4x4>
#include <memory>
#include <rhi/qrhi.h>

// The solid things of the place "screens" (Wall.h), in a picture of their own that is laid over the particles.
// It takes memory on the graphics card only while that place is there.
class Solid {
public:
    bool init(QRhi* rhi);
    void setCover(const QImage& picture);
    void setSigns(const QByteArray& sheet); // see Signs.h
    // Draws everything if look.wall is there (and then takes u). True: picture() is another one than before.
    bool frame(QRhiCommandBuffer* cb, QRhiResourceUpdateBatch*& u, const QSize& size, const Look& look, const QMatrix4x4& camera, const QVector3D& eye, float time);
    QRhiTexture* picture() const { return on_ ? out_.get() : black_.get(); }
    bool on() const { return on_; }
    void setSamples(int n) { if (n != wanted_) { wanted_ = n; if (out_) again_ = true; } } // anti-aliasing: 1, 2, 4, 8 (as far as the card can)

private:
    template <class T> using Own = std::unique_ptr<T>;
    bool build(const QSize& size);
    QRhi* rhi_ = nullptr;
    Own<QRhiTexture> black_, cover_, signs_, many_, out_;
    Own<QRhiRenderBuffer> depth_;
    Own<QRhiTextureRenderTarget> rt_;
    Own<QRhiRenderPassDescriptor> pass_;
    Own<QRhiSampler> sampler_;
    Own<QRhiBuffer> u_, screens_, rocks_, mesh_, index_;
    Own<QRhiShaderResourceBindings> srb_;
    Own<QRhiGraphicsPipeline> room_, screen_, rock_;
    quint32 vertices_ = 0, indices_ = 0; // of one form
    QImage pending_;
    QByteArray pendingSigns_;
    float exposure_ = 1, last_ = 0;
    double idle_ = 0;
    bool on_ = false, fresh_ = true, again_ = false; // again_: its picture has to be made anew
    int wanted_ = 4;
};
