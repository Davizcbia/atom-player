#pragma once
#include "Stage.h"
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
    int fps = 0;      // 0: as fast as the screen
    int grains = 100; // per cent of the particles
    int sharp = 100;  // per cent of the window's size
    int hdr = 1;      // when the screen can; 0: never
    int high = 1;     // how much of the screen's brightness the lights take: 0 little, 1 most, 2 all
    int wide = 1;     // colours beyond sRGB when the screen has them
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
    void setNow(int scene, int forced, int fps);
    void step(double dt, const QSizeF& window, double ratio);
    // Each tells whether it was meant for the panel.
    bool move(const QPointF& at);
    bool press(const QPointF& at);
    bool wheel(const QPointF& at, double by);
    void leave() { mouse_ = {-99, -99}; seen_ = 9; dirty_ = true; }

    void upload(QRhiResourceUpdateBatch* u, const Stage& stage, const QSize& pixels) override;
    void draw(QRhiCommandBuffer* cb) override;
    bool init(QRhi* rhi, QRhiRenderPassDescriptor* pass);

private:
    enum What { Close, Tab, Order_, All, None, Switch, Play, Auto, Preset, Fps, Grains, Sharp, Hdr, High, Wide, DeskNow, KeyRecord, KeyOff, DeskScreen, DeskRest, DeskStart };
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
    int tab_ = 0, now_ = -1, forced_ = -1, fps_ = 0;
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
