#pragma once
#include <array>
#include <future>
#include <map>
#include <memory>
#include <QImage>
#include <QString>
#include <QStringList>
#include <rhi/qrhi.h>
#include <vector>

// The round pictures that float past the phoenix (Phoenix.h). In the show they are the crowd and the players; here they are the listener's own:
// the cover of the song, the covers seen since the program started, the artists' logos, their names and the song's. Where they go: egg/phoenix/discs.txt.
// Nothing is made before the egg is on, and nothing is kept on a disk or asked of the net.
// If egg/phoenix/covers/ is there (in the packages: every cover of ILLENIUM's in the order of release, covers.txt) they show those instead, each once,
// from the first to the last, which is the large one at the end.
class Discs {
public:
    struct Source {
        QImage cover;                // of the song that plays; may be missing
        std::vector<QImage> covers;  // others, the latest first
        std::vector<QImage> marks;   // white where they are, on black (Logo::picture)
        QString title;
        QStringList names;           // of the artists
    };
    bool load(const QString& folder); // egg/phoenix/; false: there are none, and nothing is ever drawn
    void tell(Source s) { source_ = std::move(s); ++told_; }
    bool make(QRhi* rhi, QRhiRenderPassDescriptor* pass, int samples, QRhiRenderPassDescriptor* flat = nullptr); // whenever the picture they are drawn into is made again
    // t: the second of the recording; the size of the picture, how many of its pixels the recording's width takes, the middle of what is seen.
    void update(QRhiResourceUpdateBatch* u, double t, double W, double H, double k, double x, double y);
    void draw(QRhiCommandBuffer* cb, bool flat = false); // behind the bird, before the sky
    void rest(); // the egg is over: lets go of everything but what it was told
    bool waits = false; // for checking: the pictures are made before going on

    // image: every level of it, down to a few points.
    struct Art { QString key, group; std::vector<QImage> image; double late = 0; int kind = 0; }; // late: how much sooner the others are taken; group: the same thing seen in another way
    static std::vector<Art> artsOf(const Source& s); // on any thread

private:
    template <class T> using Own = std::unique_ptr<T>;
    static constexpr int kMost = 6, kKept = 10; // drawn at once, pictures on the card
    struct Key { double p, v[5]; };
    struct Way { std::vector<Key> key; std::array<double, 5> at(double p) const; };
    struct Pass { char way; double start, in0, in1, out0, out1; int look; double seen = -1e9; }; // seen: since when it is drawn, if it comes late (the song was put forward)
    struct Turn { int pass, half; double from, to; int art = -1; }; // one picture of one passage
    struct Unit { Own<QRhiBuffer> u; Own<QRhiShaderResourceBindings> srb; QRhiTexture *a = nullptr, *b = nullptr; bool on = false; };
    struct Pic { int art = -1; Own<QRhiTexture> tex; int size = 0, level = 0, rows = 0; long used = 0; bool whole = false; }; // level, rows: how far it is on the card
    void choose(double t);
    QRhiTexture* picture(QRhiResourceUpdateBatch* u, int art);

    std::vector<QString> wall_;                                // the files of covers.txt; empty: the listener's own
    std::map<int, std::future<std::vector<QImage>>> fetch_;    // read from the disk shortly before they are seen
    void lay();                                                // gives every one of them its turn
    std::map<char, Way> way_;
    std::vector<Pass> pass_;
    std::vector<Turn> turn_; // in the order they begin
    size_t given_ = 0;       // how many of them have a picture
    double last_ = -1e9;
    Source source_;
    int told_ = 0, made_ = -1, making_ = 0;
    std::future<std::vector<Art>> coming_;
    std::vector<Art> art_;    // a place in here is an art's number for good, until rest()
    std::vector<double> uses_;
    std::vector<bool> there_; // still belongs to what was told last
    QRhi* rhi_ = nullptr;
    long frame_ = 0;
    int put_ = 0; // bytes given to the card in this frame
    Own<QRhiGraphicsPipeline> p_, flat_;
    Own<QRhiSampler> smooth_;
    Own<QRhiTexture> none_;
    bool cleared_ = true;
    std::array<Unit, kMost> unit_;
    std::array<Pic, kKept> pic_;
};
