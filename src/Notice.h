#pragma once
#include <QImage>
#include <QPointF>
#include <QSizeF>
#include <QVector3D>
#include <functional>
#include <memory>
#include <rhi/qrhi.h>

// Said once, before anything moves: what flashing light can do, and how much of it is wanted. And for a new person, a beam that looks out from the left edge until the side bar was opened once.
// Both are made of the side bar's beams of light; there is no box and no button. Drawn over everything by the side bar (Panel).
class Notice {
public:
    static constexpr int kVersion = 1; // the warning is shown again when this rises
    std::function<void(int)> chosen;   // 1 fewer flashes, 0 as it is
    void warn() { what_ = Warn; over_ = 0; pick_ = 0; picked_ = -1; dirty_ = true; }
    void hint(bool on, bool silent); // every picture; silent: nothing plays
    bool holds() const { return what_ == Warn && picked_ < 0; } // nothing may move
    bool warning() const { return what_ == Warn; }
    bool on() const { return what_ == Warn || (what_ == Hint && seen_ > 0.001f); }
    void step(double dt, const QSizeF& window, double ratio, const QPointF& mouse, const QVector3D& colour);
    bool press(const QPointF& at);
    void key(int by) { if (holds() && by) pick_ ^= 1; }
    void enter() { if (holds()) choose(pick_); }
    bool init(QRhi* rhi, QRhiRenderPassDescriptor* pass);
    void upload(QRhiResourceUpdateBatch* u, const QSize& pixels, bool linear, float white);
    void draw(QRhiCommandBuffer* cb);
private:
    enum What { None, Warn, Hint };
    void choose(int k);
    void paint();
    double beamAt(int k) const;
    template <class T> using Own = std::unique_ptr<T>;
    int what_ = None, pick_ = 0, picked_ = -1;
    bool dirty_ = true, fresh_ = false, silent_ = false, wanted_ = false;
    double over_ = 0, time_ = 0, ratio_ = 1, long_[2] = {0, 0}, top_ = 0;
    float seen_ = 0;
    QSizeF window_{1600, 900}; QPointF mouse_{-99, -99};
    QVector3D colour_{0.62f, 0.80f, 1.f};
    QImage image_; QRectF box_;
    QRhi* rhi_ = nullptr; QRhiRenderPassDescriptor* pass_ = nullptr; QSize pixels_;
    Own<QRhiBuffer> numbers_; Own<QRhiTexture> words_; Own<QRhiSampler> sampler_; Own<QRhiShaderResourceBindings> srb_; Own<QRhiGraphicsPipeline> pipe_;
};
