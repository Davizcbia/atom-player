#pragma once
#include "Conductor.h"
#include "Cover.h"
#include "Screen.h"
#include "Solid.h"
#include <QMatrix4x4>
#include <QSize>
#include <memory>
#include <rhi/qrhi.h>
#include <vector>

// The particles on the graphics card: moved by a compute shader, drawn as light into a picture that
// keeps a little of the last one (trails), then given a glow and shown.
class Stage;
// Something laid over the finished picture (the side bar).
struct Over {
    virtual ~Over() = default;
    virtual void upload(QRhiResourceUpdateBatch* u, const Stage& stage, const QSize& pixels) = 0;
    virtual void draw(QRhiCommandBuffer* cb) = 0;
};

class Stage {
public:
    bool init(QRhi* rhi, QRhiRenderPassDescriptor* finalPass, int count);
    void resize(const QSize& pixels);
    void setScale(float s); // the picture is worked out this much smaller and drawn up to the window
    void setShare(float s) { share_ = std::clamp(s, 0.1f, 1.f); } // only so many of the particles, each as much brighter
    void setOutput(const Output& o) { output_ = o; } // what the target takes
    const Output& output() const { return output_; }
    QRhiTexture* blurred(int k) const { return level_[k].get(); }
    QRhiSampler* sampler() const { return sampler_.get(); }
    int made() const { return made_; } // changes when blurred() are others
    void setCover(const CoverData& cover); // particles fly from the old cover to this one
    void setLogos(const std::vector<Logo>& logos); // only the marks, while everything goes on
    void setSigns(const Signs& signs) { solid_.setSigns(signs.sheet); }
    void frame(QRhiCommandBuffer* cb, QRhiRenderTarget* target, const Look& look, float dt, Over* over = nullptr);
    int count() const { return count_; }
    QString error;

private:
    template <class T> using Own = std::unique_ptr<T>;
    QRhi* rhi_ = nullptr;
    QRhiRenderPassDescriptor* finalPass_ = nullptr;
    int count_ = 0;
    QSize size_, out_;
    float scale_ = 1, share_ = 1;
    Output output_;
    int made_ = 0;
    double time_ = 0;
    quint32 frames_ = 0;
    bool fresh_ = true;

    Own<QRhiBuffer> particles_, home_[2], dots_, hide_, many_, simU_, drawU_, screenU_, finalU_; // many_: how many dots_ and hide_ hold
    Own<QRhiShaderResourceBindings> simSrb_, paintSrb_, drawSrb_, fadeSrb_, downSrb_[5], glowSrb_, finalSrb_, alsoSrb_; // alsoSrb_: the solid things, for the glow
    Own<QRhiComputePipeline> sim_, paint_;
    Own<QRhiGraphicsPipeline> draw_, mask_, fade_, down_, also_, sum_, final_;
    Own<QRhiSampler> sampler_;
    Own<QRhiTexture> accum_, level_[5], glow_, body_, logo_;
    Solid solid_;
    // Light that is no particles, drawn half as large and laid behind everything.
    Own<QRhiBuffer> lightU_, layU_;
    Own<QRhiTexture> light_;
    Own<QRhiTextureRenderTarget> lightRt_;
    Own<QRhiShaderResourceBindings> lightSrb_, laySrb_, paneSrb_;
    Own<QRhiGraphicsPipeline> lightUp_, lay_, pane_; // pane_: sharp lines and glass, see pane.frag
    bool lightData(const Look& look, const QMatrix4x4& whole, const QMatrix4x4& view, const QVector3D& eye, float* to) const; // false: there is none
    void bindSolid();
    Own<QRhiRenderBuffer> depth_;
    Own<QRhiTextureRenderTarget> accumRt_, levelRt_[5], glowRt_;
    Own<QRhiRenderPassDescriptor> accumPass_, levelPass_;

    std::vector<float> pending_, pendingBody_, pendingLogo_;
    std::vector<Logo> logos_; // Look::markPick says which
    int logoNow_ = -1;
    float aspect_ = 1, logoTall_ = 0.3f;
    bool hasLogo_ = false;
    QVector3D centre_, reach_;
    bool havePending_ = false, haveLogo_ = false, first_ = true;
    int to_ = 0;          // which home buffer is the cover now
    float mix_ = 0;       // 0: home_[0], 1: home_[1]
    float gainOf_[2] = {1, 1};
};
