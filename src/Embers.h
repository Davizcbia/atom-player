#pragma once
#include <QSize>
#include <QString>
#include <array>
#include <future>
#include <memory>
#include <rhi/qrhi.h>
#include <vector>

// The phoenix's embers: some million grains of fire that its feathers shed and the air carries off (shaders/em*). They are not simulated from picture
// to picture: where a grain is follows from when and where it was let go, so any second of the song can be drawn on its own.
class Embers {
public:
    // One row of the flight's file: what is shed when, and how the air moves it. The numbers in the order of `Name`.
    enum Name { Amount, Faces, Tips, Tail, Loose, Broad, Fine, Size, Drag, Take, Throw, Rise, Short, Long, Grain, Uneven, Heat, Veil, From, Flicker, Wild, Blur, Swirl, Haze, Many };
    struct Row { double t; std::array<float, Many> v; };
    std::vector<Row> rows;
    float share = 1; // of the grains drawn (0 .. 1): for slow cards

    void load();     // makes the air's eddies, on a thread
    bool init(QRhi* rhi, QRhiBuffer* phoenix, QRhiTexture* pose, QRhiSampler* near);
    bool resize(const QSize& inner, QRhiTexture* deep); // deep: how far away the bird is
    void run(QRhiCommandBuffer* cb, QRhiResourceUpdateBatch*& u, double t, bool fire); // works out the stars and, if there is fire, the embers
    QRhiTexture* stars() const { return night_.get(); }
    bool prepare(QRhiRenderPassDescriptor* pass, int samples, QRhiRenderPassDescriptor* flat = nullptr);              // for draw()
    void draw(QRhiCommandBuffer* cb, bool flat = false);
    bool waits = false; // pictures for checking: wait for the eddies
    QString error;

private:
    template <class T> using Own = std::unique_ptr<T>;
    std::array<float, Many> at(double t) const;
    QRhi* rhi_ = nullptr;
    QRhiBuffer* phoenix_ = nullptr;
    QRhiTexture *pose_ = nullptr;
    QRhiSampler* near_ = nullptr;
    QSize inner_, pic_;
    std::future<std::vector<unsigned>> eddies_;
    Own<QRhiBuffer> u_, way_, sum_;
    Own<QRhiTexture> eddy_, picture_, night_;
    Own<QRhiSampler> round_, linear_;
    Own<QRhiShaderResourceBindings> waySrb_, moveSrb_, sumSrb_, airSrb_, starSrb_, nightSrb_;
    Own<QRhiComputePipeline> wayC_, moveC_, sumC_, starC_, nightC_;
    Own<QRhiGraphicsPipeline> airP_, airFlat_;
    bool ready_ = false, asked_ = false;
};
