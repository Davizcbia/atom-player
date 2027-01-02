#pragma once
#include "Bands.h"
#include "Drums.h"
#include <vector>

// Finds the drums and the beat in music as it sounds, from the samples alone (no Windows, no Qt; tools/beattest.cpp
// tries it on made-up songs whose every stroke is known). Three things, as a show does it:
//   kick, snare: told apart by a small network taught with thousands of made-up songs (tools/beattrain.cpp, .py);
//   beat:        the steady grid under them (how fast, and where), so that the next one is known before it sounds;
//   hit:         what the picture should answer to: every drum, and in full music also the beats of the grid that
//                usually carry a drum, on time even where the mix hides it.
// Nothing is kept but some seconds of these strengths.
class Beats {
public:
    struct Out {
        float hit = 0, kick = 0, snare = 0, hat = 0; // above 0 only in the moment
        float beat = 0;                     // above 0 only on the grid: how strong this place of the bar usually is
        bool onBeat = false;                // the hit falls on the grid, not between
        float phase = 0, bpm = 0, sure = 0; // 0 .. 1 from one beat to the next; how certain the grid is
        float four = 0;                     // how far every beat carries a kick
        int bar = -1;                       // which beat of the bar it is now, 0 .. 3; -1 not known
    };
    explicit Beats(int rate = 48000);
    // true: only what is heard. No drum is put in where the grid would have one, and none is believed more easily because there usually is one.
    bool pure = false;
    void reset();
    void feed(const float* mono, int frames);
    Out take(); // since the last time
    // From outside (Grid): hops from beat to beat, a hop at which one fell, which of its bar that one is (-1 not known), how certain. While this is fresh the own reckoning (fit) rests.
    void lead(double period, double at, int bar, float sure);

    // each stroke as it is found, for the test: time in seconds, strength
    struct Mark { double at; float strong; };
    std::vector<Mark>*kicks = nullptr, *snares = nullptr, *hats = nullptr, *hits = nullptr, *grid = nullptr;

private:
    static constexpr int kPast = 1600; // strengths at 200 a second: 8 s
    static constexpr int kWait = 6;    // so long (30 ms) it is watched what a stroke becomes before it gets its name
    static constexpr int kSlots = 32;  // two bars of quarters of a beat
    static constexpr int kSeen = 40;
    struct Finder { float typical = 0, last = 0, power = 0; int since = 1000; };
    void hop();
    void fit();
    long long slotOf(double at, double& off) const;
    float find(Finder& f, float likely, float need, float power, bool sounds);

    Bands bands_;
    Drums net_;
    std::array<Bands::Frame, kSeen> seen_{};
    Finder kick_, snare_, hat_;
    std::vector<float> drums_;     // the last kPast strengths, round and round
    long long now_ = 0;            // hops so far
    double period_ = 0, next_ = 0; // in hops; when the next beat falls
    float sure_ = 0, clearK_ = 1, clearS_ = 1, clearH_ = 1;
    int untilFit_ = 100, away_ = 0, ledFor_ = 0; bool barKnown_ = false;
    std::array<float, kSlots> usualK_{}, usualS_{}, heardK_{}, heardS_{}; // the pattern: how often a kick, a snare is there
    long long beats_ = 0, learnt_ = 0, fired_ = -1; // the number of the beat at next_; quarters of a beat
    long long lastHit_ = -1000, lastDrum_ = -100000;
    Out out_;
};
