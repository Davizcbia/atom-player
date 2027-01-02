#pragma once
#include "DomeDirector.h"
#include "Recall.h"
#include "Wall.h"
#include <QString>
#include <QVector3D>
#include <map>

// What the music is doing right now, each 0 .. 1. hit: above 0 only in the moment of a beat (its strength).
// This is all the picture ever learns about the sound; AM Player's Beat can fill it later.
struct Features {
    float bass = 0, mid = 0, high = 0, loud = 0, hit = 0;
    float deep = 0.5f; // how much of all the sound is bass, over some seconds
    float kick = 0, snare = 0, hat = 0; // like hit, for each kind of drum; hats are in no hit
    bool onBeat = false;       // the hit falls on the steady beat, not between
    float bpm = 0, sure = 0;   // how fast the beat goes, and how certain that is (0: not known)
    float four = 0;            // how far every beat carries a kick
    int bar = -1;              // which beat of its bar it is, 0 .. 3; -1 not known
    float level = 1;           // how loud in fact, not against the loudest of late: 0 nothing sounds (paused, between songs); 1 not known
};

double nowSeconds(); // the performance counter's seconds, as Windows stamps sound with

// What kind of music it is, as far as the picture cares: hard bass music, a steady dance beat, soft music, a band.
enum class Kind { Hard, Dance, Soft, Band };
const char* kindName(Kind k);
int kindOfGenre(const QString& genre); // -1: says nothing

// Everything the stage needs for one frame.
struct Look {
    float spring = 28, damping = 4, release = 0, sandOrder = 0;
    float flow = 0.15f, flowScale = 1.1f, flowSpeed = 0.25f, swirl = 0;
    float gravity = 0, floorY = -1.02f, pull = 0;
    float homeScale = 1, depthScale = 1;
    float bright = 1, trail = 0.02f, size = 1.5f, shutter = 0.008f;
    float tint = 0, heat = 0.3f, glow = 0.55f, twinkle = 0.15f, aperture = 0.004f, fog = 0.12f;
    float crush = 0, sparkle = 0.15f, freeDim = 0.7f, sparkEven = 12, floorGlow = 0, white = 0, even = 0;
    float threads = 0, threadLength = 0.05f, threadSet = 0;
    float dim = 0;      // the whole picture turned down for a moment after a flash (hard-lit scenes)
    float travel = 0;   // how far the music has carried the grains of the picture behind (seconds, faster when it is loud)
    float run = 0;      // how many beats have gone by: glides from one to the next, stands in between
    float wave[4] = {9, 0, 9, 0}; // the last two beats: how long ago, how strong
    int waves = 0;                // which beat that was
    float calm = 0;     // a quiet stretch in a place: 1, only some of it is still lit
    float sweep = 0;    // another number with every beat: which side of a place is lit
    float colorSet = 0; // changes when the colours of a place change places (with a flash, about every fourth beat)
    float world = 0, worldAge = 0, strands = 46; // what is built around the subject
    int shape = 1;                               // 1 bowl, 2 arches, 3 strings, 4 rings, 5 dome, 6 fountain, 7 flakes, 8 smoke, 9 the artist's mark, 10 stars, 11 a ball of light with beams, 12 clouds, 13 loudspeakers, 14 dust with balls of light, 15 an eye, 16 open land, 17 stage lamps, 18 screens (only dust here), 19 the speed of light, 20 rings that come nearer, 22 a black hole, 23 two galaxies, 24 a ball of threads, 25 the glow over the edge of a world, 26 feathers, 27 a rope of light, 28 balls of light joined by rods, 29 current, 30 a ball of flakes that light falls on, 31 lines from pole to pole, 32 broken rings that run outwards
    int markPick = 0; // which of the marks is shown
    int domePick = 0; // the same for the places after the Sphere shows: they have turns of their own (DomeTurns)
    float sign = 0, mark = 0, ghost = 0;         // the mark: small above the subject; how far the large one has come apart; the subject is not there
    float trace = 0, dust = 0; // the mark: only strokes that run along it are lit; how much dust it stands in
    float twins[4] = {0, 0, 1, 1}; // the two galaxies: 0 only their cores .. 1 open; 0 side by side .. 1 one above the other; how much of them is lit; how white they are
    float ring[4] = {9, 0, 0, 0}; // the feathers: seconds since the ring went off; how much of the loud part is there; seconds since the ring before it; the surf along the ground (below 0: the dark right after it)
    float surfs = 0; // how many times there was surf
    float rope[4] = {9, 0, 0, 0};    // the rope of light: seconds since it was torn at, how hard, how many times by now, how far it is curled into a ring
    float charge[4] = {0, 0, 0, 0};  // the current: how white the left and the right are; which places (another number with every stroke); the one thick stream: below 0 left, above 0 right
    float shell[4] = {0, 0, 0, 0};   // the ball of flakes: how far they have been pushed out, light in its core, light on what flies around it, which colour; its lights are in node and lamp
    float field[4] = {0, 0, 0, 0};   // the lines: how crooked they are, another number with every wave, how bright they rest; whether they lie across; the waves are in node: how long ago, how strong, which colour, from which side
    float arcs[4] = {0, 0, 0, 0};    // the broken rings: which windows are open, how bright the middle is; -; the pulses are in node: how long ago, how strong, their own number
    static constexpr int kNodes = 40;
    float node[kNodes][4] = {}, lamp[kNodes][4] = {}; // the balls of light: where, how large; their light, and which one each is joined to (below 0: none)
    float nodes[4] = {0, 0, 0, 0};   // how many there are now, how bright the air is, 1 near 0 far, how many times they changed places
    float ringLean = 0, ringLong = 1; // how far the ring leans, how long it is drawn
    float film = 0;      // the easter egg's film part (Film.h) over everything: 0 not at all .. 1 alone
    double filmAt = 0;   // which second of the recording it shows
    float filmFade = 1;  // 0: dark
    bool phoenix = false; // the second easter egg (Phoenix.h) instead of the first one's film
    bool goBack = false;  // the third (GoBack.h)
    int dome = 0;         // the places after the Sphere shows (Dome.h): which one, how much of it covers what else is there, its picture
    float domeOn = 0;
    const DomeShot* domeShot = nullptr;
    float egg[12] = {}; // the easter egg (shape 33): where in the show (seconds of the recording), and its beats; see Conductor::running
    // Light that is no particles (Stage draws it into a small picture behind everything, light.frag).
    double beatAt = 0;  // the beat clock: a whole number at every beat, on its way to the next in between
    float wide = 1;     // the speed of light: broad ribbons (1) or only thin lines (0)
    float core = 0;     // a ball of light in the middle that beats faster and brighter towards the drop
    float build = 0;    // how far a build has come
    const Wall* wall = nullptr; // screens with the cover and rocks (Solid.cpp draws them)
    float solid = 0;            // how much of them is there
    float melt = 0;            // what is built comes apart into threads (1) and is solid again (0)
    float ball[6][4] = {}, ballColor[6][4] = {}; // balls of light in the dust: where and how large; their colours
    float own = 0; // 0: the whole cover, its background over the window; 1: only the subject, unseen, in a world of ours
    float bass = 0, lift = 0, relief = 0.85f;
    QVector3D palette[3] = {{1, 1, 1}, {1, 1, 1}, {1, 1, 1}}, sun{0.5f, 0.5f, 0.7f};
    float burst = 0, kick = 0; // for one frame only
    float flash = 0, split = 0;
    float yaw = 0, pitch = 0, distance = 4.6f;
    QVector3D tintColor{1, 1, 1}, hotColor{1, 0.55f, 0.2f}, flashColor{1, 1, 1};
};

enum class Scene { Form, Drift, Shatter, Arch, Sand, Threads, Bowl, Strings, Rings, Dome, Fountain, Confetti, Plumes, Mark, Stars, Beams, Nebula, Speakers, Orbs, Eye, Land, Lamps, Screens, Warp, Halo, Hole, Galaxy, Burst, Aurora, Feathers, Rope, Nodes, Current, Shell, Field, Arcs,
    Gate, Vault, Giant, Bolt, Pillars, Cocoon, Gates, Crater, Silk, Lantern, Planets, Neon, Nave, Fire, Portal }; // the last fifteen: after the Sphere shows (Dome.h), they fill the whole picture; in the order of DomeShot::Which
constexpr int kScenes = 51;
constexpr int domeOf(Scene s) { return int(s) < int(Scene::Gate) ? 0 : int(s) - int(Scene::Gate) + 1; }
// Put away for now, not good enough yet: never comes, stands in no list. --scene still shows it.
// Those that looked much like another one became one with it: the other is shown, and took over what this one did better. It stands in no list;
// --scene still shows it by itself. The mark still opens a song.
constexpr Scene goesWith(Scene s)
{
    switch (s) {
    case Scene::Gates: return Scene::Cocoon; // the arches are by themselves again: a calm white tunnel, he stands in it
    case Scene::Neon: return Scene::Giant;
    case Scene::Strings: return Scene::Pillars;
    case Scene::Bowl: return Scene::Crater;
    case Scene::Rings: return Scene::Portal;
    case Scene::Orbs: return Scene::Planets;
    case Scene::Lamps: return Scene::Lantern;
    case Scene::Mark: return Scene::Bolt;
    default: return s;
    }
}
constexpr bool shelved(Scene s) { return s == Scene::Feathers || s == Scene::Aurora || goesWith(s) != s; } // the aurora is kept for the first easter egg
constexpr int shownScenes() { int n = 0; for (int k = 0; k < kScenes; ++k) n += !shelved(Scene(k)); return n; }
constexpr int kShown = shownScenes();
// As they stand in the side bar, in four groups; "in order" goes the same way.
constexpr Scene kList[kShown] = {
    Scene::Form, Scene::Drift, Scene::Shatter, Scene::Sand, Scene::Threads, Scene::Screens, Scene::Bolt, Scene::Giant,
    Scene::Arch, Scene::Gate, Scene::Vault, Scene::Pillars, Scene::Cocoon, Scene::Lantern, Scene::Nave, Scene::Portal, Scene::Dome, Scene::Halo,
    Scene::Stars, Scene::Warp, Scene::Hole, Scene::Galaxy, Scene::Planets, Scene::Silk, Scene::Crater, Scene::Nebula, Scene::Eye, Scene::Land,
    Scene::Fountain, Scene::Confetti, Scene::Plumes, Scene::Fire, Scene::Burst, Scene::Speakers, Scene::Beams, Scene::Shell, Scene::Nodes, Scene::Rope, Scene::Current, Scene::Field, Scene::Arcs};
constexpr int kGroups = 4, kGroupFrom[kGroups + 1] = {0, 8, 18, 28, kShown};
constexpr int placeOf(Scene s) { for (int k = 0; k < kShown; ++k) if (kList[k] == goesWith(s)) return k; return -1; }
constexpr bool listWhole() { for (int k = 0; k < kScenes; ++k) { int n = 0; for (Scene s : kList) n += int(s) == k; if (n != (shelved(Scene(k)) ? 0 : 1)) return false; } return true; }
static_assert(listWhole());
const char* sceneName(Scene s);
enum class Order { Music, Random, Row }; // which place comes next: by the kind of music, any, one after the other as they stand in kList

// Decides what the particles do from what the music does: calm, the cover holds together; louder,
// it drifts apart; a silence then a hit, and everything goes off.
class Conductor {
public:
    void step(double dt, const Features& f);
    void setPalette(const QVector3D* c, float colourful = 1) { for (int k = 0; k < 3; ++k) cover_[k] = c[k]; colourful_ = colourful; }
    void force(int scene) { forced_ = scene; age_ = 0; if (scene >= 0) enter(Scene(scene)); } // -1: on its own again
    void allow(int scene, bool on) { off_[scene] = !on; } // whether it may come by itself; with force() it is shown all the same
    void setOrder(Order o, quint32 salt) { order_ = o; salt_ = salt; }
    int forced() const { return forced_; }
    void next(int by); // another scene now, by hand: chosen by itself going on (by > 0, not held), or the one beside in the list
    void drop();
    void newSong(int logos, int genre = -1, bool clear = true); // a cover was put up; with a mark, the show opens with it. clear: it has a subject that can stand somewhere by itself
    void setLogos(int n) { logo_ = n > 0; marks_ = n; look.markPick = 0; }
    void setSigns(const std::vector<Sign>& s) { wall_.setSigns(s); }
    void setSubject(const QVector3D& centre, const QVector3D& reach, float aspect); // see CoverData
    Kind kind() const { return kind_; }
    void forceKind(int k) { forcedKind_ = k; if (k >= 0) kind_ = Kind(k); }
    QString heard() const; // what kind_ was judged by
    int drops() const { return drops_; }
    // The easter egg: ILLENIUM & Zeds Dead ft. Mako, I'll Come Running, as in ILLENIUM's Sphere show (10:10.8 to 14:12 of the
    // recording). It takes over the picture while that song plays. at: how far into the song (-1: the player does not say).
    // at: how far into the song the player says it is, at the moment `wall` (seconds of nowSeconds()); -1 it does not say.
    void egg(bool on, double at = -1, bool playing = true, double wall = -1, double length = 0);
    bool eggKnows() const { return egg_ && songWall_ > 0; }   // the player tells where the song is
    double eggSongAt(double wall) const;                      // where, by the player alone (without eggNudge), at that moment
    void eggNudge(double ahead, double sure);                 // what the sound says: the song is this much further than the player says
    double eggClock() const { return wasAt_; } // the song's second the picture is at
    double eggOffset() const { return far_ + corr_; }
    double eggFar() const { return far_; }     // the coarse part of it: the player is wrong by seconds
    double eggToldAt() const { return toldAt_; } // when the player last said the song was moved
    // The sound says the song is at `at` at the moment `wall` (Follow): it was put forward or back, or the player does not say where it is, or says it wrongly.
    void eggMoved(double at, double wall);
    double eggHeard() const { return heard_; }
    // Which song it is: 0 I'll Come Runnin', 1 Good Things Fall Apart vs. Sad Songs, 2 Good Things Fall Apart (Live Edit), 3 Go Back. Before egg(true).
    void eggSong(int which) { if (which != eggWhich_ && egg_) { egg(false); straight_ = true; } eggWhich_ = which; }
    int eggSong() const { return eggWhich_; }
    void eggTest(double from) { straight_ = true; egg(true, -1); eggFixed_ = true; show_ = from; } // pictures: the show's own clock from there, nothing heard moves it
    bool egging() const { return egg_; }
    // An easter egg does not cut in: what is there goes dark first (step), and while the program's own opening runs it waits for that.
    // What is said of its song meanwhile is kept (asked_), so it comes in at the right place.
    void eggLater(bool later) { later_ = later; }
    bool eggWaits() const { return asked_.on; }
    void setMild(bool mild) { mild_ = mild; } // no hard flicker
    // A song that was heard before (Recall.h): its parts, and where in it we are (each picture; below 0: not known). Then the great parts begin when they begin,
    // what leads up to them is known to be a build, the same chorus has the same place, and the last great one the greatest.
    void setParts(std::vector<Part> parts) { parts_ = std::move(parts); begun_ = quieted_ = -1; placeFor_.clear(); due_ = -1; }
    void songAt(double at) { tuneAt_ = at; }
    bool led() const { return led_; }
    int partNow() const { return partNow_; }
    void setDome(bool ready) { domeReady_ = ready; } // Dome has made its places
    void setAspect(float wide) { aspect_ = wide; } // the window's width by its height
    double eggTime() const { return show_; }
    // By hand: never so far round that the side of the subject or a large empty part of the picture shows, and back to the front
    // by itself a little after one lets go (step). Never so far out that nothing is left to see.
    void orbit(float yaw, float pitch, float zoom)
    {
        if (yaw != 0 || pitch != 0) sinceUser_ = 0;
        userYaw_ = std::clamp(userYaw_ + yaw, -0.50f, 0.50f);
        userPitch_ = std::clamp(userPitch_ + pitch, -0.30f, 0.30f);
        userZoom_ = std::min(1.45f, std::max(0.50f, userZoom_ * zoom));
    }
    Scene scene() const { return scene_; }
    bool dark() const { return dark_; }
    bool leaving() const { return look.dome && !domeOf(scene_); } // still seen over the next place: what it costs is not that one's
    float energy() const { return slow_; }
    Look look;

private:
    void enter(Scene s);
    void dome(double dt, const Features& f);
    DomeDirector director_;
    std::vector<Part> parts_; std::map<int, int> placeFor_; // which place a kind of loud part has
    double tuneAt_ = -1; bool led_ = false; float hatNow_ = 0, hatWas_ = 0; double offBar_ = 0, toLoud_ = 1e9; int partNow_ = -1, begun_ = -1, quieted_ = -1, due_ = -1; // due_: the place that is to come, whatever the lists say
    void lead(const Features& f);
    Scene finale() const;
    bool mild_ = true, domeReady_ = false, domeDrop_ = false, domeLate_ = false;
    float domeIn_ = 0;
    double domeSwift_ = 0.45;
    double openAt_ = 9, openFor_ = 0; bool openOver_ = false; // a place opens out of the middle: since when, how long that takes, over the scene before or out of the black
    double turnAge_ = 0, turnBar_ = 0;                        // since the last name or mark of the song; the bar
    void nextTurn() { ++look.domePick; turnAge_ = 0; }
    void running(double dt, const Features& f);
    int eggWhich_ = 0;
    struct Asked { bool on = false, playing = true; double at = -1, wall = -1, length = 0; } asked_;
    bool later_ = false, straight_ = false; // straight_: at once (from one egg to another, pictures)
    double leave_ = 0;
    bool egg_ = false, eggFixed_ = false, eggHeard_ = false; // eggHeard_: a drop came (drop() or a sudden loud bass)
    double show_ = 0, heard_ = 0, eggOff_ = 610.8, eggHold_ = 0, sinceEggDrop_ = 99, eggAge_ = 0; // heard_: how far into the song, by the player when it says, else by the clock
    int eggDrops_ = 0, pulseN_ = 0, flickN_ = 0;
    double eggPulse_ = 9, sweepAge_ = 99, flickAge_ = 9;
    float eggBass_ = 0;
    double songAt_ = 0, songWall_ = -1, songLength_ = 0, corr_ = 0, far_ = 0, toldAt_ = -1, leapAge_ = 9, wasAt_ = -1; // the player's last word; what the sound has said on top
    bool songPlaying_ = true;
    float aspect_ = 16.f / 9;
    bool bySound_ = false;
    int nudges_ = 0;
    std::vector<double> aheads_;
    void nextMark() { if (marks_ > 1) look.markPick = (look.markPick + 1) % marks_; }
    int marks_ = 0, signBeats_ = 0;
    bool clear_ = true, swapped_ = false;
    float top_ = 1, foot_ = -1, side_ = 1; // of the subject, half the cover's height is 1; side_: how far it reaches to a side
    void lightBalls(double dt, const Features& f, const QVector3D* lead, bool here);
    struct Ball { float x, y, z, most; double age = 99, life = 1; bool swells; QVector3D color; } balls_[6];
    int nextBall_ = 0;
    double sinceBall_ = 9, sinceSwell_ = 9;
    quint32 dice_ = 12345;
    float chance() { dice_ = dice_ * 747796405u + 2891336453u; const quint32 w = ((dice_ >> ((dice_ >> 28) + 4)) ^ dice_) * 277803737u; return float((w >> 22) ^ w) / 4294967296.f; }
    Scene scene_ = Scene::Form;
    int forced_ = -1;
    double t_ = 0, age_ = 0, quiet_ = 0, sand_ = 0, sinceBurst_ = 9, loudFor_ = 0, letGo_ = 0.3, sinceDrop_ = 99, thin_ = 0;
    float hitPeak_ = 0.5f, low_ = 0, pulse_ = 0, again_ = 0, recent_ = 0;
    bool dropped_ = false, logo_ = false;
    bool part_ = false, partDrop_ = false; // a loud part goes on (a drop, or a chorus): the place stays until it is over; it began with a drop
    double partFor_ = 0, partRest_ = 0;    // since when; for how long there was no bass, or a build
    double intro_ = 99;
    float apart_ = 0;
    int markHits_ = 0;
    double hold_ = 0;
    int drops_ = 0;
    Wall wall_;
    Scene heavyOne() const;
    bool may(Scene s) const { return !off_[int(s)] && !shelved(s) && (!domeOf(s) || domeReady_); }
    bool opens() const { return logo_ && !off_[int(Scene::Bolt)]; } // a song begins with the artist's mark
    bool anyPlace() const; // is there one left that may come
    Scene quietOne(bool drift) const; // the cover itself, whole or a little loose, whichever may come
    bool off_[kScenes] = {};
    Order order_ = Order::Music;
    quint32 salt_ = 0;
    void another();
    void twins(double dt, const Features& f, bool cuts);
    void feathers(double dt, const Features& f, bool cuts);
    void rope(double dt, const Features& f, bool cuts);
    void nodes(double dt, const Features& f, const QVector3D* lead, bool cuts);
    void placeNodes(bool near);
    void placeAlone();
    void placeWide();
    bool placeStyle(int style); // false: that one is the plain close or far one, see placeNodes
    int nearStyle_ = 0, farStyle_ = 1, nearBeats_ = 0;
    void placeBoth();
    void ripple(const Features& f);
    float nodeWait_[Look::kNodes] = {}, nodeRest_[Look::kNodes] = {}; // the light on its way to a ball; what it keeps while nothing happens
    float nodeStrike_ = 1;
    int nodeStage_ = 0; // in a build: 0 close, 1 the wide one, 2 glitter
    double burning_ = 0, sinceBuild_ = 9;
    float slower_ = 0; // how loud it was some seconds ago
    bool built_ = false;
    double alone_ = 0;
    int nodeBeats_ = 0;
    int nodeWay_ = 0; // 0 the balls and their net, 1 one ball alone, 2 every ball another colour, 3 a build: all of it, then nothing, 4 light that goes from ball to ball
    QVector3D nodeColor_[Look::kNodes], mixed_[6]; // mixed_: the colours they take then
    void current(double dt, const Features& f, bool cuts);
    void shell(double dt, const Features& f, bool cuts);
    void field(double dt, const Features& f, bool cuts);
    void arcs(double dt, const Features& f, bool cuts);
    bool struck(double dt, const Features& f, bool halves, bool here, double least); // a drum, or where one would be
    double sinceLit2_ = 9, sinceDrum_ = 9, waveAge_[2] = {9, 9}, pulseAge_[8] = {99, 99, 99, 99, 99, 99, 99, 99};
    int lights_ = 0, waves_ = 0, pulses_ = 0, between_ = 0, waveTint_[2] = {0, 1};
    bool waveStrong_ = false;
    double sinceWave_ = 9, idleFor_ = 0;
    float waveSide_[2] = {1, 1};
    float pushed_ = 0, shellLight_[6] = {}, waveHard_[2] = {}, pulseHard_[8] = {}, pulseOwn_[8] = {};
    double sinceTorn_ = 9, curlFor_ = 0, sinceNodes_ = 9, sinceStroke_ = 9;
    int ropeBeats_ = 0, strokes_ = 0, strokesBetween_ = 0;
    bool curled_ = false, nodesNear_ = false, halfDue_ = false, strokeDue_ = false;
    float curl_ = 0, torn_ = 0, nodeLit_[Look::kNodes] = {}, charge_[2] = {};
    int nodeTint_[Look::kNodes] = {}, nodeCount_ = 0, nodeTurns_ = 0;
    double sinceRing_ = 99, beforeRing_ = 99, sinceSurf_ = 9;
    int rings_ = 0;
    bool ringNow_ = false;
    void keepTime(double dt, const Features& f);
    double pos_ = 0, posTo_ = 0, phrase_ = 0;       // the beat clock; where it glides to while the beat is not known; where the phrase began
    double gaps_[5] = {9, 9, 9, 9, 9}, sinceHit_ = 9, rollFor_ = 0, sinceRoll_ = 9, rollGap_ = 0.2; // strokes that come evenly and fast
    int sameKick_ = 0, sameSnare_ = 0;
    bool ready_ = false; // a roll has gone on long enough: the drop may come
    float build_ = 0, corePulse_ = 0;
    double lastIn_ = 0;
    float full_ = 1;
    int been_[8] = {-1, -1, -1, -1, -1, -1, -1, -1}, been1_ = 0; // the last places
    int challenger_ = -1, won_ = 0; // another kind of music has to win some times in a row
    double twinsAge_ = 0, twinsClock_ = 0, sinceLit_ = 9; // since they are there; their show from the moment they go off; since they were last lit by a beat
    bool twinsOut_ = false, twinsLoud_ = false; // they went off; with the drop, or every other time, the loud part comes first
    int twinsSeen_ = 0;
    void judge(double dt, const Features& f);
    Kind kind_ = Kind::Band;
    int forcedKind_ = -1, genre_ = -1;
    double hitAt_[6] = {-9, -9, -9, -9, -9, -9}, listened_ = 0, sinceJudged_ = 0;
    float grid_[24] = {}, rate_ = 0, four_ = 0, deep_ = 0.5f, beat_ = 0;
    float melt_ = 0;
    double melts_ = 0;
    int meltIn_ = 6;
    float peak_ = 0.6f, fast_ = 0, slow_ = 0;
    bool dark_ = false;
    int hits_ = 0, heavy_ = 0, palette_ = 0;
    float punch_ = 0, flash_ = 0, shake_ = 0, release_ = 0, white_ = 0;
    float bright_ = 1, accent_ = 0, duck_ = 0, duckNext_ = 0, rest_ = 1;
    double sinceAccent_ = 9, duckHold_ = 0;
    int accents_ = 0;
    double travel_ = 0, run_ = 0, ahead_ = 0, sinceRun_ = 9;
    double calmFor_ = 0;
    float calm_ = 0;
    bool opened_ = false;
    double cut_ = -1; // changing to another place: the old one goes, black, the new one is there with the next beat
    Scene next_ = Scene::Form;
    float black_ = 0;
    double slowly_ = 0;
    float swayBy_ = 1;
    double veil_ = 0; // dark for a moment while everything moves from the mark to the cover or back
    bool shown_ = true;
    float spring_ = 28, damping_ = 4;
    float userYaw_ = 0, userPitch_ = 0, userZoom_ = 1;
    double sinceUser_ = 99;
    QVector3D cover_[3] = {{1, 1, 1}, {1, 1, 1}, {1, 1, 1}}; float colourful_ = 1;
    float scale_ = 1;
};

// A song that is only numbers (no sound): quiet start, a build, a silence, a drop, a break, again.
class Synth {
public:
    explicit Synth(double perMinute = 140) : beat_(60.0 / perMinute) {}
    void play(Kind k) { kind_ = int(k); beat_ = 60.0 / (k == Kind::Hard ? 145 : k == Kind::Dance ? 126 : k == Kind::Soft ? 72 : 104); } // another made-up song
    Features next(double dt);
    double time() const { return t_; }

private:
    Features other(double dt);
    int kind_ = -1;
    double beat_, t_ = 0;
    long long last_ = -1;
    float bass_ = 0, high_ = 0;
};
