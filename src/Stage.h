#pragma once
#include "Calm.h"
#include "Conductor.h"
#include "Cover.h"
#include "Screen.h"
#include "Solid.h"
#include "Film.h"
#include "Dome.h"
#include "GoBack.h"
#include "Phoenix.h"
#include <QImage>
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
    void setScale(float s); // the picture is worked out this much smaller, or larger, than the window (0.25 .. 1.5)
    void setShare(float s) { share_ = std::clamp(s, 0.02f, 1.f); } // only so many of the particles, each as much brighter
    void setDim(float d) { dim_ = d; } // a scene that gets brighter the more particles there are is turned down by so much
    void setSmooth(int samples) { solid_.setSamples(samples); phoenix_.setSamples(samples); goBack_.setSamples(samples); dome.setSamples(samples); } // anti-aliasing (MSAA) of what is solid; 1: none
    void setEmbers(float share) { phoenix_.setShare(share); goBack_.setShare(share); } // the phoenix's grains of light, and Go Back's
    std::vector<int> smooths() const; // what the card can do: 1, 2, 4, 8
    // Another number of particles. The new ones are made ready bit by bit while the old go on; then, at a moment that suits
    // (nextReady), takeNext() puts them in place of the old.
    bool setNext(CoverData cover); // cover: made for the new number. False: no room on the card.
    bool hasNext() const { return coming_.count > 0; }
    bool nextReady() const { return coming_.count > 0 && comingSent_ >= size_t(coming_.count) * 32; }
    void takeNext();
    void nextMarks(const std::vector<Logo>& logos, const Signs& signs) { if (hasNext()) { comingCover_.logos = logos; comingCover_.signs = signs; } }
    void dropNext() { coming_ = {}; comingCover_ = {}; }
    void setOutput(const Output& o) { output_ = o; } // what the target takes
    const Output& output() const { return output_; }
    QRhiTexture* blurred(int k) const { return level_[k].get(); }
    QRhiSampler* sampler() const { return sampler_.get(); }
    int made() const { return made_; } // changes when blurred() are others
    void setCover(CoverData cover); // particles fly from the old cover to this one
    void setLogos(const std::vector<Logo>& logos); // only the marks, while everything goes on
    void setSigns(const Signs& signs) { solid_.setSigns(signs.sheet); }
    // The easter egg's earth and moon (pane.frag): rgb the earth by day, a its clouds; rgb the moon, a how high its ground is.
    void setWorlds(const QImage& earth, const QImage& moon) { pendingEarth_ = earth; pendingMoon_ = moon; }
    bool hasWorlds() const { return worlds_; }
    // The first easter egg takes its timing from egg/comerunnin.bin.
    bool useFilm(const QString& path, bool quick);
    bool hasFilm() const { return filmOk_; }
    const Film& film() const { return film_; }
    // The second easter egg (Phoenix.h): the folder egg/phoenix. False: there is none.
    bool usePhoenix(const QString& folder, bool quick);
    const Phoenix& phoenix() const { return phoenix_; }
    void setRounds(Discs::Source s) { phoenix_.discs.tell(std::move(s)); } // what its round pictures may show; worked on only while it is on
    bool useGoBack(const QString& folder, bool quick); // the third (GoBack.h): egg/goback
    const GoBack& goBack() const { return goBack_; }
    Dome dome; // the places after the Sphere shows; set up by main.cpp (useDome)
    bool useDome(bool quick);
    // The start (sand.glsl): st is its time, shape how far what lies under the sand shows, seen how much of it is there yet.
    void setSand(bool on, float st = 0, float shape = 0, float seen = 1) { sand_[0] = on ? 1.f : 0.f; sand_[1] = st; sand_[2] = shape; sand_[3] = seen; }
    void frame(QRhiCommandBuffer* cb, QRhiRenderTarget* target, const Look& look, float dt, Over* over = nullptr);
    void expectFilm() { filmWanted_ = true; } // the first easter egg may come: its planet (350 MB) is made ready, a little at a time. Until then nobody has to carry it
    void setCalm(bool on) { if (on != calmly_) { calmly_ = on; if (!on) calm_.drop(); } } // fewer flashes (Calm.h)
    int count() const { return hold_.count; }
    QString error;

private:
    template <class T> using Own = std::unique_ptr<T>;
    QRhi* rhi_ = nullptr;
    QRhiRenderPassDescriptor* finalPass_ = nullptr;
    // Everything whose size goes with the number of particles.
    struct Hold {
        int count = 0;
        Own<QRhiBuffer> particles, home[2], dots, hide;
        Own<QRhiShaderResourceBindings> sim, paint;
    };
    bool make(Hold& h, int count);
    Hold hold_, coming_;
    CoverData comingCover_;
    size_t comingSent_ = 0, sent_ = 0; // bytes of the homes that are on the card
    bool scatter_ = false;             // the particles are new ones: start.comp
    Own<QRhiBuffer> startU_;
    Own<QRhiShaderResourceBindings> startSrb_;
    Own<QRhiComputePipeline> start_;
    void take(const CoverData& cover, int into);
    QSize size_, out_;
    float scale_ = 1, share_ = 1, dim_ = 1;
    Output output_;
    int made_ = 0;
    double time_ = 0;
    quint32 frames_ = 0;
    bool fresh_ = true;

    Own<QRhiBuffer> many_, simU_, drawU_, screenU_, finalU_; // many_: how many Hold::dots and Hold::hide hold
    Own<QRhiShaderResourceBindings> drawSrb_, fadeSrb_, downSrb_[5], glowSrb_, finalSrb_, alsoSrb_; // alsoSrb_: the solid things, for the glow
    Own<QRhiComputePipeline> sim_, paint_;
    Calm calm_; bool calmly_ = false, filmWanted_ = false;
    void show(QRhiCommandBuffer* cb, QRhiRenderTarget* target, const Look& look, float dt, Over* over);
    Own<QRhiGraphicsPipeline> draw_, mask_, fade_, down_, also_, sum_, final_;
    Own<QRhiSampler> sampler_;
    Own<QRhiTexture> accum_, level_[5], glow_, body_, logo_;
    Solid solid_;
    Film film_;
    bool filmOk_ = false;
    Phoenix phoenix_;
    bool phoenixOk_ = false;
    GoBack goBack_;
    bool goBackOk_ = false;
    // Light that is no particles, drawn half as large and laid behind everything.
    Own<QRhiBuffer> lightU_, layU_;
    Own<QRhiTexture> light_;
    Own<QRhiTextureRenderTarget> lightRt_;
    Own<QRhiShaderResourceBindings> lightSrb_, laySrb_, paneSrb_;
    Own<QRhiTexture> earth_, moon_; // a single dark point each until setWorlds
    Own<QRhiSampler> around_;       // goes round from east to west
    QImage pendingEarth_, pendingMoon_;
    bool worlds_ = false;
    float sand_[4] = {0, 0, 0, 0}, markOf_[2] = {0, 0}, air_ = 0; // markOf_: is that cover the program's own mark; air_: see sandTrickle
    Own<QRhiBuffer> sandU_;
    Own<QRhiShaderResourceBindings> sandSrb_;
    Own<QRhiGraphicsPipeline> sandP_;
    void bindPane();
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
    bool havePending_ = false, haveBody_ = false, haveLogo_ = false, first_ = true;
    int to_ = 0;          // which home buffer is the cover now
    float mix_ = 0;       // 0: home_[0], 1: home_[1]
    float gainOf_[2] = {1, 1}, plainOf_[2] = {1, 1};
};
