#pragma once
#include <QSize>
#include <QString>
#include <dxgi1_6.h>
#include <memory>
#include <rhi/qrhi.h>

// What Windows tells about the screen a window is on.
struct Display {
    enum Mode { Plain, Wide, Bright }; // numbers go to the screen as they are; Windows matches the colours; HDR is on
    Mode mode = Plain;
    int bits = 8;         // for one colour, on the wire
    float white = 80;     // how bright an ordinary white is, in nits (only in HDR)
    float peak = 80;      // a small light, at most
    float full = 80;      // the whole screen, at most
    float p3 = 0;         // how much of Display P3 it can show; 0: it does not say
    double hz = 60;       // pictures a second
    bool canHdr = false;  // it could, whether it is on or not
    QString name;
    void* monitor = nullptr;
    bool operator==(const Display&) const = default;
    QString note() const;
};
Display displayOf(void* window);             // any thread
Display pretendDisplay(const QString& what); // for tests: 8bit, 10bit, wcg:<p3>, hdr:<peak>:<white>:<full>:<p3>

// How the finished picture is written for it.
struct Output {
    enum Format { Bits8, Bits10, Linear }; // Linear: 16 bit floating point, 1 is 80 nits, sRGB's primaries, wider colours below 0
    Format format = Bits8;
    float white = 1;    // the number for white
    float head = 1;     // a small light may be this much brighter than white
    float headFull = 1; // a large one
    float wide = 0;     // how far strong colours go towards P3
    bool operator==(const Output&) const = default;
};
Output outputFor(const Display& d, bool hdr, int highlights, bool wide);

// The window's pictures. Qt's own swap chain gives 8 bits on every screen that is not in HDR; this one takes what the screen can do.
class Chain {
public:
    Chain(QRhi* rhi, void* window);
    ~Chain();
    QRhiRenderPassDescriptor* pass() const { return pass_.get(); }
    bool set(const QSize& size, Output::Format format); // falls back to 8 bits if need be
    QRhiRenderTarget* target() const { return rt_.get(); }
    QSize size() const { return size_; }
    Output::Format format() const { return format_; }
    void wait();    // until there is room for another picture
    void present(int every = 1); // 2: every second picture of the screen, and so on up to 4
    QString error;

private:
    bool make(const QSize& size, Output::Format format);
    void drop();
    QRhi* rhi_;
    void* window_;
    IDXGISwapChain3* chain_ = nullptr;
    HANDLE room_ = nullptr;
    int every_ = 1;
    std::unique_ptr<QRhiTexture> tex_;
    std::unique_ptr<QRhiTextureRenderTarget> rt_;
    std::unique_ptr<QRhiRenderPassDescriptor> pass_;
    QSize size_;
    Output::Format format_ = Output::Bits8, asked_ = Output::Bits8;
};
