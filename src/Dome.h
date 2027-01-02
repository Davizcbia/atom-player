#pragma once
#include "DomeShot.h"
#include "Screen.h"
#include <QImage>
#include <QSize>
#include <QString>
#include <array>
#include <future>
#include <memory>
#include <rhi/qrhi.h>
#include <vector>

// Four places after what the Sphere's screen showed (Ray Volpe), measured in recordings: the stone gate, the hall with
// windows overhead, the giant, the name that turns into lightning. Only what was on the screen: no lasers, no lamps of the hall, no smoke of the stage.
// Everything is made of numbers here (Dome.cpp has the outlines) and of grains whose place follows from the moment alone.
// What a song brings along. cover: with who stands on it cut out (alpha is how much of a place is him); name: written in the places, four numbers a grain.
// cover: two pictures side by side: who is in the doorway and in the hall, and who is the giant. shows: 0 the whole cover, 1 who stands on it, 2 the artist's emblem.
// statue: the giant's grains; high, foot: how large his picture is in the place, and where its lower edge.
struct DomeDress { QImage cover; std::vector<float> name, statue; float wide = 6, high = 6, foot = -3.4f; int many = 0, shows = 0; bool sign = false; /* the statue is not the name itself: this may hang over it */ QString note; };

// A song has several names and marks to show: everybody's who made it, a name and an emblem, who stands on the cover. One after the other; what is needed to make each of them (dress()).
struct DomeTurns {
    struct Turn { QImage sign, emblem; QString name; bool mark = false; }; // mark: the emblem stands there, also where the cover has somebody
    QImage cover; std::vector<float> body; int field = 0; bool clear = false;
    std::vector<Turn> list;
    std::shared_ptr<DomeDress> made(size_t k) const;
};

class Dome {
public:
    bool init(QRhi* rhi, QRhiRenderPassDescriptor* finalPass);
    void setFinalPass(QRhiRenderPassDescriptor* pass) { finalPass_ = pass; hdrRt_.reset(); }
    void resize(const QSize& inner, const QSize& out);
    void setSamples(int n) { if (n != wanted_) { wanted_ = n; hdrRt_.reset(); } }
    void load();                              // makes the places on another thread (half a second)
    bool ready(int which) const { return which > 0 && which < DomeShot::Many && there_[size_t(which)]; }
    void step(QRhiResourceUpdateBatch*& u);   // hands them to the card a piece at a time; call it with every picture
    bool all() const { for (int k = 1; k < DomeShot::Many; ++k) if (!there_[size_t(k)]) return false; return true; }
    using Dress = DomeDress;
    static Dress dress(const QImage& cover, const std::vector<float>& body, int field, bool clear, const QString& name, const QImage& sign = {}, const QImage& emblem = {}, bool lettered = false); // any thread. lettered: the name stands there, though the cover has somebody. sign, emblem: the artist's lettering and mark, bright on black; may be missing
    // The name, the mark, who stands there: others come when several made the song, or one has a name and an emblem. While one sees the place the old one goes into dust first.
    void take(Dress d) { dress_ = std::move(d); newDress_ = true; dressing_ = 0; }
    void warm();                              // with every picture while none of the places is seen
    double tookMs = 0; // how long its pictures took to be made, the last time; for checking
    void rest(double dt); // every picture while none of them is seen
    void prepare(QRhiCommandBuffer* cb, QRhiResourceUpdateBatch*& u, const DomeShot& s, const Output& out, float alpha);
    void draw(QRhiCommandBuffer* cb);
    QRhiTexture* picture() const { return hdr_.get(); } // the place as it is, before its glow: light itself
    bool waits = false; // pictures for checking
    QString error;
    struct Vertex { float x, y, z, own[4], u, v; };
    struct Place { std::vector<float> grains; std::vector<Vertex> solid; }; // four numbers a grain; the solid things as triangles
    static Place place(int which);
    static constexpr int kName = 96 * 1024;   // at the end of every place's grains: those of the name

private:
    double idleFor_ = 0; bool resting_ = false;
    template <class T> using Own = std::unique_ptr<T>;
    bool make();
    bool bindPlace(int which);
    bool bindMix(const QSize& past);
    QRhi* rhi_ = nullptr;
    QRhiRenderPassDescriptor* finalPass_ = nullptr;
    QSize inner_, out_, pic_;
    int wanted_ = 0, still_ = 0, warm_ = 0, here_ = 0, passes_ = 0; // passes_: the place that is just coming out of the one in past_; still_: pictures since the size changed; warm_: how many places have their shaders ready
    int unseen_ = 9; float whole_ = 1; bool worn1_ = false; // pictures since one of the places was seen; how much of the name is together; the song's things were put in once
    bool asked_ = false, drawn_ = false, field_ = false, newDress_ = false;
    Dress dress_;
    std::array<std::future<Place>, DomeShot::Many> coming_;
    std::array<Place, DomeShot::Many> got_;
    std::array<size_t, DomeShot::Many> sent_{};
    std::array<bool, DomeShot::Many> there_{};
    std::array<int, DomeShot::Many> grainsOf_{}, solidOf_{};
    std::array<Own<QRhiBuffer>, DomeShot::Many> home_, mesh_;
    std::array<Own<QRhiShaderResourceBindings>, DomeShot::Many> srb_;
    std::array<Own<QRhiComputePipeline>, DomeShot::Many> grain_;
    std::future<std::array<std::vector<unsigned short>, 2>> fields_;
    Own<QRhiBuffer> u_, finalU_, sum_;
    std::vector<Own<QRhiBuffer>> downU_, upU_;
    Own<QRhiSampler> linear_, near_, round_, mips_;
    Own<QRhiTexture> fa_, fb_, cover_, solid_, deep_, grains_, hdr_, past_; // past_: the last picture of the place before; only as large as that when the place has another one to go on in
    Own<QRhiRenderBuffer> manyC_, manyD_, depth_;
    std::vector<Own<QRhiTexture>> mip_;
    Own<QRhiTextureRenderTarget> solidRt_, hdrRt_;
    std::vector<Own<QRhiTextureRenderTarget>> mipRt_;
    Own<QRhiRenderPassDescriptor> solidRp_, hdrRp_, mipRp_;
    Own<QRhiShaderResourceBindings> solidSrb_, sumSrb_, mixSrb_, finalSrb_;
    std::vector<Own<QRhiShaderResourceBindings>> downSrb_, upSrb_;
    Own<QRhiGraphicsPipeline> solidP_, mixP_, downP_, upP_, finalP_;
    Own<QRhiComputePipeline> sumC_;
    float vpWas_[16] = {}, fxWas_[8][4] = {};
    double tWas_ = -1;
    int was_ = 0, dressing_ = 0, first_ = 1;  // dressing_: which place is given the song's name next (0: none yet)
    std::array<float, 4> worn_{6, 6, -3.4f, 0}; // of the dress that is on: wide, high, foot, shows
};
