#pragma once
#include "Screen.h"
#include "SongSound.h"
#include <QSize>
#include <QString>
#include <array>
#include <future>
#include <map>
#include <memory>
#include <rhi/qrhi.h>
#include <vector>

// The third easter egg: "Go Back" (John Summit, Sub Focus, Julia Church) as shown at the Sphere. A slab with a cloth of black and white
// squares on top; the cloth is twisted into a whirl, the whole sky falls into its hole, and at the drop everything flies out again.
// Nothing is simulated from picture to picture: where the cloth and each grain are follows from the second alone, so any second can be
// drawn by itself. How it all moves: egg/goback/show.txt.
class GoBack {
public:
    bool load(const QString& folder);
    bool loaded() const { return !track_.empty(); }
    bool init(QRhi* rhi, QRhiRenderPassDescriptor* finalPass);
    void resize(const QSize& inner, const QSize& out);
    void setFinalPass(QRhiRenderPassDescriptor* pass) { finalPass_ = pass; hdrRt_.reset(); }
    // As Phoenix::prepare and draw. t: seconds of the official recording (the slab begins to rise at -0.6, the drop is at 72.65), or with bySong those of the song.
    void prepare(QRhiCommandBuffer* cb, QRhiResourceUpdateBatch*& u, double t, float fade, const Output& out, float alpha);
    void draw(QRhiCommandBuffer* cb);
    void setSamples(int n) { if (n != wanted_) { wanted_ = n; hdrRt_.reset(); } }
    void setShare(float s) { share_ = s; } // of the grains
    bool bySong = false;
    const SongSound& song() const { return song_; }
    double showAt(double song) const { return at("song", song); }
    bool waits = false; // pictures for checking: wait for the sky
    double shutter = 1 / 48.0;
    std::map<QString, double> hold; // tests: a track kept at one number
    QString error;

private:
    template <class T> using Own = std::unique_ptr<T>;
    struct Key { double t, v, slope; };
    double at(const char* name, double t) const;
    struct State { double t, yaw, pull; std::array<float, 16> vp; };
    void camera(double t, float* vp, float* rest, bool out = false) const; // out: after a burst // rest: eye, X, Y, Z (16 numbers)
    void shape(double t, float* row) const; void bricks(double t, const float* cloth, float* row) const;              // one row of the table
    bool make();
    std::map<QString, std::vector<Key>> track_;
    SongSound song_;
    QRhi* rhi_ = nullptr;
    QRhiRenderPassDescriptor* finalPass_ = nullptr;
    QSize inner_, out_, pic_;
    int wanted_ = 0;
    float share_ = 1;
    bool uploaded_ = false, drawn_ = false, skyThere_ = false;
    std::future<std::vector<unsigned short>> web_, air_;
    Own<QRhiBuffer> u_, index_, finalU_, sum_;
    std::vector<Own<QRhiBuffer>> downU_, upU_;
    Own<QRhiSampler> linear_, near_, round_, mips_;
    Own<QRhiTexture> table_, waves_, webT_, airT_, scene_, deep_, grains_, hdr_;
    Own<QRhiRenderBuffer> manyC_, manyD_, depth_;
    std::vector<Own<QRhiTexture>> mip_;
    Own<QRhiTextureRenderTarget> wavesRt_, sceneRt_, hdrRt_;
    std::vector<Own<QRhiTextureRenderTarget>> mipRt_;
    Own<QRhiRenderPassDescriptor> wavesRp_, sceneRp_, hdrRp_, mipRp_;
    Own<QRhiShaderResourceBindings> waveSrb_, skySrb_, clothSrb_, grainSrb_, sumSrb_, mixSrb_, finalSrb_;
    std::vector<Own<QRhiShaderResourceBindings>> downSrb_, upSrb_;
    Own<QRhiGraphicsPipeline> waveP_, skyP_, clothP_, sideP_, mixP_, downP_, upP_, finalP_;
    Own<QRhiComputePipeline> grainC_, sumC_;
};
