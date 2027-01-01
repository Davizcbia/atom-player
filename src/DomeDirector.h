#pragma once
#include "DomeShot.h"

// What the music does to the four places after the Sphere shows (Dome.h). The Conductor says which one is on and hands on what it hears; one step for
// every picture. How fast the lamps come and go was measured in the recordings at 60 pictures a second: up within a twentieth of a second, there for a
// tenth or a little more, gone after a fifth; once with every beat, one side or the other or both.
class DomeDirector {
public:
    struct Moment {
        double dt = 0, beat = 0;            // beat: the beat clock (Look::beatAt)
        float hit = 0, kick = 0, snare = 0; // above 0 only in the moment of a drum
        float sure = 0, loud = 0, slow = 0, build = 0; // how sure the beat is; how loud now, and over some seconds; how far a build has come
        float bass = 0, mid = 0, high = 0;
        bool dark = false, dropped = false, gentle = false; // the breath before a drop; the drop, for one picture; soft music
        float fade = 1;                     // 0: black (between two places)
        float yaw = 0, pitch = 0, zoom = 1; // by hand
    };
    void enter(int which, bool byDrop);
    void colours(const float (*palette)[3], float colourful); // three of the cover's
    void step(const Moment& heard);
    int which() const { return which_; }
    DomeShot shot;

private:
    void run(const Moment& m); // what the place that is on makes of it
    void goOn(int which, bool drop); // the same scene in its other place, at once
    void fadeTo(int which) { if (!next_) next_ = which; } // the same through black
    bool breaks(const Moment& m, int least); // now is the moment for the great change: a drop, or a loud part that has gone on for a while without one
    void gate(const Moment& m); void vault(const Moment& m); void giant(const Moment& m); void bolt(const Moment& m); void pillars(const Moment& m); void cocoon(const Moment& m); void gates(const Moment& m); void crater(const Moment& m); void silk(const Moment& m); void lamps(const Moment& m); void planets(const Moment& m); void neon(const Moment& m); void nave(const Moment& m); void fire(const Moment& m); void portal(const Moment& m);
    struct Lamp { double age = 9; float strong = 0, now = 0; void hit(float s) { age = 0; strong = s; } }; // one that flashes
    float flash(Lamp& l, double dt, float up, float stay, float down);
    float dice(int k) const;
    int which_ = 0, next_ = 0, loud_ = 0, beats_ = 0, drops_ = 0, big_ = 0;
    double t_ = 0, age_ = 0, drop_ = 99, sinceBeat_ = 9, calm_ = 0, quietFor_ = 0, usual_ = 0, thin_ = 0, sinceThin_ = 9, beatWas_ = 0;
    bool breath_ = false, may_ = false, struck_ = false, bar_ = false;
    float full_ = 0, build_ = 0, hush_ = 0, most_ = 0, level_ = 0;
    Lamp a_[6];                              // each place's own
    double clock_[6] = {};
    float v_[12] = {}, lit_[7] = {}, turn_[7] = {}, aim_[7] = {};
    float tones_[4][3] = {{1.f, .005f, .006f}, {1.f, .17f, .010f}, {1.f, .66f, .16f}, {1.f, .97f, 1.f}};
    double strokeAge_ = 9; float stroke_ = 0; // the last beat: how long ago, how hard
    float veil_ = 1, push_ = 0, eye_ = 0, tint_[3] = {1, .97f, 1};
};
