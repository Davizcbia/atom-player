#pragma once
#include "Notice.h"
#include "Recall.h"
#include "Stage.h"
#include "Update.h"
#include "Words.h"
#include <QFont>
#include <QImage>
#include <QRectF>
#include <QVector3D>
#include <QStringList>
#include <array>
#include <functional>
#include <future>
#include <vector>

// What can be chosen in the side bar; kept in settings.ini beside the program.
struct Choices {
    std::array<bool, kScenes> on;
    int order = 0;    // see Order
    bool english = !Words::systemIsChinese(); // the words of the side bar
    // What the picture may cost. Two ways: the number of particles is fixed and the rate is what the card can do ("画面优先"),
    // or the rate is fixed and the number of particles goes with what is left ("流畅优先", Pace.h).
    struct Perf {
        int mode = 1;     // 0: fixed particles, 1: fixed rate
        int many = 600;   // mode 0: thousands of particles, 100 .. 4000
        int fps = 0;      // mode 0: at most so many pictures a second; 0: as fast as the screen
        int rate = 0;     // mode 1: so many pictures a second; 0: as fast as the screen. One that does not go into the screen's is replaced by the nearest that does
        int most = 2400;  // mode 1: at most so many thousand particles
        int sharp = 100;  // per cent of the window's size, 50 .. 150
        int smooth = 0;   // anti-aliasing of solid things: 0 by itself, 1 none, 2, 4, 8
        bool operator==(const Perf&) const = default;
    } perf;
    int thrift = 1;       // on battery: kThrift instead of perf, until it is plugged in or something is chosen by hand
    Perf away;            // on battery, once something was chosen by hand there; not kept: plugged in, perf counts again
    bool awayByHand = false;
    int hint = 0;         // the settings are those of a version before the two ways: told once
    static Perf thrifty(Perf p); // what is used on battery
    // New versions (Update.h): Update::Mode; the version that is not wanted; when it was last asked.
    int updates = Update::Tell;
    QString updateSkip;
    qint64 updateLast = 0;
    int hdr = 1;      // when the screen can; 0: never
    int high = 1;     // how much of the screen's brightness the lights take: 0 little, 1 most, 2 all
    int wide = 1;     // colours beyond sRGB when the screen has them
    int flicker = 0;  // the places after the Sphere's shows: 0 the light only breathes with the beat, 1 the hard flicker of the shows
    int guess = 0;    // the drums: 0 only what is heard, 1 with the beat reckoned too (Beats, Grid)
    int remember = 1; // songs that were heard: their numbers are kept on this computer (Recall.h)
    int calm = 0;     // fewer flashes: everything that is shown, whatever it is (Calm.h)
    int warned = 0;   // the warning about flashing light was read (its version)
    int shownHow = 0; // the side bar was opened once: nobody needs to be told any more
    int sand = 1;     // the sand that is blown away at the start
    // As the desktop's picture (Desk): the key that goes there and back, anywhere in Windows (RegisterHotKey's MOD_ numbers and
    // virtual key; 0: none), on which screen, whether it rests while a full-screen window covers it, whether it starts there.
    struct Hot { int mods = 0, vk = 0; QString name; };
    Hot keys[2] = {{3, 'W', QStringLiteral("Ctrl + Alt + W")}, {3, 'N', QStringLiteral("Ctrl + Alt + N")}}; // 0: desktop and back, 1: the next scene
    int deskScreen = 0; // 0 the window's, 1 the main one
    int deskRest = 1;
    int deskStart = 0;
    Choices() { on.fill(true); }
    void load(const QString& file);
    void save(const QString& file) const;
};

// The side bar. Drawn into a picture by Qt, laid over the scene by the graphics card.
class Panel : public Over {
public:
    Choices choices;
    Notice notice;                   // what is said before anything moves, and the hint to a new person
    std::function<void()> changed;   // something in choices
    std::function<void(int)> play;   // show this scene now; -1: go on by itself
    std::function<void()> desk;      // be the desktop's picture now
    std::function<void()> keyChanged; // choices.keys
    bool recording() const { return recording_ >= 0; }
    int recordingFor() const { return recording_; } // which of choices.keys
    void stopRecording() { recording_ = -1; dirty_ = true; }
    void setKeyNote(int which, const QString& n) { if (n != keyNote_[which]) { keyNote_[which] = n; dirty_ = true; } }
    bool open() const { return open_; }
    void setOpen(bool o) { if (o && notice.warning()) return; if (o && !choices.shownHow) { choices.shownHow = 1; if (changed) changed(); } if (o != open_ && tab_ == 0) (o ? openAt_ : closeAt_) = 0; (o ? closeAt_ : openAt_) = 9; open_ = o; seen_ = 0; dirty_ = true; }
    void setTab(int t) { tab_ = t; dirty_ = true; }
    void setScreen(const QStringList& told) { if (told != told_) { told_ = told; dirty_ = true; } } // about the screen, to be read
    // What goes on: for the side bar's last lines, and for its light: the sound, the cover's colours; live: 1 Stage::blurred is this very picture, 2 Dome::picture is, 0 neither. hz: the screen's rate; battery: is there one at all, onIt: the computer runs on it and saves, saving: nothing was chosen by hand meanwhile.
    struct Now { int scene = -1, forced = -1, fps = 0, thousands = 600, smooth = 4, sharp = 100; double hz = 60; bool battery = false, onIt = false, saving = false, lowered = false, slow = false, solid = false;
        double beat = 0; float bass = 0, mid = 0, high = 0, kick = 0; QVector3D palette[3]{{0.2f, 0.7f, 0.4f}, {0.5f, 0.9f, 0.7f}, {1, 1, 1}}; int live = 0, drops = 0; };
    void setNow(const Now& n);
    void setSmooths(const std::vector<int>& s) { smooths_ = s; dirty_ = true; } // what the card can do
    const Update* update = nullptr;  // what is known about new versions
    enum Wish { Ask, Get, Put, Leave, Page, Back, Again }; // look now, download, install and start again, not this one, the page, the version before, this one after all
    std::function<void(int)> wish;
    void touch() { dirty_ = true; }
    std::function<Shelf::Count()> shelf; std::function<void()> forget; // the songs that are kept: how many, all of them gone
    void drums(float kick, float snare, float hat); // as they are heard: lamps on the page about hearing
    void setSong(const QString& s) { if (s != song_) { song_ = s; if (tab_ == 5) dirty_ = true; } } // what is known of this one
    void step(double dt, const QSizeF& window, double ratio);
    // Each tells whether it was meant for the panel.
    bool move(const QPointF& at);
    bool press(const QPointF& at);
    bool pressRight(const QPointF& at); // on a beam: does that scene come by itself
    void release();
    bool key(int step);  // to the next beam, or the one before; false: not now
    bool enter();        // shows the one that is thrown
    bool dragging() const { return drag_ >= 0; }
    bool wheel(const QPointF& at, double by);
    static std::vector<int> rates(double hz); // 0 (as fast as the screen) and those that go into it
    void leave() { mouse_ = {-99, -99}; seen_ = 9; dirty_ = true; }

    void upload(QRhiResourceUpdateBatch* u, const Stage& stage, const QSize& pixels) override;
    void draw(QRhiCommandBuffer* cb) override;
    bool init(QRhi* rhi, QRhiRenderPassDescriptor* pass);

private:
    template <class T> using Own = std::unique_ptr<T>;
    enum What { Close, Tab, Guess, Remember, Forget, Order_, All, None, Switch, Play, Auto, Preset, Mode, Fps, Rate, Many, Most, Sharp, Smooth, Thrift, Hdr, High, Wide, Sand, Flicker, DeskNow, KeyRecord, KeyOff, DeskScreen, DeskRest, DeskStart, Updates, Wished, Language };
    struct Hit { QRectF at; What what; int which; };
    void paint();
    int pointed(const QPointF& in) const; // which of hits_
    void act(const Hit& h);
    // No panel with an edge: the dark comes in from the left and everything stands in it.
    double full() const { return window_.height(); }
    QRectF box() const { return QRectF(0, 0, kWide, full()); }
    bool over(const QPointF& at) const { return open_ && (box().contains(at) || (tab_ == 0 && seenCard_ > 0.3 && card().contains(at))); }
    static constexpr double kWide = 356;
    std::vector<Hit> hits_;
    bool open_ = false, dirty_ = true;
    int recording_ = -1, under_ = -1;
    QString keyNote_[2];
    int tab_ = 0, now_ = -1, forced_ = -1;
    Now state_;
    std::vector<int> smooths_{1, 2, 4};
    int drag_ = -1;        // the slider under the finger: Many or Most
    QRectF track_;         // where it runs
    int slidTo_ = 0;       // what it stands at; taken when it is let go
    void drag(double x);
    Choices::Perf shown() const { return !state_.onIt ? choices.perf : choices.awayByHand ? choices.away : Choices::thrifty(choices.perf); }
    Choices::Perf& mine(); // the ones that a choice changes now
    double slide_ = 0, seen_ = 9, button_ = 0, scroll_ = 0, scrollTo_ = 0, most_ = 0, ratio_ = 1;
    // The scenes are beams of light that come in from the left edge, one under the other, all of them at once: each a strip of its scene's
    // picture, as long as the music has it. The one under the mouse throws its picture, like a projector.
    struct Rows { double top, pitch, gap, thick; }; // in points; gap: between two groups
    Rows rows() const;
    double rowAt(int place) const { const Rows w = rows(); int g = 0; while (place >= kGroupFrom[g + 1]) ++g; return w.top + place * w.pitch + g * w.gap + w.pitch / 2; }
    int placeUnder(const QPointF& at) const;      // -1: none
    QRectF card() const;                          // the thrown picture
    int pointed_ = -1, shown_ = -1, before_ = -1; // places in kList: under the mouse, thrown now, thrown before it
    double cardY_ = -1, seenCard_ = 0, mix_ = 1, time_ = 0, kickAge_ = 9, kick_ = 0, kickWas_ = 0, page_ = 1, need_ = 0;
    std::array<float, kShown> long_{}, light_{}, strip_{}, name_{}; // how long, how bright; where in its picture the strip is cut; where its name stands (that does not go with the music: one must be able to read it)
    QColor accent_{52, 188, 90};
    QImage atlas_;
    std::future<std::pair<QImage, std::array<float, kShown>>> coming_;
    bool asked_ = false, cornered_ = false;
    void fetchAtlas();
    // Four beats of every scene, twenty-four pictures, played by the beat of the song that is on: as a strip in each beam, whole on the thrown picture.
    std::array<QImage, 2> loops_;                 // just read: of shown_, of before_
    Own<QRhiTexture> film_[2], strips_;
    QImage stripes_;
    std::future<QImage> coming2_;
    std::future<std::pair<int, QImage>> film_coming_;
    int filmOf_[2] = {-1, -1};                    // whose they are
    double turned_ = 0, loopAt_ = 0, beatWas_ = 0, filmThere_[2] = {0, 0};
    void fetchFilm();
    // A click: the thrown picture comes out over the whole window and falls apart into grains, the scene itself stands behind it.
    int burst_ = -1, byHand_ = -1;
    double burstAt_ = 9;
    QRectF burstFrom_;
    void launch(int place);
    // Opening cuts the picture into as many slices as there are beams and draws them in to the left; closing lets them out again.
    double openAt_ = 9, closeAt_ = 9, dropAt_ = 9;  // seconds since; since a drop: then all the beams go through the whole window
    int dropsWas_ = -1;
    bool whole() const { return burst_ >= 0 || openAt_ < 1 || closeAt_ < 0.7; } // not only the left side is drawn on
    double yaw_ = 0.2, pitch_ = 0;                  // how the thrown picture hangs in the air
    QRhiTexture* source_ = nullptr;
    Own<QRhiTexture> pictures_;
    std::array<float, kScenes> knob_{};
    QSizeF window_{1600, 900};
    QPointF mouse_{-99, -99};
    QImage image_;
    QStringList told_;
    QString song_; double lampAt_[3] = {9, 9, 9}; float lamp_[3] = {}; int forgetting_ = 0, strongly_ = 0; Shelf::Count count_; double counted_ = 9;

    QRhi* rhi_ = nullptr;
    QRhiRenderPassDescriptor* pass_ = nullptr;
    Own<QRhiBuffer> numbers_;
    Own<QRhiTexture> words_;
    Own<QRhiShaderResourceBindings> srb_;
    Own<QRhiGraphicsPipeline> pipe_;
    int made_ = -1;
    bool fresh_ = false;
    QSize pixels_;
};
