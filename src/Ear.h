#pragma once
#include "Beats.h"
#include "Conductor.h"
#include "Grid.h"
#include "SongSound.h"
#include <QString>
#include <atomic>
#include <map>
#include <mutex>
#include <string>
#include <thread>

// Listens to one music program (not the whole computer) and keeps only a few numbers: how strong the
// low, middle and high sound is, how loud it is, and when a beat lands. The samples are used and
// thrown away at once: never stored, written or sent.
class Ear {
public:
    ~Ear() { stop(); }
    QString gridModel; // models/beat.onnx; before start()
    std::atomic<bool> pure{true}; // only what is heard; else the beat is reckoned too (Beats)
    void start(); // the music program that sounds (Players.h)
    void stop();
    Features take(); // the numbers now; a beat is given once
    // The strength of the bass (band 0), the mids (1) or the highs (2) of the last n hundredths of a second, oldest first, and
    // when the last one sounded (seconds of the performance counter, as Windows stamps the sound). Only for the easter egg, to
    // keep its picture on the song; numbers only, kept in memory for 10 s and no longer. Fewer than n: not heard so long yet.
    int lows(float* out, int n, double* lastAt, int band = 0);
    // The same, all three, four times: each a quarter of a hundredth earlier than the one before (Follow). How many there are.
    int heard(Heard& out, int n);
    QString state();
    void test(const float* mono, int frames, double start) { feed(mono, frames, start); } // --synctest: as if heard

private:
    void run();
    bool listen(unsigned long pid);
    void feed(const float* mono, int frames, double start);
    void hop(float low, float mid, float high, float all, double at);
    void say(const QString& s);

    std::thread thread_;
    std::atomic<bool> quit_{false};
    std::map<unsigned long, unsigned long long> mute_; // programs that keep a sound open and give none, and since when that is known (ms)
    std::mutex lock_;
    Features now_;
    QString state_ = QStringLiteral("off");
    // the listener's side
    Beats beats_{48000};
    Grid grid_; bool gridAsked_ = false, purely_ = true; long long heardAll_ = 0, gridFrom_ = 0; // samples
    float l1_ = 0, l2_ = 0, m1_ = 0, m2_ = 0, h1_ = 0, sL_ = 0, sM_ = 0, sH_ = 0, sA_ = 0;
    int filled_ = 0;
    float long_ = 0;
    float dL_ = 0, dA_ = 0;
    float pL_ = 0, pM_ = 0, pH_ = 0, pA_ = 0;
    static constexpr int kRing = 1000;
    float ring_[3][kRing] = {};
    int ringN_ = 0, ringHead_ = 0;
    double ringAt_ = 0;
    static constexpr int kFine = 4 * kRing; // the same 10 s in quarters of a hundredth: mean squares, which add up
    float fine_[3][kFine] = {}, qL_ = 0, qM_ = 0, qH_ = 0;
    int fineN_ = 0, fineHead_ = 0;
    double fineAt_ = 0;
};

// The audio sessions of the music programs on the default output.
struct Sounding { unsigned long pid; std::wstring name; bool active; float volume; float peak; }; // peak: how loud just now
std::vector<Sounding> soundingPrograms(bool musicOnly);
