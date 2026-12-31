#pragma once
#include "Conductor.h"
#include <QString>
#include <array>
#include <map>
#include <vector>

struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11Query;

// How long the graphics card really worked on each picture. Never waits for it: the answer comes a few pictures later.
class CardClock {
public:
    ~CardClock();
    void begin(void* device, void* context);
    void end();
    double take(); // ms; below 0: nothing new
private:
    struct One { ID3D11Query *whole = nullptr, *from = nullptr, *to = nullptr; bool asked = false; };
    std::array<One, 8> ring_{};
    ID3D11DeviceContext* context_ = nullptr;
    int at_ = 0, read_ = 0;
    bool open_ = false;
};

// Does the computer run on its battery now?
bool onBattery();
bool hasBattery();
// How much memory of the card this program may still take, in bytes; below 0: it does not say.
long long cardRoom(void* device);

// How many particles a scene can have when the number of pictures a second is fixed ("流畅优先"). It takes about 70 % of
// the time there is for one picture and leaves the rest free. Within a scene the number moves slowly; what a scene has been
// found to manage is remembered, for this size, clarity, rate, screen and source of power, and is there at once when the scene
// comes back. Less in this order: particles, anti-aliasing, clarity.
class Pace {
public:
    static constexpr int kFilm = kScenes, kPhoenix = kScenes + 1, kGoBack = kScenes + 2, kPlaces = kScenes + 3;
    static constexpr float kPlain = 600; // thousands: the number every scene's look was made with
    static constexpr float kLeast = 100;
    struct Wish { double rate = 60; float most = 2400; int smooth = 4, sharp = 100; QString where; }; // sharp, smooth: the most there may be
    void wish(const Wish& w);
    void place(int which);                          // the scene on the screen
    // One picture took so long on the card (below 0: not known). resting: silence, unseen, a window being moved: nothing is learned. True: something is other.
    bool step(double dt, double ms, bool resting, float have); // have: so many thousand there are at all now; nothing beyond is taken for known
    float grains() const { return grains_; }        // thousands
    float need() const;                             // the most any scene has managed here, thousands
    int where() const { return place_; }
    int smooth() const { return smooth_; }          // samples for one point
    int sharp() const { return sharp_; }            // per cent
    double busy() const { return busy_; }           // ms, for the side bar
    bool lowered() const { return smooth_ < wish_.smooth || sharp_ < wish_.sharp; }
    static float dim(int place, float thousands); // how much less light each particle gives there, so the scene stays as bright as it was made
    static float most(int place);                   // thousands: more than this adds nothing to that scene, or harms it
    void load(const QString& file);
    void save(const QString& file);
    QString note() const;

private:
    struct Known { std::array<float, kPlaces> grains{}; int smooth = 0, sharp = 0; qint64 used = 0; };
    float least() const { return place_ == kPhoenix || place_ == kGoBack || (place_ >= int(Scene::Gate) && place_ < kScenes) ? 360.f : kLeast; } // these two are made of their grains: before it loses more of them, other things go
    float cap() const { return std::min(wish_.most, most(place_)); }
    void less(bool now);
    std::map<QString, Known> known_;
    Known* here_ = nullptr;
    Wish wish_;
    int place_ = 0;
    float grains_ = kPlain;
    int smooth_ = 4, sharp_ = 100;
    double busy_ = 0, since_ = 0, short_ = 0, spare_ = 0, held_ = 0, wanted_ = 0; // since_: the last change; short_: it was too slow with the fewest particles; spare_: plenty left with something lowered; held_: no more tries for so long; wanted_: since when something else than particles has to go
    std::vector<float> seen_;
    size_t next_ = 0;
    double seenFor_ = 0;
    bool wants_ = false, dirty_ = false;
};
