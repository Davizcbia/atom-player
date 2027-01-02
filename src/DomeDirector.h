#pragma once
#include "DomeShot.h"
#include <array>

// What the music does to the four places after the Sphere shows (Dome.h). The Conductor says which one is on and hands on what it hears; one step for
// every picture. How the light beats was measured again on the first of January 2027 (ten recordings and five films on the net, three artists): see kWay and beat() in DomeDirector.cpp.
// How fast the lamps come and go was measured in the recordings at 60 pictures a second: up within a twentieth of a second, there for a
// tenth or a little more, gone after a fifth; once with every beat, one side or the other or both.
class DomeDirector {
public:
    struct Moment {
        double dt = 0, beat = 0;            // beat: the beat clock (Look::beatAt)
        float hit = 0, kick = 0, snare = 0, hat = 0; // above 0 only in the moment of a drum
        float sure = 0, loud = 0, slow = 0, build = 0; // how sure the beat is; how loud now, and over some seconds; how far a build has come
        float bass = 0, mid = 0, high = 0;
        bool mild = false;                  // no hard flicker (the side bar: for those whom it harms)
        bool dark = false, dropped = false, gentle = false; // the breath before a drop; the drop, for one picture; soft music
        float fade = 1;                     // 0: black (between two places)
        float yaw = 0, pitch = 0, zoom = 1; // by hand
    };
    void enter(int which, bool byDrop);
    void over(double seconds) { passFor_ = seconds; passAt_ = 0; dive_ = 1.2f; } // it comes straight out of another place
    void colours(const float (*palette)[3], float colourful); // three of the cover's
    void step(const Moment& heard);
    int which() const { return which_; }
    DomeShot shot;

private:
    void run(const Moment& m); // what the place that is on makes of it
    void goOn(int which, bool drop, double over = 0); // the same scene in its other place; over: how long the one takes to go over into the other (0: it was black)
    void fadeTo(int which) { if (!next_) next_ = which; } // the same through black
    bool breaks(const Moment& m, int least); // now is the moment for the great change: a drop, or a loud part that has gone on for a while without one
    void gate(const Moment& m); void vault(const Moment& m); void giant(const Moment& m); void bolt(const Moment& m); void pillars(const Moment& m); void cocoon(const Moment& m); void gates(const Moment& m); void crater(const Moment& m); void silk(const Moment& m); void lamps(const Moment& m); void planets(const Moment& m); void neon(const Moment& m); void nave(const Moment& m); void fire(const Moment& m); void portal(const Moment& m);
    struct Lamp { double age = 9; float strong = 0, now = 0, low = 0; void hit(float s) { age = 0; strong = s; } }; // one that flashes
    float flash(Lamp& l, double dt, float up, float stay, float down, float keep = -1);
    float calmer(float seconds) const { return mild_ && seconds < .30f ? .30f : seconds; } // how long a change of colour or of side takes
    bool mild_ = true;
    float hat_ = 0; // a hat was just heard: it dies away in a fifteenth of a second
    struct Wave { double age = 9; float hard = 0; }; Wave wave_[2]; // the last two drums, as the grains feel them
    double go_ = 0, glide_ = 0; float surge_ = 1;                     // the time the grains live in: quick with a drum, slow until the next; the same, gentler, for what the camera flies through
    float dice(int k) const;
    int which_ = 0, next_ = 0, loud_ = 0, beats_ = 0, drops_ = 0, big_ = 0;
    double t_ = 0, age_ = 0, drop_ = 99, sinceBeat_ = 9, calm_ = 0, quietFor_ = 0, usual_ = 0, thin_ = 0, sinceThin_ = 9, beatWas_ = 0;
    bool breath_ = false, may_ = false, struck_ = false, bar_ = false;
    float full_ = 0, build_ = 0, hush_ = 0, most_ = 0, level_ = 0;
    Lamp a_[6];                              // each place's own
    double clock_[6] = {};
    float v_[12] = {}, lit_[7] = {}, turn_[7] = {}, aim_[7] = {};
    float tones_[4][3] = {{1.f, .005f, .006f}, {1.f, .17f, .010f}, {1.f, .66f, .16f}, {1.f, .97f, 1.f}};
    // The light of all of a place (beat()).
    void beat(const Moment& m, bool real);
    void gates(const Moment& m, bool real);
    double flashAt_ = 9, every_ = .1387, rest_ = 0, holdFor_ = 0, one_ = .4, gap_ = .4, beatRaw_ = 0; // a run of flashes: since the last, from one to the next, until the next run; a beat of the song, from drum to drum
    int left_ = 0; bool run_ = false, toDrop_ = false;
    double swellAt_ = 9, clockWas_ = 0;
    float swells_ = 0, steady_ = 0, strong_ = 1, parts_[3] = {1, 1, 1}, pale_ = 0;
    struct Was { double t; float grain, pale; }; std::array<Was, 32> was_late_{}; int late_ = 0;
    double strokeAge_ = 9; float stroke_ = 0; // the last beat: how long ago, how hard
    struct Stroke { double age = 99; float x = 0, y = 0, hard = 0; int id = 0; } stroke1_[3]; int strokeAt_ = 0; // lightning inside the clouds behind the name
    struct Shock { float far = 99, hard = 0; } shock_[4]; int shockAt_ = 0; // waves that run outwards, one for each drum; none of them is broken off by the next
    bool grown_ = false; // it came with a drop: all of it is there at once, nothing grows first
    double passFor_ = 0, passAt_ = 0; float dive_ = 0; // going over into the scene's other place: how long that takes, since when, how far we fly into the old one meanwhile
    float veil_ = 1, push_ = 0, eye_ = 0, tint_[3] = {1, .97f, 1};
};
