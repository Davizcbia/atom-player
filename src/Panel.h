#pragma once
#include "Stage.h"
#include "Update.h"
#include "Words.h"
#include <QFont>
#include <QImage>
#include <QRectF>
#include <QStringList>
#include <array>
#include <functional>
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
    std::function<void()> changed;   // something in choices
    std::function<void(int)> play;   // show this scene now; -1: go on by itself
    std::function<void()> desk;      // be the desktop's picture now
    std::function<void()> keyChanged; // choices.keys
    bool recording() const { return recording_ >= 0; }
    int recordingFor() const { return recording_; } // which of choices.keys
    void stopRecording() { recording_ = -1; dirty_ = true; }
    void setKeyNote(int which, const QString& n) { if (n != keyNote_[which]) { keyNote_[which] = n; dirty_ = true; } }
    bool open() const { return open_; }
    void setOpen(bool o) { open_ = o; seen_ = 0; dirty_ = true; }
    void setTab(int t) { tab_ = t; dirty_ = true; }
    void setScreen(const QStringList& told) { if (told != told_) { told_ = told; dirty_ = true; } } // about the screen, to be read
    // What goes on: for the side bar's last lines. hz: the screen's rate; battery: is there one at all, onIt: the computer runs on it and saves, saving: nothing was chosen by hand meanwhile.
    struct Now { int scene = -1, forced = -1, fps = 0, thousands = 600, smooth = 4, sharp = 100; double hz = 60; bool battery = false, onIt = false, saving = false, lowered = false, slow = false, solid = false; };
    void setNow(const Now& n);
    void setSmooths(const std::vector<int>& s) { smooths_ = s; dirty_ = true; } // what the card can do
    const Update* update = nullptr;  // what is known about new versions
    enum Wish { Ask, Get, Put, Leave, Page, Back, Again }; // look now, download, install and start again, not this one, the page, the version before, this one after all
    std::function<void(int)> wish;
    void touch() { dirty_ = true; }
    void step(double dt, const QSizeF& window, double ratio);
    // Each tells whether it was meant for the panel.
    bool move(const QPointF& at);
    bool press(const QPointF& at);
    void release();
    bool dragging() const { return drag_ >= 0; }
    bool wheel(const QPointF& at, double by);
    static std::vector<int> rates(double hz); // 0 (as fast as the screen) and those that go into it
    void leave() { mouse_ = {-99, -99}; seen_ = 9; dirty_ = true; }

    void upload(QRhiResourceUpdateBatch* u, const Stage& stage, const QSize& pixels) override;
    void draw(QRhiCommandBuffer* cb) override;
    bool init(QRhi* rhi, QRhiRenderPassDescriptor* pass);

private:
    enum What { Close, Tab, Order_, All, None, Switch, Play, Auto, Preset, Mode, Fps, Rate, Many, Most, Sharp, Smooth, Thrift, Hdr, High, Wide, Sand, DeskNow, KeyRecord, KeyOff, DeskScreen, DeskRest, DeskStart, Updates, Wished, Language };
    struct Hit { QRectF at; What what; int which; };
    void paint();
    void act(const Hit& h);
    QRectF box() const { return QRectF(12, 12, kWide, window_.height() - 24); }
    bool over(const QPointF& at) const { return open_ && box().contains(at); }
    static constexpr double kWide = 316, kRow = 42;
    std::vector<Hit> hits_;
    bool open_ = false, dirty_ = true;
    int recording_ = -1;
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
    std::array<float, kScenes> knob_{};
    QSizeF window_{1600, 900};
    QPointF mouse_{-99, -99};
    QImage image_;
    QStringList told_;

    template <class T> using Own = std::unique_ptr<T>;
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
