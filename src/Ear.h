#pragma once
#include "Beats.h"
#include "Conductor.h"
#include <QString>
#include <atomic>
#include <mutex>
#include <string>
#include <thread>

// Listens to one music program (not the whole computer) and keeps only a few numbers: how strong the
// low, middle and high sound is, how loud it is, and when a beat lands. The samples are used and
// thrown away at once: never stored, written or sent (the user's permission of 2026-12-18).
class Ear {
public:
    ~Ear() { stop(); }
    void start(); // Apple Music or AM Player, whichever sounds
    void stop();
    Features take(); // the numbers now; a beat is given once
    QString state();

private:
    void run();
    bool listen(unsigned long pid);
    void feed(const float* mono, int frames);
    void hop(float low, float mid, float high, float all);
    void say(const QString& s);

    std::thread thread_;
    std::atomic<bool> quit_{false};
    std::mutex lock_;
    Features now_;
    QString state_ = QStringLiteral("off");
    // the listener's side
    Beats beats_{48000};
    float l1_ = 0, l2_ = 0, m1_ = 0, m2_ = 0, h1_ = 0, sL_ = 0, sM_ = 0, sH_ = 0, sA_ = 0;
    int filled_ = 0;
    float long_ = 0;
    float dL_ = 0, dA_ = 0;
    float pL_ = 0, pM_ = 0, pH_ = 0, pA_ = 0;
};

// The audio sessions of the music programs on the default output.
struct Sounding { unsigned long pid; std::wstring name; bool active; float volume; };
std::vector<Sounding> soundingPrograms(bool musicOnly);
