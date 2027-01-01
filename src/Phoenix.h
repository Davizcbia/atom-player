#pragma once
#include "Bird.h"
#include "Dawn.h"
#include "Discs.h"
#include "Embers.h"
#include "Figures.h"
#include "Sculpt.h"
#include "Screen.h"
#include "SongSound.h"
#include <array>
#include <cstdint>
#include <QSize>
#include <QString>
#include <future>
#include <memory>
#include <rhi/qrhi.h>
#include <vector>

// The second easter egg: the phoenix of the end of ILLENIUM's Sphere show (Good Things Fall Apart). The bird is a model of some
// thousand feathers; the fire it leaves behind are the embers (Embers.h), the sculptures it passes are clouds (Sculpt.h). How it flew: egg/phoenix/flight.txt.
class Phoenix {
public:
    bool load(const QString& folder); // only the flight; the pictures when they are first needed
    bool loaded() const { return !table_.empty(); }
    bool init(QRhi* rhi, QRhiRenderPassDescriptor* finalPass);
    void resize(const QSize& inner, const QSize& out);
    void setFinalPass(QRhiRenderPassDescriptor* pass) { finalPass_ = pass; hdrRt_.reset(); } // all of it is made again when it is needed
    // As Film::prepare and draw: t is the second of the recording (Sphere Finale.mov); before it the song's own first part.
    void prepare(QRhiCommandBuffer* cb, QRhiResourceUpdateBatch*& u, double t, float fade, const Output& out, float alpha);
    void draw(QRhiCommandBuffer* cb);
    const SongSound& song(int which) const { return song_[which == 2]; } // 1, 2 as Conductor::eggSong
    void setSamples(int n) { if (n != wanted_) { wanted_ = n; hdrRt_.reset(); } } // anti-aliasing: 1, 2, 4, 8 (as far as the card can); 0: 4, or 2 for a very large picture
    void setShare(float s) { embers_.share = s; }                                 // how many of the grains of light
    bool waits = false; // pictures for checking: wait for the files instead of drawing without them
    Discs discs;        // the round pictures that float past
    QString error;

private:
    template <class T> using Own = std::unique_ptr<T>;
    struct Row { double t, v[13]; };
    struct Statue { QString name; bool front; std::vector<std::array<double, 6>> key; };
    void makeTable();
    bool pictures(QRhiResourceUpdateBatch* u);
    std::array<double, 13> flightAt(double t) const;
    std::array<double, 3> lookAt(double t) const; // the middle and width of what is seen

    SongSound song_[2];
    QString folder_;
    std::vector<Row> rows_;
    std::vector<double> down_;
    std::vector<std::array<double, 6>> swept_; // how far the right wing is swept forward of the left one: t, arm, hand
    std::vector<std::array<double, 8>> heads_;
    std::vector<std::array<double, 12>> legs_; // how its legs hang before it flies: t, its left one (forward, aside, knee, toes), its right one, the tail (aside, up, the fan)
    std::vector<std::array<double, 6>> wings_; // where the angles of its wings are known: t, arm, hand, bend, twist, glide
    std::vector<std::array<double, 6>> each_;  // and how the two differ (right less left: arm, hand), how far both are swept (arm, hand)
    std::vector<std::array<double, 4>> air_; // from .. to: the slope the light goes off at, where it is not the bird's own
    std::vector<Statue> statue_;
    std::vector<std::array<double, 4>> look_; // our camera: second, middle, width
    std::vector<float> table_; // 6 x 4 numbers for each sixtieth of a second from kFrom on
    struct Head { std::array<double, 4> turned; double nod, rise; };
    std::array<double, 7> holds(double t) const; // H in flight.txt: yaw, down, rolled, how large, moved aside and up, how large its beak
    Head headAt(double t, const std::array<double, 4>& body) const; // how it holds its head, against how its body lies
    static std::array<double, 5> eyeWay(double t);
    Embers embers_;
    Own<QRhiTexture> far_;                // how far away the bird is, for the embers behind it
    Own<QRhiRenderBuffer> farDepth_;
    Own<QRhiTextureRenderTarget> farRt_;
    Own<QRhiRenderPassDescriptor> farRp_;
    Own<QRhiGraphicsPipeline> farP_[2];
    Bird bird_;
    Dawn dawn_;
    std::future<std::array<Figures::Mesh, 2>> bodies_; // the two, and the one of light
    bool bodiesThere_ = false;
    std::vector<std::future<Sculpt>> coming_; // one after another; each is given to the graphics card when it is ready
    std::vector<std::array<float, 6>> block_; // the sculptures' corners
    // A sculpture as it was measured (tools/phoenixfit/scan.py): the relief and thickness of it, and a coarse grid of how far two lamps reach.
    struct Relief { int which = 0, w = 0, h = 0, gw = 0, gh = 0; float f[17] = {}, lo = 0, hi = 0; float when = 0; std::vector<uint16_t> at; std::vector<uint8_t> lamps, hold; };
    struct Scan {
        int which = 0, h = 1; float aspect = 1, lo = 0, hi = 0, f[17] = {}; Own<QRhiTexture> pic, lamps; Own<QRhiBuffer> u; Own<QRhiShaderResourceBindings> srb; float on = 0, when = 0; };
    static std::vector<Relief> readScans(const QString& folder);
    std::future<std::vector<Relief>> reading_;
    std::vector<Relief> read_; // read, and not yet given to the graphics card: one in a picture
    std::vector<Scan> scans_;
    // A nebula as a real cloud: a block of cells worked out beforehand (tools/nebula/cloud), each with how far the skin is, how much of either light gets there, how frayed it is.
    struct Block { int which = 0, n[3] = {}, dw = 0, dh = 0; float lo[3] = {}, hi[3] = {}, look[4] = {}; std::vector<uchar> at; std::vector<uint16_t> deep; }; // deep: how far away each of its places really stands (tools/nebula/cloud/deep.py)
    struct Volume { int which = 0, high = 0; double until = 0; float when = 0, aspect = 1, cell = 0, lo[3] = {}, hi[3] = {}, look[4] = {}, all[6] = {}, on = 0; void stood(double* c, double* grow) const; Own<QRhiTexture> pic, deep; Own<QRhiBuffer> u; Own<QRhiShaderResourceBindings> srb; };
    struct Blocks { std::vector<Block> all; std::vector<uchar> puffs, billows, plumes; int pw = 0, ph = 0; }; // plumes: the strands of the fifth one (tools/nebula/cloud/plumes.py)
    static Blocks readBlocks(const QString& folder);
    std::future<Blocks> blocksComing_;
    Blocks blocks_;
    std::vector<Volume> volumes_;
    Own<QRhiTexture> puffs_, billows_, plumes_;
    Own<QRhiSampler> tiled_;
    // One that turns while we fly past: measured at several seconds, with the way every place takes from each to the next (tools/phoenixfit/looks.py).
    struct Look { double t = 0; float box[4] = {}, to[6] = {1, 0, 0, 0, 1, 0}; int w = 0, h = 0; std::vector<uint16_t> at, way; };
    struct Turn { int which = 0; float when[3] = {}; std::vector<std::array<double, 6>> before; std::vector<Look> look; };
    struct Turning { Turn d; std::vector<Own<QRhiTexture>> pic, way; std::vector<Own<QRhiShaderResourceBindings>> srb; Own<QRhiBuffer> u; int now = 0; bool ready = false; };
    static std::vector<Turn> readTurns(const QString& folder);
    std::future<std::vector<Turn>> turnsComing_;
    std::vector<Turning> turns_;
    static constexpr int kWay = 48; // places across and down that know their way
    unsigned turning_ = 0; // one bit for each of these
    unsigned scanned_ = 0; // one bit for each sculpture there is a measured one of
    int state_ = 0; // of the pictures: 0 not asked for, 1 being read, 2 there, 3 failed

    QRhi* rhi_ = nullptr;
    QRhiRenderPassDescriptor* finalPass_ = nullptr;
    QSize inner_, out_;
    bool uploaded_ = false, drawn_ = false;
    int wanted_ = 0;
    std::vector<Own<QRhiBuffer>> wispB_;           // their threads
    std::vector<std::array<quint32, 2>> wispN_;    // how many lie behind the cloud, how many there are
    Own<QRhiBuffer> plumeB_, dawnU_[2], bodyB_[2], bodyI_[2], beforeB_;
    quint32 bodyN_[2] = {};
    // The clouds of the sky stand still: drawn once for a size and a camera, then only laid under the stars.
    Own<QRhiTexture> heaven_;
    Own<QRhiTextureRenderTarget> heavenRt_;
    Own<QRhiRenderPassDescriptor> heavenRp_;
    Own<QRhiShaderResourceBindings> skySrb_;
    Own<QRhiGraphicsPipeline> heavenP_;
    std::array<double, 5> heavenFor_{};
    Own<QRhiShaderResourceBindings> dawnSrb_, bodySrb_[2];
    Own<QRhiGraphicsPipeline> plumeP_, strandP_, ribbonP_, bodyP_, lightP_;
    Own<QRhiBuffer> u_, cutU_[2], featherB_, featherI_, skinB_, skinI_, finalU_, eyeU_;
    std::vector<Own<QRhiBuffer>> downU_, upU_;
    Own<QRhiTexture> pose_, hdr_, cloud_, noise_;
    std::vector<Own<QRhiTexture>> pic_, mip_;
    Own<QRhiRenderBuffer> many_, depth_;
    Own<QRhiSampler> linear_, mips_, near_, round_;
    Own<QRhiTextureRenderTarget> hdrRt_, cloudRt_;
    // The bird alone with its edges smoothed, everything else once for each pixel: the same picture, but the sky, the clouds and the fire need not be written eight times
    Own<QRhiTexture> bird1_;
    Own<QRhiTextureRenderTarget> birdRt_, flatRt_;
    Own<QRhiRenderPassDescriptor> flatRp_;
    Own<QRhiShaderResourceBindings> overSrb_;
    Own<QRhiGraphicsPipeline> skyFlat_, layFlat_, overP_, featherZ_, featherOnce_;
    std::vector<Own<QRhiTextureRenderTarget>> mipRt_;
    Own<QRhiRenderPassDescriptor> hdrRp_, mipRp_, cloudRp_;
    Own<QRhiShaderResourceBindings> laySrb_, roughSrb_, flySrb_, finalSrb_, eyeSrb_;
    std::vector<Own<QRhiShaderResourceBindings>> cutSrb_, downSrb_, upSrb_;
    Own<QRhiShaderResourceBindings> turnSrb_;
    Own<QRhiGraphicsPipeline> skyP_, cutP_, scanP_, volumeP_, turnP_, wispP_, layP_, featherP_, skinP_, eyeP_, downP_, upP_, finalP_;
};
