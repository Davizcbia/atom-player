#include "Conductor.h"
#include <chrono>
#include <QColor>
#include <algorithm>
#include <cmath>

const char* sceneName(Scene s)
{
    switch (s) {
    case Scene::Form: return "form";
    case Scene::Drift: return "drift";
    case Scene::Shatter: return "shatter";
    case Scene::Arch: return "arch";
    case Scene::Sand: return "sand";
    case Scene::Threads: return "threads";
    case Scene::Bowl: return "bowl";
    case Scene::Strings: return "strings";
    case Scene::Rings: return "rings";
    case Scene::Dome: return "dome";
    case Scene::Fountain: return "fountain";
    case Scene::Confetti: return "confetti";
    case Scene::Plumes: return "plumes";
    case Scene::Mark: return "mark";
    case Scene::Stars: return "stars";
    case Scene::Beams: return "beams";
    case Scene::Nebula: return "nebula";
    case Scene::Speakers: return "speakers";
    case Scene::Orbs: return "orbs";
    case Scene::Eye: return "eye";
    case Scene::Land: return "land";
    case Scene::Lamps: return "lamps";
    case Scene::Screens: return "screens";
    case Scene::Warp: return "warp";
    case Scene::Halo: return "halo";
    case Scene::Hole: return "hole";
    case Scene::Galaxy: return "galaxy";
    case Scene::Burst: return "burst";
    case Scene::Aurora: return "aurora";
    case Scene::Feathers: return "feathers";
    case Scene::Rope: return "rope";
    case Scene::Nodes: return "nodes";
    case Scene::Current: return "current";
    case Scene::Shell: return "shell";
    case Scene::Field: return "field";
    case Scene::Arcs: return "arcs";
    case Scene::Gate: return "gate";
    case Scene::Vault: return "vault";
    case Scene::Giant: return "giant";
    case Scene::Bolt: return "bolt";
    case Scene::Pillars: return "pillars";
    case Scene::Cocoon: return "cocoon";
    case Scene::Gates: return "gates";
    case Scene::Crater: return "crater";
    case Scene::Silk: return "silk";
    case Scene::Lantern: return "lantern";
    case Scene::Planets: return "planets";
    case Scene::Neon: return "neon";
    case Scene::Nave: return "nave";
    case Scene::Fire: return "fire";
    case Scene::Portal: return "portal";
    }
    return "";
}

namespace {
float towards(float from, float to, double dt, double seconds) { return from + (to - from) * float(1 - std::exp(-dt / seconds)); }
// The places each kind of music goes through, in this order.
const std::vector<Scene>& placesOf(Kind k)
{
    using S = Scene;
    static const std::vector<Scene> all[4] = {
        {S::Gate, S::Shatter, S::Portal, S::Shell, S::Fire, S::Rope, S::Pillars, S::Lantern, S::Warp, S::Vault, S::Field, S::Bolt, S::Nave, S::Crater, S::Silk, S::Planets, S::Cocoon, S::Giant, S::Current, S::Speakers, S::Screens, S::Halo, S::Nodes, S::Feathers, S::Arch, S::Aurora, S::Hole, S::Threads, S::Burst, S::Plumes, S::Eye, S::Galaxy, S::Beams, S::Nebula, S::Land, S::Dome, S::Sand, S::Stars},
        {S::Lantern, S::Arch, S::Portal, S::Field, S::Vault, S::Silk, S::Nave, S::Gate, S::Nodes, S::Planets, S::Crater, S::Pillars, S::Fire, S::Halo, S::Bolt, S::Shell, S::Cocoon, S::Feathers, S::Giant, S::Rope, S::Screens, S::Warp, S::Current, S::Aurora, S::Burst, S::Dome, S::Galaxy, S::Beams, S::Hole, S::Land, S::Speakers, S::Eye, S::Stars, S::Confetti, S::Shatter, S::Threads},
        {S::Crater, S::Feathers, S::Nave, S::Planets, S::Cocoon, S::Silk, S::Giant, S::Arcs, S::Lantern, S::Pillars, S::Galaxy, S::Aurora, S::Bolt, S::Nodes, S::Nebula, S::Vault, S::Field, S::Land, S::Screens, S::Dome, S::Burst, S::Hole, S::Fountain, S::Stars, S::Confetti, S::Plumes, S::Sand, S::Eye},
        {S::Portal, S::Silk, S::Planets, S::Cocoon, S::Shell, S::Lantern, S::Crater, S::Bolt, S::Nave, S::Giant, S::Fire, S::Feathers, S::Pillars, S::Arcs, S::Vault, S::Galaxy, S::Nodes, S::Gate, S::Field, S::Rope, S::Aurora, S::Current, S::Screens, S::Halo, S::Fountain, S::Burst, S::Warp, S::Hole, S::Dome, S::Beams, S::Confetti, S::Land, S::Threads, S::Nebula, S::Plumes, S::Shatter, S::Sand, S::Stars}};
    return all[int(k)];
}
// How each of them moves. accent: how strong the flashes are; duck: how dark it goes after one; fade: how slowly one fades;
// stay, most: seconds a place is there; cuts: the next place is there at once, with a beat; sway: how much the camera moves.
struct Manner { float accent, duck, fade; double stay, most; bool cuts; float sway; };
const Manner& mannerOf(Kind k)
{
    static const Manner all[4] = {{1.f, 1.f, 1.f, 24, 50, true, 1.f}, {0.9f, 0.65f, 1.1f, 24, 50, true, 0.9f}, {0.4f, 0.f, 2.6f, 30, 60, false, 0.7f}, {0.75f, 0.35f, 1.6f, 24, 50, true, 0.85f}};
    return all[int(k)];
}
bool canMelt(Scene s) { return s == Scene::Arch || s == Scene::Dome || s == Scene::Speakers || s == Scene::Rings || s == Scene::Land; }
// Places that are put together slowly when they come (the others are there at once, in a flash).
bool grows(Scene s) { return s == Scene::Dome || s == Scene::Fountain || s == Scene::Confetti || s == Scene::Nebula || s == Scene::Bowl || s == Scene::Orbs || s == Scene::Eye || s == Scene::Land || s == Scene::Hole; }
bool isBig(Scene s) { return s != Scene::Form && s != Scene::Drift; }
// Where the light is hard: flashes are over at once. In the others they fade.
bool strobes(Scene s) { return s == Scene::Arch || s == Scene::Plumes || s == Scene::Beams || s == Scene::Stars || s == Scene::Rings || s == Scene::Strings || s == Scene::Shatter || s == Scene::Speakers || s == Scene::Eye || s == Scene::Lamps || s == Scene::Warp || s == Scene::Current; }
// Where the light goes in phrases with the music (see step).
bool phrases(Scene s) { return s == Scene::Arch || s == Scene::Lamps || s == Scene::Speakers || s == Scene::Beams || s == Scene::Strings || s == Scene::Plumes || s == Scene::Rings; }
int shapeOf(Scene s) { return s == Scene::Bowl ? 1 : s == Scene::Arch ? 2 : s == Scene::Strings ? 3 : s == Scene::Rings ? 4 :
           s == Scene::Dome ? 5 : s == Scene::Fountain ? 6 : s == Scene::Confetti ? 7 : s == Scene::Plumes ? 8 : s == Scene::Mark ? 9 : s == Scene::Stars ? 10 : s == Scene::Beams ? 11 : s == Scene::Nebula ? 12 : s == Scene::Speakers ? 13 :
           s == Scene::Orbs ? 14 : s == Scene::Eye ? 15 : s == Scene::Land ? 16 : s == Scene::Lamps ? 17 : s == Scene::Screens ? 18 : s == Scene::Warp ? 19 : s == Scene::Halo ? 20 : s == Scene::Hole ? 22 : s == Scene::Galaxy ? 23 : s == Scene::Burst ? 24 : s == Scene::Aurora ? 25 : s == Scene::Feathers ? 26 : s == Scene::Rope ? 27 : s == Scene::Nodes ? 28 : s == Scene::Current ? 29 : s == Scene::Shell ? 30 : s == Scene::Field ? 31 : s == Scene::Arcs ? 32 : 0; }
}

const char* kindName(Kind k) { return k == Kind::Hard ? "hard" : k == Kind::Dance ? "dance" : k == Kind::Soft ? "soft" : "band"; }

int kindOfGenre(const QString& genre)
{
    const QString g = genre.toLower();
    auto has = [&](std::initializer_list<const char*> words) { for (const char* w : words) if (g.contains(QString::fromUtf8(w))) return true; return false; };
    if (has({"dubstep", "bass", "jungle", "trap", "metal", "hip-hop", "hip hop", "rap", "hardcore", "punk", "嘻哈", "说唱", "金属"})) return int(Kind::Hard);
    if (has({"house", "techno", "trance", "disco", "dance", "舞曲"})) return int(Kind::Dance);
    if (has({"classical", "ambient", "acoustic", "singer", "folk", "jazz", "soundtrack", "new age", "piano", "lullab", "古典", "民谣", "爵士", "原声", "轻音乐"})) return int(Kind::Soft);
    if (has({"pop", "rock", "alternative", "indie", "country", "r&b", "soul", "funk", "latin", "流行", "摇滚", "另类"})) return int(Kind::Band);
    return -1;
}

bool Conductor::anyPlace() const
{
    for (int k = 0; k < kScenes; ++k) if (isBig(Scene(k)) && may(Scene(k))) return true;
    return false;
}
Scene Conductor::quietOne(bool drift) const
{
    const Scene a = drift ? Scene::Drift : Scene::Form, b = drift ? Scene::Form : Scene::Drift;
    return may(a) ? a : may(b) ? b : Scene::Form;
}
Scene Conductor::heavyOne() const
{
    if (due_ >= 0 && may(Scene(due_))) return Scene(due_);
    std::vector<Scene> all; // all that may come
    if (order_ == Order::Music) for (Scene s : placesOf(kind_)) if (may(s)) all.push_back(s);
    if (all.size() < 8) // any other order; or only a few were left on: then all of these, also those that do not go with the music
        for (int k = 0; k < kScenes; ++k) if (isBig(Scene(k)) && may(Scene(k)) && std::find(all.begin(), all.end(), Scene(k)) == all.end()) all.push_back(Scene(k));
    if (all.empty()) return Scene::Form;
    if (!clear_) { // these are nothing without a subject
        std::vector<Scene> good;
        for (Scene s : all) if (s != Scene::Threads && s != Scene::Confetti) good.push_back(s);
        if (!good.empty()) all = good;
    }
    const int n = int(all.size()), last = been_[(been1_ + 7) % 8];
    if (order_ == Order::Row) {
        std::sort(all.begin(), all.end(), [](Scene a, Scene b) { return placeOf(a) < placeOf(b); });
        const int from = last < 0 ? -1 : placeOf(Scene(last));
        for (Scene s : all) if (placeOf(s) > from) return s;
        return all[0];
    }
    if (order_ == Order::Random) { // any but the last ones
        std::vector<Scene> left;
        for (Scene s : all) {
            bool lately = false;
            for (int j = 0; j < std::min(8, n / 2); ++j) lately |= been_[(been1_ + 7 - j + 8) % 8] == int(s);
            if (!lately && (n == 1 || int(s) != last)) left.push_back(s);
        }
        quint32 h = (quint32(heavy_) + salt_) * 2654435761u;
        h = (h ^ (h >> 15)) * 2246822519u;
        return left.empty() ? all[0] : left[(h ^ (h >> 13)) % left.size()];
    }
    for (size_t k = 0; k < all.size(); ++k) { // the lists change with the music: none of the last eight places again
        const Scene s = all[(heavy_ + k) % all.size()];
        if (std::find(std::begin(been_), std::end(been_), int(s)) == std::end(been_)) return s;
    }
    for (int k = 0; k < n; ++k) if (int(all[(heavy_ + k) % n]) != last) return all[(heavy_ + k) % n];
    return all[0];
}

void Conductor::next(int by)
{
    intro_ = 99; // by hand: the opening with the artist's mark is over
    opened_ = false;
    if (forced_ < 0 && by > 0 && anyPlace()) { another(); age_ = 0; enter(heavyOne()); return; } // as it would have gone on, only now
    bool any = false;
    for (int k = 0; k < kScenes; ++k) any |= may(Scene(k));
    int k = int(scene_);
    for (int i = 0; i < kScenes; ++i) {
        k = (k + (by < 0 ? -1 : 1) + kScenes) % kScenes;
        if (any ? may(Scene(k)) : !shelved(Scene(k))) break;
    }
    if (forced_ >= 0) { force(k); return; } // held: the next one is held
    age_ = 0;
    enter(Scene(k));
}

void Conductor::another()
{
    ++heavy_;
    if (heavyOne() == scene_) ++heavy_; // the lists change with the music: never the same place again
}

QString Conductor::heard() const
{
    return QStringLiteral("%1: %2 beats/s, steady %3, bass %4%5").arg(QLatin1String(kindName(kind_))).arg(rate_, 0, 'f', 1).arg(four_, 0, 'f', 2).arg(deep_, 0, 'f', 2)
        .arg(genre_ < 0 ? QString() : QStringLiteral(", genre says ") + QLatin1String(kindName(Kind(genre_))));
}

// From the beats alone: how many there are, whether they come evenly like a four-to-the-floor drum, and how much of the
// sound is bass. The genre the player names, if it does, only tips the scale.
void Conductor::judge(double dt, const Features& f)
{
    const float fadeOut = float(std::exp(-dt / 18));
    const bool full = slow_ > 0.6f; // nothing to learn from silence or from a quiet break
    if (full) {
        rate_ *= fadeOut;
        for (float& g : grid_) g *= fadeOut;
        deep_ = towards(deep_, f.deep, dt, 6);
        listened_ += dt;
    }
    if (f.hit > 0.4f && full) {
        rate_ += 1 / 18.f;
        for (double was : hitAt_) { // every distance to the last beats, brought into one octave
            double d = t_ - was;
            if (d < 0.25 || d > 2.2) continue;
            while (d >= 0.70) d /= 2;
            while (d < 0.35) d *= 2;
            grid_[std::clamp(int(std::log2(d / 0.35) * 24), 0, 23)] += f.hit;
        }
        int top = 0;
        for (int k = 1; k < 24; ++k) if (grid_[k] > grid_[top]) top = k;
        beat_ = 0.35f * float(std::exp2((top + 0.5) / 24));
        const double d = t_ - hitAt_[0];
        if (f.sure > 0.5f) four_ += (std::clamp(1.3f * f.four, 0.f, 1.f) - four_) * 0.07f;
        else if (d < 1.2) four_ += ((std::abs(d / beat_ - 1) < 0.09 && beat_ > 0.39f && beat_ < 0.58f ? 1.f : 0.f) - four_) * 0.07f;
        for (int k = 5; k > 0; --k) hitAt_[k] = hitAt_[k - 1];
        hitAt_[0] = t_;
    }
    sinceJudged_ += dt;
    if (forcedKind_ >= 0 || listened_ < 8 || sinceJudged_ < 5) return;
    sinceJudged_ = 0;
    const float rate = rate_ / float(1 - std::exp(-listened_ / 18)); // it starts from nothing
    const float few = std::clamp((1.35f - rate) / 0.7f, 0.f, 1.f), bass = std::clamp((deep_ - 0.35f) / 0.3f, 0.f, 1.f);
    float say[4];
    say[int(Kind::Soft)] = few * (1.15f - 0.4f * bass);
    say[int(Kind::Dance)] = std::clamp((four_ - 0.55f) / 0.25f, 0.f, 1.f) * (1 - 0.6f * few);
    say[int(Kind::Hard)] = (1 - few) * (0.35f + 0.5f * bass) * (1 - 0.5f * four_);
    say[int(Kind::Band)] = (1 - few) * (0.75f - 0.5f * bass) * (1 - 0.5f * four_);
    if (genre_ >= 0) say[genre_] += 0.4f;
    say[int(kind_)] += listened_ > 30 ? 0.3f : 0.1f;
    const int best = int(std::max_element(say, say + 4) - say);
    if (best == int(kind_)) { challenger_ = -1; return; }
    // It is the song that is judged, not the part that is playing: later on another kind has to win for 20 seconds.
    won_ = best == challenger_ ? won_ + 1 : 1;
    challenger_ = best;
    if (listened_ < 25 || won_ >= 4) { kind_ = Kind(best); challenger_ = -1; }
}

// The beat clock, and the roll before a drop: strokes of one kind that come evenly, two or four to a beat.
void Conductor::keepTime(double dt, const Features& f)
{
    const bool known = f.sure > 0.5f && f.bpm > 30;
    const double beat = known ? 60.0 / f.bpm : 0.43;
    if (known) {
        pos_ += dt / beat;
        if (f.onBeat && f.hit > 0) pos_ += (std::round(pos_) - pos_) * 0.6;
        posTo_ = std::round(pos_);
        // Where the bars are known every fourth beat of the clock is the first of one. It is put right only when nobody sees it: between two places, or after it was wrong for long.
        if (f.bar >= 0) {
            const int off = ((f.bar - int((long long)std::floor(pos_ + 0.02) % 4)) % 4 + 4) % 4; offBar_ = off ? offBar_ + dt : 0;
            if (off && offBar_ > (cut_ >= 0 || !isBig(scene_) ? 0.7 : 6)) { pos_ += off; posTo_ += off; phrase_ += off; offBar_ = 0; }
        }
    } else {
        if (f.hit > 0.3f && sinceHit_ > 0.2) posTo_ = std::min(posTo_, std::floor(pos_ + 0.5) + 1) + 1;
        pos_ += (posTo_ - pos_) * (1 - std::exp(-dt / 0.07));
    }
    look.beatAt = pos_;
    sinceHit_ += dt;
    sinceRoll_ += dt;
    corePulse_ *= float(std::exp(-dt / 0.10));
    if (f.hit > 0.2f && sinceHit_ > 0.05) {
        for (int k = 4; k > 0; --k) gaps_[k] = gaps_[k - 1];
        gaps_[0] = sinceHit_;
        sinceHit_ = 0;
        // Two to a beat must all be the same drum: a kick and an open hat in turn are a dance beat, no roll. Four to a beat are one anyway.
        sameKick_ = f.kick > 0 || f.snare <= 0 ? sameKick_ + 1 : 0;
        sameSnare_ = f.snare > 0 || f.kick <= 0 ? sameSnare_ + 1 : 0;
        double mean = 0, worst = 0;
        for (double g : gaps_) mean += g / 5;
        for (double g : gaps_) worst = std::max(worst, std::abs(g / mean - 1));
        if (mean < 0.62 * beat && mean > 0.05 && worst < 0.25 && (mean < 0.31 * beat || std::max(sameKick_, sameSnare_) >= 6)) {
            if (sinceRoll_ > 1) rollFor_ = 5 * mean;
            else rollFor_ += gaps_[0];
            sinceRoll_ = 0;
            rollGap_ = mean;
        }
        if (build_ > 0.05f) corePulse_ = 1;
    }
    if (sinceRoll_ > 2.5) { rollFor_ = 0; ready_ = false; }
    if (rollFor_ > 1.3 && rollFor_ < 14) ready_ = true;
    if (rollFor_ >= 14) ready_ = false; // so long is no build
    const bool rolling = rollFor_ > 0 && rollFor_ < 14 && sinceRoll_ < std::max(0.3, 2.2 * rollGap_) && kind_ != Kind::Soft;
    const float fast = rollGap_ < 0.31 * beat ? 1.f : 0.6f; // four to a beat, or two
    build_ = towards(build_, rolling ? fast * float(std::min(1.0, 0.5 + rollFor_ / 5)) : dark_ ? build_ : 0.f, dt, rolling ? 0.35 : 0.12);
    look.build = build_;
    look.core = build_ * (0.25f + 0.75f * corePulse_) * (dark_ ? 0.f : 1.f);
}

void Conductor::enter(Scene s)
{
    if (s == scene_ && age_ > 0) return;
    if (isBig(s)) been_[been1_++ % 8] = int(s);
    if (isBig(s) && intro_ >= 6) nextMark(); // several artists, or a name and an emblem: in turn
    signBeats_ = 0;
    if (domeOf(scene_) && !domeOf(s)) nextTurn(); // unseen; the next of the places has the next name
    if (forced_ < 0 && cut_ < 0 && !dark_ && sinceDrop_ > 0.1 && t_ > 1 && (s == Scene::Mark || scene_ == Scene::Mark || s == Scene::Screens || scene_ == Scene::Screens)) veil_ = 0.75;
    scene_ = s;
    age_ = 0;
    if (s == Scene::Galaxy) { twinsAge_ = twinsClock_ = 0; twinsOut_ = false; sinceLit_ = 9; twinsLoud_ = ++twinsSeen_ % 2 == 0; }
    if (s == Scene::Feathers) { sinceRing_ = beforeRing_ = 99; sinceSurf_ = 9; rings_ = 0; ringNow_ = true; look.ring[1] = 0; }
    if (s == Scene::Rope) { sinceTorn_ = 9; ropeBeats_ = 0; curled_ = false; curl_ = 0; curlFor_ = 0; }
    if (s == Scene::Nodes) { sinceNodes_ = 9; nodeCount_ = 0; halfDue_ = false; nodeWay_ = 0; }
    if (s == Scene::Shell) { lights_ = 0; sinceLit2_ = 9; std::fill(std::begin(shellLight_), std::end(shellLight_), 0.f); }
    if (s == Scene::Field) { waveAge_[0] = waveAge_[1] = 9; }
    if (s == Scene::Arcs) { std::fill(std::begin(pulseAge_), std::end(pulseAge_), 99.0); pulses_ = 0; }
    if (s == Scene::Shell || s == Scene::Field || s == Scene::Arcs) { sinceDrum_ = 9; between_ = 0; }
    if (s == Scene::Current) { sinceStroke_ = 9; charge_[0] = charge_[1] = 0; strokeDue_ = false; }
    if (const int w = domeOf(s)) { // out of the black, or with the drop, it is there at once; else it comes up over what was there
        const bool drop = sinceDrop_ < 0.1 && drops_ > 0;
        domeSwift_ = drop || (cut_ >= 0 && black_ > 0.6f) ? 0.02 : 0.45;
        const bool from = look.dome && domeIn_ > 0.5f && look.dome != w;
        director_.enter(w, drop);
        openFor_ = 0;
        if (drop && from) director_.over(0.42); // the place before comes at us and is gone past
        else if (drop) { openFor_ = 0.42; openAt_ = 0; openOver_ = true; }
        else if (domeSwift_ < 0.1) { openFor_ = 0.6; openAt_ = -1e9; openOver_ = false; } // with the light
        if (domeIn_ < 0.02f || domeSwift_ < 0.1) look.dome = w;
    }
    phrase_ = std::round(pos_);
    if (s == Scene::Screens) wall_.begin(sinceDrop_ < 0.1 && drops_ > 0);
    sand_ = 0;
    if (s == Scene::Sand) { look.sandOrder = 1; release_ = 0; }
    else if (look.sandOrder > 0 && s != Scene::Sand) { look.sandOrder = 0; }
}

void Conductor::newSong(int logos, int genre, bool clear)
{
    const bool hasLogo = logos > 0;
    marks_ = logos;
    clear_ = clear;
    look.markPick = look.domePick = 0;
    turnAge_ = 0;
    signBeats_ = 0;
    genre_ = genre;
    listened_ = 0;
    if (genre >= 0 && forcedKind_ < 0) kind_ = Kind(genre);
    logo_ = hasLogo;
    intro_ = forced_ < 0 && opens() ? 0 : 99;
    part_ = partDrop_ = false;
    if (forced_ >= 0 && scene_ != Scene(forced_)) enter(Scene(forced_));
    apart_ = 0;
    opened_ = false;
    calmFor_ = 0;
    cut_ = -1;
}

void Conductor::setSubject(const QVector3D& centre, const QVector3D& reach, float aspect)
{
    top_ = reach.y();
    foot_ = std::min(reach.z(), top_ - 0.1f);
    side_ = std::abs(centre.x()) + reach.x();
    const float half = reach.x() / std::max(0.1f, aspect) * 0.5f;
    if (half < 0.02f) { wall_.setSubject(0.5f, 0.45f, 0.28f); return; } // none was found
    const float middle = 0.5f - 0.5f * centre.y(), top = 0.5f - 0.5f * reach.y();
    wall_.setSubject(0.5f + 0.5f * centre.x() / std::max(0.1f, aspect), top + (middle - top) * 0.55f, std::clamp(half * 0.85f, 0.17f, 0.33f));
}

// The places after the Sphere shows: which one is to be seen, and how far it is there. From one to another it goes through black (cut_) or at once with a drop.
void Conductor::dome(double dt, const Features& f)
{
    int here = egg_ ? 0 : domeOf(scene_);
    if (here && !domeReady_) { here = 0; domeLate_ = true; } // asked for by hand before it is made: the cover stands there until then
    else if (domeLate_) { domeLate_ = false; if (here) director_.enter(here, false); }
    if (here && look.dome != here) { if (domeIn_ > 0.02f && domeSwift_ > 0.1) domeIn_ = towards(domeIn_, 0, dt, 0.10); else look.dome = here; }
    if (look.dome == here || !here) domeIn_ = here ? std::min(1.f, domeIn_ + float(dt / domeSwift_)) : cut_ >= 0 && black_ > 0.9f ? 0.f : std::max(0.f, domeIn_ - float(dt / (sinceDrop_ < 0.8 ? 0.6 : 1.1)));
    if (!here && domeIn_ <= 0) look.dome = 0;
    if (here) {
        DomeDirector::Moment m;
        m.dt = dt; m.beat = pos_; m.hit = f.hit; m.kick = f.kick; m.snare = f.snare; m.hat = f.hat; m.sure = f.sure; m.bass = f.bass; m.mid = f.mid; m.high = f.high;
        m.loud = fast_; m.slow = slow_ * (1 - 0.4f * calm_); m.build = build_; m.dark = dark_; m.dropped = domeDrop_; m.gentle = kind_ == Kind::Soft; m.mild = mild_;
        m.fade = 1 - black_; m.yaw = userYaw_; m.pitch = userPitch_; m.zoom = userZoom_;
        const float p[3][3] = {{cover_[0].x(), cover_[0].y(), cover_[0].z()}, {cover_[1].x(), cover_[1].y(), cover_[1].z()}, {cover_[2].x(), cover_[2].y(), cover_[2].z()}};
        director_.colours(p, colourful_);
        director_.step(m);
        // In one of these places one stays long: every sixteen seconds, with a bar, the next name or mark takes the place of the last. Not while something is about to happen.
        turnAge_ += dt;
        const double bar = std::floor(pos_ / 4);
        if (bar != turnBar_ && turnAge_ > (kind_ == Kind::Soft ? 22 : 15) && age_ > 9 && cut_ < 0 && !dark_ && build_ < 0.15f && sinceDrop_ > 5 && toLoud_ > 4) nextTurn();
        turnBar_ = bar;
    }
    domeDrop_ = false;
    const float x = domeIn_;
    look.domeOn = look.dome ? x * x * (3 - 2 * x) : 0.f;
    if (openFor_ > 0 && here) {
        if (openAt_ < 0 && cut_ < 0) openAt_ = 0; // the black ended some other way: a drop, another song
        openAt_ += dt;
        const double a = std::clamp(openAt_ / openFor_, 0.0, 1.0);
        director_.shot.open = float(1 - (1 - a) * (1 - a));
        director_.shot.over = openOver_ ? 1.f : 0.f;
        if (a >= 1) openFor_ = 0;
        else if (openOver_) look.domeOn = std::min(look.domeOn, 0.998f); // the scene before is still drawn round it
    }
    look.domeShot = &director_.shot;
}

// The last great part: one of the largest places that was not seen in this song yet.
Scene Conductor::finale() const
{
    std::vector<Scene> good;
    for (Scene s : {Scene::Portal, Scene::Gate, Scene::Crater, Scene::Vault, Scene::Hole, Scene::Galaxy, Scene::Planets, Scene::Cocoon, Scene::Warp, Scene::Fire}) {
        bool seen = s == scene_; for (const auto& [k, at] : placeFor_) seen |= Scene(at) == s;
        if (may(s) && !seen) good.push_back(s);
    }
    return good.empty() ? Scene(-1) : good[size_t((quint32(drops_ + palette_) + salt_) % good.size())];
}

// In a song one knows. What begins waits for its own stroke: the clock says about when, the ear says now.
void Conductor::lead(const Features& f)
{
    led_ = !parts_.empty() && tuneAt_ >= 0 && !egg_;
    partNow_ = -1; toLoud_ = 1e9;
    if (!led_) return;
    const double at = tuneAt_;
    for (size_t i = 0; i < parts_.size(); ++i) {
        const Part& p = parts_[i];
        if (at >= p.from && at < p.to) partNow_ = int(i);
        if (p.kind == Part::Loud && int(i) != begun_ && p.from > at - 0.6) toLoud_ = std::min(toLoud_, p.from - at);
    }
    if (begun_ >= 0 && (at < parts_[size_t(begun_)].from - 1 || at > parts_[size_t(begun_)].to + 1)) begun_ = -1; // it was put back, or is over
    // what leads up to it
    if (partNow_ >= 0 && parts_[size_t(partNow_)].kind == Part::Build && toLoud_ < 1e8) {
        const Part& p = parts_[size_t(partNow_)]; const double in = std::clamp((at - p.from) / std::max(1.0, p.to - p.from), 0.0, 1.0);
        build_ = std::max(build_, float(0.12 + 0.86 * std::pow(in, 1.4)));
    } else if (toLoud_ > 16) build_ = std::min(build_, 0.35f); // a fill, no build
    for (size_t i = 0; i < parts_.size(); ++i) {
        const Part& p = parts_[i];
        if (p.kind != Part::Loud || int(i) == begun_ || at < p.from - 0.045 || at > p.from + 0.6) continue;
        if (!((f.hit > 0.3f && (f.kick > 0 || f.snare <= 0 || at > p.from + 0.05)) || at > p.from + 0.22)) break; // (the last stroke of a roll is not yet it)
        begun_ = int(i);
        const bool rises = i == 0 || parts_[i - 1].kind != Part::Loud;
        const auto known = placeFor_.find(p.alike);
        due_ = p.last ? int(finale()) : known != placeFor_.end() ? known->second : -1;
        if (forced_ >= 0 || !anyPlace()) due_ = -1;
        if (rises || (due_ >= 0 && Scene(due_) != scene_ && age_ > 7)) drop();
        else { flash_ = std::max(flash_, 0.35f); punch_ = std::max(punch_, 0.3f); }
        due_ = -1;
        if (isBig(scene_)) placeFor_.insert({p.alike, int(scene_)});
        break;
    }
    // and where it is quiet for long the cover comes back
    if (partNow_ >= 0 && partNow_ != quieted_ && forced_ < 0 && cut_ < 0) {
        const Part& p = parts_[size_t(partNow_)];
        if (p.kind == Part::Quiet && p.to - p.from > 11 && at > p.from + 0.6 && isBig(scene_) && (may(Scene::Form) || may(Scene::Drift))) { quieted_ = partNow_; part_ = partDrop_ = false; another(); enter(quietOne(false)); }
    }
}

void Conductor::drop()
{
    domeDrop_ = true;
    intro_ = 99;
    cut_ = -1;
    ready_ = false;
    rollFor_ = 0;
    build_ = 0;
    phrase_ = std::round(pos_);
    dark_ = false;
    quiet_ = 0;
    look.burst = 3.4f;
    sinceDrop_ = thin_ = 0;
    sinceBurst_ = 0;
    letGo_ = 0.55;
    dropped_ = true;
    ++drops_;
    flash_ = 0.5f;
    white_ = 0.7f;
    shake_ = 1;
    punch_ = 0.5f;
    ++palette_;
    hits_ = 0;
    // Another place, unless this one has only just come: then it goes off where it stands.
    const bool stays = led_ ? due_ >= 0 && Scene(due_) == scene_ : isBig(scene_) && scene_ != Scene::Mark && (age_ < (scene_ == Scene::Screens ? 22 : domeOf(scene_) ? 45 : 10) || (part_ && partDrop_)); // the screens need longer to unfold; and a stroke in the middle of a drop is not another one
    if (scene_ == Scene::Screens && (stays || forced_ >= 0)) wall_.drop();
    if (!part_ || !partDrop_) partFor_ = 0;
    part_ = partDrop_ = true;
    partRest_ = 0;
    calmFor_ = 0; // a long break before it counted on, and ten seconds into the drop the place was taken for a quiet one and left (2026-12-28)
    if (egg_) eggHeard_ = true; // the easter egg goes by its own clock (running)
    if (forced_ < 0 && !egg_ && !stays && anyPlace()) { if (isBig(scene_)) another(); enter(heavyOne());
        if (const int shape = shapeOf(scene_)) { look.shape = shape; look.world = grows(scene_) ? 0.15f : 0.45f; look.worldAge = 0; look.own = std::max(look.own, 0.6f); } // there with the stroke (it used to be dark for most of a second first)
    }
    if (scene_ == Scene::Feathers) ringNow_ = true;
    if (scene_ == Scene::Rope) { curled_ = false; curl_ = 0; ropeBeats_ = 0; sinceTorn_ = 9; }
    if (scene_ == Scene::Galaxy) { twinsOut_ = twinsLoud_ = true; twinsClock_ = look.shape == 23 && look.world > 0.5f ? 0 : -0.25; sinceLit_ = 0; } // they go off with it
}

// The last part of the DAB THE SKY show, frame by frame: the dust is always there and nearly dark. A drum lets a ball
// of light go off somewhere in it: there at once at its full size, with a sharp edge, and then it shrinks away in
// 0.3-0.5 s without getting darker. Now and then one swells slowly until it has taken hold of everything.
void Conductor::lightBalls(double dt, const Features& f, const QVector3D* lead, bool here)
{
    sinceBall_ += dt;
    sinceSwell_ += dt;
    auto light = [&](bool swells, float strong) {
        Ball& b = balls_[nextBall_++ % 6];
        const float side = nextBall_ % 2 ? 1.f : -1.f; // left and right in turn
        b.x = side * (0.25f + 1.5f * chance());
        b.y = -0.45f + 1.5f * chance();
        b.z = -1.3f + 1.7f * chance();
        b.swells = swells;
        b.most = swells ? 3.6f : 0.55f + 0.95f * strong * (0.4f + 0.6f * chance());
        if (swells) { b.x *= 0.5f; b.z = -0.8f; }
        b.life = swells ? 2.4 : 0.34 + 0.35 * strong;
        b.age = 0;
        const float which = chance();
        b.color = which < 0.55f ? lead[0] : which < 0.75f ? lead[1] : which < 0.88f ? lead[2] : QVector3D(0.8f, 0.8f, 0.8f);
        if (swells) b.color = lead[chance() < 0.6f ? 0 : 1]; // never white: it takes the whole window
        b.color *= swells ? 0.27f : 0.8f + 0.5f * strong;
    };
    if (here && f.hit > 0.3f && sinceBall_ > 0.17) {
        if (f.hit > 0.8f && sinceSwell_ > 5) { sinceSwell_ = 0; light(true, 1); }
        light(false, f.hit);
        if (f.hit > 0.7f) light(false, 0.5f * f.hit);
        sinceBall_ = 0;
    }
    for (int k = 0; k < 6; ++k) {
        Ball& b = balls_[k];
        b.age += dt;
        const float p = float(b.age / b.life);
        float size = 0;
        if (p < 1) size = b.swells ? (p < 0.4f ? std::sin(p / 0.4f * 1.5708f) : std::pow(1 - (p - 0.4f) / 0.6f, 0.7f)) : std::sqrt(1 - p) * std::min(1.f, float(b.age) / 0.03f);
        if (!here) b.age = std::max(b.age, b.life);
        look.ball[k][0] = b.x; look.ball[k][1] = b.y; look.ball[k][2] = b.z; look.ball[k][3] = b.most * size;
        for (int c = 0; c < 3; ++c) look.ballColor[k][c] = b.color[c];
    }
}

// The two galaxies of the ILLENIUM show (6:09 to 9:01 of the recording), frame by frame: only two cores at first, that flare
// with the beat; with a hit they go off, and within a quarter of a second both galaxies are there, white. They turn slowly
// against each other. Then they take the colour, and the pair as a whole rolls over until one lies under us and the other
// hangs above; it stays there, and rolls back. In the loudest part everything but their far edges is dark between the beats.
void Conductor::twins(double dt, const Features& f, bool cuts)
{
    twinsAge_ += dt;
    sinceLit_ += dt;
    auto ease = [](double x) { x = std::clamp(x, 0.0, 1.0); return float(x * x * (3 - 2 * x)); };
    if (!twinsOut_) {
        if (f.hit > 0.3f && sinceLit_ > 0.2) sinceLit_ = 0;
        look.twins[0] = look.twins[1] = 0;
        look.twins[2] = towards(look.twins[2], 0.35f + 0.9f * float(std::exp(-sinceLit_ / 0.22)), dt, 0.02);
        look.twins[3] = 1;
        if (twinsAge_ > (cuts ? 1.7 : 2.6) && (f.hit > 0.45f || twinsAge_ > 4)) { twinsOut_ = true; twinsClock_ = 0; sinceLit_ = 0; white_ = std::max(white_, 0.4f); punch_ = std::max(punch_, 0.35f); }
        return;
    }
    const double before = twinsClock_;
    twinsClock_ += dt;
    if (before < 3 && twinsClock_ >= 3 && twinsLoud_ && cuts) { twinsClock_ = 29; twinsLoud_ = false; } // every other time the loud part comes first
    if (twinsClock_ > 44) twinsClock_ -= 39;
    const double c = twinsClock_;
    const float out = float(std::clamp(c / 0.32, 0.0, 1.0));
    look.twins[0] = std::max(look.twins[0] * (c < 0.05 ? 0.f : 1.f), 1 - (1 - out) * (1 - out) * (1 - out));
    look.twins[1] = ease((c - 5) / 9) * (1 - ease((c - 23) / 6));
    look.twins[3] = towards(look.twins[3], c < 5 && before < 5 ? 1.f : 0.f, dt, 1.6);
    const bool hard = cuts && c > 29.5 && c < 40 && fast_ > 0.4f;
    if (f.hit > 0.45f && (f.sure <= 0.5f || f.onBeat) && sinceLit_ > 0.55) sinceLit_ = 0;
    const float on = !hard || sinceLit_ > 1.7 ? 1.f : sinceLit_ < 0.24 ? 1.25f : 0.f;
    look.twins[2] = towards(look.twins[2], on, dt, on > look.twins[2] ? 0.012 : hard ? 0.05 : 0.4);
}

// The feathers of the ILLENIUM show, frame by frame (25:11 to 25:24): every fourth beat a ring of them goes off around
// everything and has drawn away above us by the next; with the beats in between the ground stands in white surf for 0.3 s.
// In the quiet part before it there is neither, only large feathers that tumble down.
void Conductor::feathers(double dt, const Features& f, bool cuts)
{
    sinceRing_ += dt;
    beforeRing_ += dt;
    sinceSurf_ += dt;
    const bool here = scene_ == Scene::Feathers && cut_ < 0 && !dark_ && look.world > 0.4f, loud = here && calm_ < 0.5f && slow_ > 0.5f;
    if (here && f.hit > 0.3f && (f.sure <= 0.5f || f.onBeat)) {
        const bool first = f.sure > 0.5f ? (long long)std::llround(pos_ - phrase_) % 4 == 0 : sinceRing_ > 1.9;
        if (loud && (ringNow_ || (first && sinceRing_ > (cuts ? 1.1 : 3.2)))) {
            ringNow_ = false;
            beforeRing_ = sinceRing_;
            sinceRing_ = 0;
            ++rings_;
            const int way = rings_ % 4;
            look.ringLean = way == 3 ? -0.62f : way == 1 && rings_ > 1 ? 0.62f : 0.f;
            look.ringLong = look.ringLean != 0 ? 1.35f : 1.12f;
            white_ = std::max(white_, cuts ? 0.22f : 0.08f);
            punch_ = std::max(punch_, 0.3f);
        } else if (loud && sinceSurf_ > 0.42 && sinceRing_ > 0.30 && cuts) { sinceSurf_ = 0; look.surfs = float((int(look.surfs) + 1) % 997); }
    }
    look.ring[0] = float(std::min(sinceRing_, 20.0));
    look.ring[1] = towards(look.ring[1], loud || sinceRing_ < 1 ? 1.f : 0.f, dt, sinceRing_ < 0.1 ? 0.01 : 0.8);
    look.ring[2] = float(std::min(beforeRing_, 20.0));
    // Measured: white within a frame or two, a little less towards the end, after 0.28 s gone at once, and then for a moment darker than before.
    const double s = sinceSurf_;
    look.ring[3] = s < 0.28 ? float(std::min(1.0, s / 0.02) * (1 - 0.9 * s)) : s < 0.33 ? float(0.75 * (0.33 - s) / 0.05) : -float(std::exp(-(s - 0.33) / 0.16));
}

// ILLENIUM's show, 32:31 to 32:49, frame by frame: a rope of light hangs from the top to the ground and twists a little.
// Every drum tears at it: it is drawn out sideways into many fine threads, farther and farther for a quarter of a second,
// and then it is thin again from one frame to the next. After about sixteen beats it breaks and curls into a ring of lumps.
void Conductor::rope(double dt, const Features& f, bool cuts)
{
    sinceTorn_ += dt;
    curlFor_ += dt;
    const bool here = scene_ == Scene::Rope && cut_ < 0 && !dark_ && look.world > 0.3f;
    const bool beat = f.sure <= 0.5f || f.onBeat;
    if (here && f.hit > 0.25f && sinceTorn_ > 0.17) {
        if (beat && f.hit > 0.3f && ++ropeBeats_ >= 16) { ropeBeats_ = 0; curled_ = !curled_; curlFor_ = 0; }
        torn_ = std::min(1.f, f.hit * (beat ? 1.f : 0.6f)) * (cuts ? 1.f : 0.6f);
        sinceTorn_ = 0;
        look.rope[2] = float((int(look.rope[2]) + 1) % 997);
        if (torn_ > 0.6f) white_ = std::max(white_, 0.2f);
    }
    curl_ = std::clamp(curl_ + float(dt) * (curled_ ? 1.f : -1.6f) / (cuts ? 0.9f : 2.2f), 0.f, 1.f);
    look.rope[0] = float(std::min(sinceTorn_, 20.0)) * (cuts ? 1.f : 0.6f);
    look.rope[1] = torn_;
    look.rope[3] = curl_;
}

// The same show, 38:59 to 39:47: with the beat we stand close to four large balls of light joined by rods; half a beat later
// we look at a whole net of small ones from afar, every time from another place. Whatever is lit goes out within 0.3 s, and
// in every picture one or two have the other colour.
// Looked at every tenth of a second, 38:48 to 39:18 and 40:33 to 41:02: close by it is mostly the same three large balls, only
// which of them is warm and how much of them is lit changes; every few bars it is another picture: one ball low in the middle
// with two huge ones at the corners above, or a ring of six. Far away it is never the same twice: lamps all over the sky, a
// heap of them in one place, a chain across the picture, the net. Before the drop two huge ones hang at the corners and in
// between the small ones light up.
bool Conductor::placeStyle(int style)
{
    if (style < 2) return false;
    int n = 0;
    auto put = [&](float x, float y, float z, float r, int to, float lit) {
        if (n >= Look::kNodes) return;
        look.node[n][0] = x; look.node[n][1] = y; look.node[n][2] = z; look.node[n][3] = r; look.lamp[n][3] = float(to);
        nodeTint_[n] = chance() < 0.28f ? 1 : 0;
        nodeColor_[n] = mixed_[int(chance() * 5.99f)];
        nodeLit_[n] = lit;
        ++n;
    };
    auto lit = [&] { return chance() < 0.2f ? 0.05f : 0.5f + 0.5f * chance(); };
    const float side = chance() < 0.5f ? -1.f : 1.f;
    switch (style) {
    case 2: { // the sky full of lamps, far and farther, hardly joined
        for (int k = 0; k < 40; ++k) {
            const float z = -0.4f - 2.6f * chance(), w = 2.3f + 0.42f * -z;
            put((chance() - 0.5f) * 2 * w, -0.9f * w / 2.3f + 1.9f * chance() * w / 2.3f, z, 0.028f + 0.040f * chance(), k > 0 && chance() < 0.25f ? k - 1 : -1, lit());
        }
        break;
    }
    case 3: { // a heap in one place, joined to each other
        const float cx = side * (0.35f + 0.9f * chance()), cy = -0.15f + 0.7f * chance();
        for (int k = 0; k < 14; ++k) {
            const float a = 6.2832f * chance(), r = 0.5f * std::sqrt(chance());
            put(cx + r * std::cos(a) * 1.2f, cy + r * std::sin(a), -0.8f + 0.5f * (chance() - 0.5f), 0.035f + 0.04f * chance(), k ? int(float(k) * chance()) : -1, lit());
        }
        for (int k = 0; k < 10; ++k) put((chance() - 0.5f) * 5.0f, -0.8f + 2.0f * chance(), -1.6f - 1.4f * chance(), 0.025f + 0.02f * chance(), -1, 0.4f * lit());
        break;
    }
    case 4: { // a chain across the picture, from near to far
        const float y0 = -0.75f + 0.3f * chance(), y1 = 0.6f + 0.5f * chance();
        for (int k = 0; k < 8; ++k) {
            const float t = k / 7.f;
            put(side * (-2.4f + 4.6f * t), y0 + (y1 - y0) * t + 0.22f * (k % 2 ? 1 : -1), 0.6f - 2.6f * t, 0.15f - 0.09f * t, k ? k - 1 : -1, lit());
        }
        for (int k = 0; k < 4; ++k) put(look.node[2 * k + 1][0] + 0.3f * (chance() - 0.5f), look.node[2 * k + 1][1] + 0.35f, look.node[2 * k + 1][2], 0.035f, 2 * k + 1, lit()); // small ones hanging off it
        for (int k = 0; k < 10; ++k) put((chance() - 0.5f) * 5.2f, -0.8f + 2.0f * chance(), -1.8f - 1.2f * chance(), 0.025f + 0.02f * chance(), -1, 0.4f * lit());
        break;
    }
    case 5: { // one low in the middle, close to us; two huge ones at the corners above, only half of them in the picture
        put(0.f, -1.02f, 0.9f, 0.24f, -1, 1.f); // under the feet of whoever stands there
        put(-1.45f, 0.80f, 1.4f, 0.45f, 0, chance() < 0.7f ? 1.f : 0.06f);
        put(1.50f, 0.84f, 1.4f, 0.40f, 0, chance() < 0.7f ? 1.f : 0.06f);
        put(side * 0.95f, -0.72f, 0.6f, 0.10f, 0, lit());
        for (int k = 0; k < 12; ++k) put((chance() - 0.5f) * 4.0f, -0.6f + 1.8f * chance(), -1.0f - 1.6f * chance(), 0.03f + 0.03f * chance(), k % 3 ? -1 : 0, 0.5f * lit());
        break;
    }
    case 6: { // two huge ones at the corners, and between them small ones that light up some at a time
        put(-1.40f, 0.78f, 1.6f, 0.42f, -1, 1.f);
        put(1.45f, 0.74f, 1.6f, 0.38f, -1, chance() < 0.6f ? 1.f : 0.3f);
        for (int k = 0; k < 14; ++k) put((chance() - 0.5f) * 1.9f, -0.45f + 0.95f * chance(), -0.6f + 0.4f * (chance() - 0.5f), 0.035f + 0.028f * chance(), k > 1 && chance() < 0.6f ? 2 + int(float(k) * chance()) : -1, chance() < 0.45f ? 0.06f : lit());
        break;
    }
    case 7: { // a ring of six around one, and three larger ones outside
        put(0.f, 1.2f, -0.6f, 0.08f, -1, lit()); // high up behind
        for (int k = 0; k < 6; ++k) { const float a = 1.5708f + k * 1.0472f; put(0.85f * std::cos(a) * 1.25f, 0.1f + 0.85f * std::sin(a), 0.2f, 0.075f, k ? n - 1 : 6, lit()); }
        look.lamp[1][3] = 6; look.lamp[6][3] = 5; // round, and none points back
        for (int k = 0; k < 3; ++k) { const float a = 1.5708f + k * 2.0944f; put(1.55f * std::cos(a) * 1.2f, 0.1f + 1.25f * std::sin(a), 0.4f, 0.13f, 1 + 2 * k, 0.8f + 0.2f * chance()); }
        look.lamp[0][3] = 2; // and the middle hangs from one of them
        for (int k = 0; k < 10; ++k) put((chance() - 0.5f) * 5.0f, -0.9f + 2.2f * chance(), -1.5f - 1.5f * chance(), 0.025f + 0.025f * chance(), -1, 0.4f * lit());
        break;
    }
    default: return false;
    }
    nodeCount_ = n;
    return true;
}

void Conductor::placeNodes(bool near)
{
    nodesNear_ = near;
    look.nodes[3] = float(++nodeTurns_ % 997);
    if (nodeWay_ == 0 || nodeWay_ == 2) { // in the loud part: which picture
        int style;
        if (near) {
            if (nearBeats_++ % 16 == 0) { const float c = chance(); nearStyle_ = nodeWay_ == 2 ? (c < 0.3f ? 0 : c < 0.65f ? 5 : 7) : (c < 0.5f ? 0 : c < 0.7f ? 5 : c < 0.85f ? 7 : 6); }
            style = nearStyle_;
        } else {
            const int far[4] = {1, 2, 3, 4};
            do style = far[int(chance() * 3.99f)]; while (style == farStyle_);
            farStyle_ = style;
        }
        if (placeStyle(style)) return;
    }
    auto put = [&](int k, float x, float y, float z, float r, int to) {
        look.node[k][0] = x; look.node[k][1] = y; look.node[k][2] = z; look.node[k][3] = r; look.lamp[k][3] = float(to);
        nodeTint_[k] = chance() < (near ? 0.30f : 0.24f) ? 1 : 0;
        nodeColor_[k] = mixed_[int(chance() * 5.99f)];
        nodeLit_[k] = 1;
    };
    if (near) {
        const float a = 0.03f * (chance() - 0.5f), b = 0.03f * (chance() - 0.5f);
        put(0, 0.06f + a, 1.16f, -0.4f, 0.27f, 2);
        put(1, -1.08f, 0.22f + b, -0.2f, 0.185f, 0);
        put(2, 1.08f, 0.26f - b, -0.2f, 0.20f, 3);
        put(3, 0.02f - a, -0.80f, -0.1f, 0.125f, 1);
        put(4, -2.25f, -0.34f, 0.1f, 0.12f, 1);
        put(5, 2.30f, -0.30f, 0.0f, 0.12f, 2);
        put(6, 0.86f, 0.86f, -1.6f, 0.06f, 2);
        put(7, -1.25f, 0.98f, -1.4f, 0.05f, 1);
        nodeCount_ = 8;
        for (int k = 8; k < 22; ++k) { // far behind them, small
            const bool alone = k % 3 == 2;
            const float x = alone ? (chance() - 0.5f) * 6.4f : look.node[k - 1][0] + 0.7f * (chance() - 0.5f), y = alone ? -0.9f + 2.6f * chance() : look.node[k - 1][1] + 0.7f * (chance() - 0.5f);
            put(k, x, y, alone ? -3.f - 2.f * chance() : look.node[k - 1][2], 0.02f + 0.03f * chance(), alone ? -1 : k - 1);
            nodeLit_[k] = 0.35f;
        }
        nodeCount_ = 22;
        return;
    }
    nodeCount_ = Look::kNodes;
    int k = 0, root = -1;
    const float turned = chance() < 0.5f ? -1.f : 1.f;
    for (int c = 0; k < Look::kNodes; ++c) { // clusters: one close to us at a side, the others farther and farther away
        const float z = c == 0 ? 0.3f : 0.1f - 0.75f * float(c) * (0.6f + 0.6f * chance());
        const float far = (4.6f - z) / 4.6f, side = (c % 2 ? 1.f : -1.f) * turned;
        const float x = (c == 0 ? side * 1.75f : side * (0.15f + 1.35f * chance())) * far, y = (-0.55f + 1.5f * chance()) * far;
        const float reach = c == 0 ? 0.55f : 0.36f;
        const int many = c == 0 ? 4 : 5 + int(3 * chance()), first = k;
        for (int n = 0; n < many && k < Look::kNodes; ++n, ++k) {
            const float a = 6.2832f * chance(), up = chance() - 0.5f, r = reach * (0.6f + 0.6f * chance());
            const int to = n == 0 ? (chance() < 0.22f ? root : -1) : first + int(float(n) * chance());
            const float* from = n == 0 ? nullptr : look.node[to];
            put(k, n == 0 ? x : from[0] + r * std::cos(a), n == 0 ? y : from[1] + r * std::sin(a) * 0.9f, n == 0 ? z : from[2] + up * reach, c == 0 ? (n == 0 ? 0.26f : n == 1 ? 0.15f : 0.07f) : 0.030f + 0.055f * chance() * chance(), to);
            nodeLit_[k] = c == 0 && n == 0 ? (chance() < 0.6f ? 0.05f : 0.8f) : chance() < 0.22f ? 0.06f : 0.5f + 0.5f * chance(); // some are only glass
        }
        root = first;
    }
}

// The same show, 37:27 to 38:05: before all that there is one ball of glass, held by thick pipes that go off to two others.
// Dark at first; then a warm light comes up in it, slowly, and breathes. Whoever stands there stands before it.
void Conductor::placeAlone()
{
    nodeWay_ = 1;
    nodesNear_ = true;
    look.nodes[3] = float(++nodeTurns_ % 997);
    const bool nobody = !clear_; // the artist's mark hangs there: the ball is below it
    const float at[5][6] = {{0.02f, nobody ? -0.66f : 0.02f, nobody ? -0.5f : -1.3f, nobody ? 0.33f : 0.56f, 1, 1}, {-2.75f, 1.18f, -1.0f, 0.50f, 0, 0.10f}, {2.55f, 1.62f, -1.0f, 0.46f, 0, 0.10f},
                            {0.02f, nobody ? -1.5f : -1.45f, nobody ? -0.5f : -1.3f, 0.16f, 0, 0.05f}, {-3.4f, 0.1f, -2.0f, 0.12f, 1, 0.12f}};
    nodeCount_ = 5;
    for (int k = 0; k < 5; ++k) {
        for (int c = 0; c < 4; ++c) look.node[k][c] = at[k][c];
        look.lamp[k][3] = k ? at[k][4] : 1.f;
        nodeLit_[k] = at[k][5];
        nodeTint_[k] = 0;
    }
}

// The large ones and, behind and between them, the net, all in one picture.
void Conductor::placeBoth()
{
    placeNodes(true);
    for (int k = nodeCount_; k < Look::kNodes; ++k) {
        const bool alone = k == nodeCount_ || k % 4 == 0;
        const int to = alone ? -1 : k - 1 - int(1.99f * chance()) * (k % 4 > 1);
        look.node[k][0] = alone ? (float(k * 3 % 5) - 2 + chance() - 0.5f) * 0.85f : look.node[to][0] + 0.75f * (chance() - 0.5f);
        look.node[k][1] = alone ? -0.8f + 2.1f * chance() : look.node[to][1] + 0.75f * (chance() - 0.5f);
        look.node[k][2] = alone ? -0.2f - 1.3f * chance() : look.node[to][2] + 0.3f * (chance() - 0.5f);
        look.node[k][3] = 0.035f + 0.060f * chance();
        look.lamp[k][3] = float(to);
        nodeColor_[k] = mixed_[int(chance() * 5.99f)];
    }
    nodeCount_ = Look::kNodes;
    for (int k = 0; k < nodeCount_; ++k) { nodeLit_[k] = 0.4f; nodeRest_[k] = 0.12f; nodeWait_[k] = 0; nodeTint_[k] = chance() < 0.28f ? 1 : 0; }
    burning_ = 0;
}

// 40:19: farther away, the same on both sides: one in the middle that hangs from two, and a square of four larger ones around.
void Conductor::placeWide()
{
    nodesNear_ = true;
    look.nodes[3] = float(++nodeTurns_ % 997);
    static const float at[14][5] = {{0.00f, 0.30f, 0.0f, 0.105f, 1}, {-0.46f, 0.78f, -0.2f, 0.085f, 0}, {0.46f, 0.82f, -0.2f, 0.10f, 0}, {0.00f, -0.34f, 0.1f, 0.095f, 0}, {-1.20f, 0.52f, 0.2f, 0.155f, 1},
                                     {1.22f, 0.56f, 0.2f, 0.17f, 2}, {-1.26f, -0.48f, 0.3f, 0.16f, 4}, {1.28f, -0.50f, 0.3f, 0.18f, 5}, {0.00f, 1.34f, -0.5f, 0.13f, 1}, {-2.20f, 0.95f, 0.1f, 0.14f, 4},
                                     {2.22f, 0.98f, 0.1f, 0.14f, 5}, {-0.55f, -0.80f, 0.2f, 0.07f, 3}, {0.55f, -0.82f, 0.2f, 0.07f, 3}, {0.16f, 0.02f, 0.2f, 0.035f, 0}};
    nodeCount_ = 14;
    for (int k = 0; k < 14; ++k) {
        for (int c = 0; c < 4; ++c) look.node[k][c] = at[k][c];
        look.lamp[k][3] = at[k][4] == k ? -1.f : at[k][4];
        nodeTint_[k] = k == 4 || k == 5 || k == 6 || k == 7 || k == 2 ? 1 : 0;
        nodeLit_[k] = 1;
    }
    look.lamp[1][3] = 8; look.lamp[8][3] = 2; // no two point at each other
    look.lamp[2][3] = 0;
}

void Conductor::nodes(double dt, const Features& f, const QVector3D* lead, bool cuts)
{
    { // the cover's colours, and what lies between and opposite of them
        float h, s, v, h2;
        auto hue = [](const QVector3D& c, float& h, float& s, float& v) { QColor::fromRgbF(std::clamp(c.x(), 0.f, 1.f), std::clamp(c.y(), 0.f, 1.f), std::clamp(c.z(), 0.f, 1.f)).getHsvF(&h, &s, &v); if (h < 0) { h = 0.55f; s = 0; } };
        hue(lead[0], h, s, v);
        hue(lead[1], h2, s, v);
        if (s < 0.25f || std::abs(h2 - h) < 0.06f) h2 = h + 0.14f;
        const float turn[6] = {h, h2, h + 0.33f, h + 0.5f, h2 + 0.22f, h - 0.16f};
        for (int k = 0; k < 6; ++k) { const QColor c = QColor::fromHsvF(turn[k] - std::floor(turn[k]), 0.86f, 1.f); mixed_[k] = QVector3D(c.redF() * c.redF(), c.greenF() * c.greenF(), c.blueF() * c.blueF()); }
    }
    sinceNodes_ += dt;
    // A build: a roll, or, before that, one stroke to a beat while it gets louder and louder.
    const bool climbs = cuts && nodeWay_ != 0 && nodeWay_ != 2 && slow_ - slower_ > (nodeWay_ == 3 ? 0.015f : 0.06f) && slow_ > 0.45f && low_ < 0.45f && sinceHit_ < 0.8 && sinceDrop_ > 12;
    sinceBuild_ = build_ > 0.15f || climbs ? 0 : sinceBuild_ + dt;
    if (sinceDrop_ < 0.05 && built_) { built_ = false; nodeBeats_ = 24; nodeWay_ = 2; placeNodes(true); sinceNodes_ = 0; halfDue_ = false; } // 40:33: after the build every ball has a colour of its own
    const bool here = scene_ == Scene::Nodes && cut_ < 0 && !dark_ && look.world > 0.3f;
    const bool known = f.sure > 0.5f && f.bpm > 30, loud = calm_ < 0.5f && slow_ > 0.5f, building = cuts && sinceBuild_ < 0.5;
    if (!nodeCount_) { if (loud) placeNodes(true); else { placeAlone(); alone_ = 0; } sinceNodes_ = 0.12; burning_ = 0; }
    const bool beat = here && f.hit > 0.3f && (!known || f.onBeat) && sinceNodes_ > 0.16;
    if (here && f.hit > 0.3f && sinceNodes_ > 0.16) ++nodeBeats_;
    if (here && building) {
        if (nodeWay_ != 3) { nodeWay_ = 3; nodeStage_ = 0; placeNodes(true); sinceNodes_ = 9; built_ = true; }
    } else if (here && nodeWay_ == 3) { nodeWay_ = loud && cuts ? 0 : 4; if (nodeWay_ == 4) placeBoth(); else placeNodes(true); sinceNodes_ = 0.3; }
    else if (here && nodeWay_ == 1) { // until it gets loud, or for twenty seconds where it never does
        alone_ += dt;
        if (beat) {
            sinceNodes_ = 0;
            if (loud && cuts) { nodeWay_ = 0; nodeBeats_ = 0; placeNodes(true); }
            else if (alone_ > (loud ? 9 : 22)) { nodeWay_ = 4; placeBoth(); ripple(f); }
        }
    } else if (here && loud && cuts && sinceHit_ < 1.6) { // the loud part: close, far, close, far
        if (nodeWay_ == 4) { placeNodes(true); nodeBeats_ = 0; }
        nodeWay_ = (nodeBeats_ / 24) % 2 == 1 ? 2 : 0;
        const double half = known ? 30.0 / f.bpm : 0.22;
        if (beat) { placeNodes(known ? true : !nodesNear_); sinceNodes_ = 0; halfDue_ = known; }
        else if (halfDue_ && sinceNodes_ >= half) { placeNodes(false); sinceNodes_ = 0; halfDue_ = false; }
        else if (known && !nodesNear_ && sinceNodes_ >= 1.12 * half && sinceNodes_ < 6 * half) { // a beat without a drum: they go on in step
            placeNodes(true);
            for (int k = 0; k < nodeCount_; ++k) nodeLit_[k] *= k < 8 && chance() < 0.5f ? 0.25f : 0.7f;
            sinceNodes_ = 0;
            halfDue_ = true;
        }
    } else if (here) { // 39:18: between the loud parts nothing changes place, and the light goes from ball to ball
        if (nodeWay_ != 4) { nodeWay_ = 4; placeBoth(); }
        if (beat) { ripple(f); sinceNodes_ = 0; }
    }

    look.nodes[0] = float(nodeCount_);
    look.nodes[2] = nodesNear_ ? 1.f : 0.f;
    if (nodeWay_ == 1) {
        const float up = float(std::clamp((alone_ - 0.8) / 5.0, 0.0, 1.0)), glow = up * up * (0.62f + 0.12f * std::sin(float(t_) * 1.3f) + 0.30f * std::exp(-float(sinceNodes_) / 0.5f)) + 0.02f;
        look.nodes[1] = 0.15f + 0.3f * glow;
        look.nodes[2] = 2; // also told: alone
        QVector3D warm = lead[0]; // the warmest the cover has, as there it is gold before blue
        for (int k = 1; k < 3; ++k) { const float m = std::max({lead[k].x(), lead[k].y(), lead[k].z(), 0.05f}); if (lead[k].x() - lead[k].z() > 0.25f * m && warm.x() < warm.z()) warm = lead[k]; }
        warm = warm / std::max({warm.x(), warm.y(), warm.z(), 0.05f}) * 1.35f;
        for (int k = 0; k < nodeCount_; ++k) for (int c = 0; c < 3; ++c) look.lamp[k][c] = k ? 0.10f * nodeLit_[k] + 0.06f * glow : warm[c] * glow;
        return;
    }
    if (nodeWay_ == 3) {
        // 40:04 to 40:32: with every stroke all of them flash, for a tenth of a second, and then there is nothing at all.
        // All the while we go towards them, until they pass us by; then stand before a wide one, twice as fast; at last it is glitter.
        if (here && f.hit > 0.2f && sinceNodes_ > 0.11) {
            const double gap = sinceNodes_;
            const int stage = rollGap_ > 0.30 || build_ < 0.1f ? 0 : rollGap_ > 0.17 && build_ < 0.85f ? 1 : 2;
            if (stage > nodeStage_) { nodeStage_ = stage; if (stage == 1) placeWide(); }
            if (nodeStage_ == 2) placeNodes(false);
            for (int k = 0; k < nodeCount_; ++k) nodeLit_[k] = nodeStage_ == 2 ? nodeLit_[k] : k < 14 ? 1.f : 0.5f;
            nodeStrike_ = (gap > 0.3 ? 1.5f : nodeStage_ == 2 ? 0.75f : 0.95f) * (0.75f + 0.35f * build_); // the faster, the less of the whole picture: it is not to hurt
            sinceNodes_ = 0;
        }
        for (int k = 0; k < nodeCount_; ++k) look.node[k][2] = std::min(3.4f, look.node[k][2] + float(dt) * (nodeStage_ == 0 ? 0.38f : 0.20f));
        const float s = float(sinceNodes_), level = s < 0.06f ? 1.f : std::pow(std::max(0.f, 1 - (s - 0.06f) / 0.12f), 1.4f);
        look.nodes[1] = 0.002f + level * (nodeStage_ == 2 ? 2.4f : 1.f);
        for (int k = 0; k < nodeCount_; ++k) for (int c = 0; c < 3; ++c) look.lamp[k][c] = lead[nodeTint_[k]][c] * nodeLit_[k] * level * nodeStrike_;
        return;
    }
    if (nodeWay_ == 4) {
        // When the drums stop they stay as they are for a moment, and then go out one after the other (39:54 to 40:01).
        const bool silent = fast_ < 0.06f && sinceHit_ > 1.5; // paused, or between two songs: no drums gone, simply nothing
        burning_ = sinceHit_ > 1.4 && !silent ? burning_ + dt : 0;
        if (here && silent && sinceNodes_ > 1.8) { ripple(f); sinceNodes_ = 0; for (int k = 0; k < nodeCount_; ++k) nodeRest_[k] *= 0.6f; }
        // The video goes dark for some seconds only. Music without drums that goes on longer: the light wanders slowly, with it.
        if (here && burning_ > 6.5 && sinceNodes_ > 1.5 + 0.6 * chance()) { burning_ = 2.0; ripple(f); sinceNodes_ = 0; for (int k = 0; k < nodeCount_; ++k) nodeRest_[k] *= 0.5f; }
        float most = 0;
        for (int k = 0; k < nodeCount_; ++k) {
            if (nodeWait_[k] > 0 && (nodeWait_[k] -= float(dt)) <= 0) { nodeLit_[k] = 1; nodeTint_[k] = chance() < 0.28f ? 1 : 0; }
            const double mine = 0.5 + 6.0 * (k < 8 ? k * 5 % 8 / 8.0 : k * 7 % 20 / 20.0);
            const float rest = burning_ > mine ? 0.f : nodeRest_[k];
            nodeLit_[k] = rest + (nodeLit_[k] - rest) * float(std::exp(-dt / (burning_ > mine ? 0.45 : cuts ? 0.40 : 0.75)));
            most = std::max(most, nodeLit_[k]);
            for (int c = 0; c < 3; ++c) look.lamp[k][c] = lead[nodeTint_[k]][c] * nodeLit_[k] * 1.1f;
        }
        look.nodes[1] = 0.05f + 0.60f * most * most;
        return;
    }
    const float s = float(sinceNodes_ / 0.34), level = std::max(0.05f, s < 1 ? std::pow(1 - s, 0.75f) : 0.f);
    look.nodes[1] = level;
    for (int k = 0; k < nodeCount_; ++k) for (int c = 0; c < 3; ++c) look.lamp[k][c] = (nodeWay_ == 2 ? nodeColor_[k] : lead[nodeTint_[k]])[c] * nodeLit_[k] * level;
}

// With a beat the light starts at one ball, and gets to the others the later the farther they are away.
void Conductor::ripple(const Features& f)
{
    const int from = int(chance() * (chance() < 0.6f ? 5.99f : float(nodeCount_) - 0.01f));
    for (int k = 0; k < nodeCount_; ++k) {
        const float x = look.node[k][0] - look.node[from][0], y = look.node[k][1] - look.node[from][1], z = look.node[k][2] - look.node[from][2], d = std::sqrt(x * x + y * y + z * z);
        if (k == from || chance() < (0.60f + 0.4f * f.hit) * std::exp(-0.16f * d)) nodeWait_[k] = 0.001f + 0.15f * d;
        nodeRest_[k] = chance() < 0.5f ? 0.42f : 0.10f;
    }
}

// Ray Volpe's show, 20:02 to 21:05: all around the subject the grains have run together into crooked glowing threads, like
// current. They are deep red all the time. With every half beat the left or the right of them turns white for a tenth of a
// second, in turn; and for moments there is nothing at all.
void Conductor::current(double dt, const Features& f, bool cuts)
{
    sinceStroke_ += dt;
    const bool here = scene_ == Scene::Current && cut_ < 0 && !dark_ && look.world > 0.3f;
    const bool known = f.sure > 0.5f && f.bpm > 30, loud = calm_ < 0.5f && slow_ > 0.5f;
    bool strike = here && f.hit > 0.3f && sinceStroke_ > 0.14;
    const double half = known ? 30.0 / f.bpm : 9;
    if (here && cuts && loud && strokeDue_ && sinceStroke_ >= half) { strike = true; if (++strokesBetween_ > 5) strokeDue_ = false; }
    else if (strike) { strokeDue_ = true; strokesBetween_ = 0; }
    if (strike) {
        const int side = ++strokes_ % 2;
        sinceStroke_ = 0;
        charge_[side] = cuts ? (f.hit > 0.3f ? 1.f : 0.45f + 0.35f * chance()) : 0.6f;
        if (f.hit > 0.85f && cuts) charge_[1 - side] = 0.8f; // the strongest: both
        look.charge[2] = float(strokes_ % 997);
        if (strokes_ % 16 == 0) look.charge[3] = chance() < 0.5f ? -1.f : 1.f;
    }
    if (look.charge[3] == 0) look.charge[3] = 1;
    for (int k = 0; k < 2; ++k) { charge_[k] *= float(std::exp(-dt / (cuts ? 0.11 : 0.6))); look.charge[k] = charge_[k]; }
}

// A drum; or, for a while after one, the place in the bar where one would be.
bool Conductor::struck(double dt, const Features& f, bool halves, bool here, double least)
{
    sinceDrum_ += dt;
    if (!here) return false;
    const bool known = f.sure > 0.5f && f.bpm > 30;
    if (f.hit > 0.28f && sinceDrum_ > least && (halves || f.sure <= 0.5f || f.onBeat || f.hit > 0.6f)) { sinceDrum_ = 0; between_ = 0; return true; }
    if (known && between_ < 6 && sinceDrum_ >= (halves ? 30.0 : 60.0) / f.bpm * 1.02) { sinceDrum_ = 0; ++between_; return true; }
    return false;
}

// ILLENIUM's show, 60:16 to 60:41: a large ball of white flakes, all of them lying the way they were blown, outwards from a
// core low on its front; more fly around it, large and torn when they are near us. They hardly move. What moves is the light:
// with every half beat it falls on another part of the ball, now all of it, now only its rim. Then for four beats there is
// nothing but the core, glowing in the other colour, and after that the whole ball has that colour.
void Conductor::shell(double dt, const Features& f, bool cuts)
{
    sinceLit2_ += dt;
    const bool here = scene_ == Scene::Shell && cut_ < 0 && !dark_ && look.world > 0.3f;
    const bool loud = calm_ < 0.5f && slow_ > 0.5f;
    // x, y, z, how wide; how strong; the core; what flies around
    static const float all[7][7] = {{-0.10f, 0.35f, 0.75f, 1.05f, 1.00f, 1.0f, 1.0f}, {0.f, 0.f, -0.9f, 0.50f, 0.50f, 0.10f, 0.45f}, {-0.42f, 0.72f, 0.35f, 0.78f, 1.00f, 0.55f, 0.8f},
                                    {-0.60f, 0.05f, 0.55f, 0.72f, 1.00f, 1.0f, 0.6f}, {0.62f, 0.25f, 0.45f, 0.72f, 0.95f, 0.35f, 0.7f}, {0.05f, 0.90f, 0.20f, 0.50f, 0.95f, 0.0f, 0.35f},
                                    {0.15f, -0.45f, 0.75f, 0.45f, 0.14f, 1.0f, 0.10f}};
    if (struck(dt, f, cuts && loud, here, 0.15) || (here && lights_ == 0)) {
        const int at = lights_++ % 48; // half beats
        const bool core = at >= 24 && at < 32;
        int which = core ? 6 : f.hit > 0.75f ? (chance() < 0.6f ? 0 : 3) : 1 + int(chance() * 4.99f);
        for (int k = 0; k < 4; ++k) look.node[0][k] = all[which][k];
        if (chance() < 0.5f) look.node[0][0] = -look.node[0][0];
        shellLight_[0] = all[which][4]; shellLight_[1] = all[which][5]; shellLight_[2] = all[which][6];
        look.shell[3] = at >= 32 ? 2.f : at >= 24 ? 1.f : 0.f; // the ball; fire alone in the other colour; then all of it bursts in the third (60:35)
        if (at >= 32) { for (int k = 0; k < 4; ++k) look.node[0][k] = all[0][k]; shellLight_[0] = 1.2f; shellLight_[1] = 1.f; shellLight_[2] = 1.0f; }
        sinceLit2_ = 0;
    }
    const float s = float(sinceLit2_), left = cuts ? 0.45f + 0.55f * std::exp(-s / 0.35f) : 0.6f + 0.4f * std::exp(-s / 1.4f);
    const double ease = cuts ? 0.018 : 0.35;
    look.lamp[0][0] = towards(look.lamp[0][0], shellLight_[0] * left, dt, ease);
    look.shell[1] = towards(look.shell[1], shellLight_[1] * left, dt, ease);
    look.shell[2] = towards(look.shell[2], shellLight_[2] * left, dt, ease);
    pushed_ += float(dt) * ((look.shell[3] > 1.5f ? 0.30f : 0.06f) + (cuts ? 1.5f : 0.3f) * std::exp(-s * 6.f)); // with every stroke all that flies off it shoots out
    look.shell[0] = std::fmod(pushed_, 4096.f);
}

// The same show, 55:11 to 55:34: fine lines from one pole to another over the whole width, as iron filings lie around a
// magnet. With every half beat they are drawn straight, and light of another colour runs over them from one side to the
// other in 0.4 s; behind it they go crooked and dark, and only a few white ones are left.
void Conductor::field(double dt, const Features& f, bool cuts)
{
    const bool here = scene_ == Scene::Field && cut_ < 0 && !dark_ && look.world > 0.3f;
    const bool loud = calm_ < 0.5f && slow_ > 0.5f;
    // Measured frame by frame: a strong wave and a weak one in turn. The strong one is white-hot in its middle, the weak one
    // only the other colour, half as bright. It swells for 0.15 s and is gone after 0.45; then it is dark.
    auto wayAt = [](int n) { n %= 78; return n < 32 ? 0 : n < 64 ? 1 : 2; };
    const int way = wayAt(waves_); // 54:50 a tunnel of rings, 55:11 from pole to pole, 55:35 bows lie across and the light comes as a flood, only with every beat
    for (double& a : waveAge_) a += dt;
    sinceWave_ += dt;
    // Which drum: the kick sends the strong one, the snare the weak one; one to a beat, in the quieter parts one to two beats
    // (55:18 to 55:33). A beat the drums leave out is still there. Without any music the light goes on, slowly, by itself.
    const bool known = f.sure > 0.5f && f.bpm > 30;
    const double beat = known ? 60.0 / f.bpm : 0.45, least = !here ? 99 : way == 2 ? std::max(0.6, 1.4 * beat) : loud ? std::max(0.27, 0.80 * beat) : std::max(0.5, 1.6 * beat);
    const bool silent = fast_ < 0.06f && sinceHit_ > 1.5;
    idleFor_ = silent ? idleFor_ + dt : 0;
    int wave = 0; // 1 weak, 2 strong
    if (here && f.hit > 0.28f && sinceWave_ > least) wave = f.kick >= f.snare || (f.onBeat && f.snare <= 0) ? 2 : 1;
    else if (here && known && !silent && sinceWave_ > (loud ? 1.04 : 2.06) * beat && sinceHit_ < 4 * beat) wave = 1;
    else if (here && silent && sinceWave_ > 2.6) wave = waves_ % 2 ? 1 : 2;
    else if (here && !silent && sinceHit_ > 2.0 && sinceWave_ > 1.7) wave = waves_ % 3 ? 1 : 2; // music without drums: it breathes
    const bool drumless = !silent && sinceHit_ > 2.0;
    if (way == 2 && wave == 1 && f.hit < 0.5f) wave = 0; // the flood only with the strong ones
    if (wave) {
        sinceWave_ = 0;
        waveAge_[1] = waveAge_[0]; waveHard_[1] = waveHard_[0]; waveTint_[1] = waveTint_[0]; waveSide_[1] = waveSide_[0];
        waveAge_[0] = 0;
        ++waves_;
        const bool strong = wave == 2 || wayAt(waves_) == 2;
        waveStrong_ = strong;
        waveHard_[0] = (strong ? 1.f : 0.62f) * (silent ? 0.45f : drumless ? 0.60f + 0.40f * fast_ : cuts ? (f.hit > 0.3f ? 0.75f + 0.25f * f.hit : 0.8f) : 0.6f);
        waveTint_[0] = wayAt(waves_) == 2 ? waves_ % 3 : strong ? (waves_ % 16 > 11 ? 2 : 0) : 1;
        waveSide_[0] = (waves_ / 16 % 2 ? -1.f : 1.f) * (strong ? 2.f : 1.f); // from which side; 2: strong
    }
    const float slow = known ? float((way == 2 ? 45.0 : 33.0) / f.bpm) : 0.42f, last = idleFor_ > 0 || (fast_ >= 0.06f && sinceHit_ > 2.0) ? 1.6f : cuts ? std::clamp(slow, 0.30f, 0.48f) : 2.2f;
    const float x = float(waveAge_[0]) / last, bend = std::clamp((x - 0.25f) / 0.45f, 0.f, 1.f), rest = std::clamp((x - 1.05f) / 0.6f, 0.f, 1.f);
    // The light bends the lines as it goes by, and behind it they become smooth again.
    look.field[0] = towards(look.field[0], bend * bend * (3 - 2 * bend) * (1 - 0.8f * rest), dt, waveAge_[0] < 0.08 ? 0.02 : 0.04);
    look.field[1] = float(waves_ % 997);
    look.field[2] = cuts ? 0.03f : 0.10f;
    look.field[3] = way == 0 ? 2.f : way == 1 ? 0.f : 1.f;
    // With a beat it has to be brightest when the drum is heard: it runs out to where it covers most within 0.07 s and takes the rest of its time to
    // go. (Evenly, it was brightest 0.25 s after the kick in the tunnel, half a beat late at 124 a minute, and 0.15 s in the others; 2026-12-28.)
    const float most = way == 0 ? 0.83f : 0.50f, rise = 0.07f;
    auto along = [&](float a) {
        if (last > 0.5f) return a / last; // slow music, or none: it swells
        if (a < rise) { const float r = 1 - a / rise; return most * (1 - r * r); }
        return most + (1.3f - most) * (a - rise) / (1.3f * last - rise);
    };
    for (int k = 0; k < 2; ++k) {
        look.node[k][0] = std::min(along(float(waveAge_[k])), 9.f);
        look.node[k][1] = waveHard_[k];
        look.node[k][2] = float(waveTint_[k]);
        look.node[k][3] = waveSide_[k];
    }
}

// The same show, 50:36 to 50:57, a quiet part: with every note a pack of thin rings runs outwards from the middle, but only
// through a few windows that stay where they are can they be seen, so that it looks as if broken rings were turning.
void Conductor::arcs(double dt, const Features& f, bool cuts)
{
    const bool here = scene_ == Scene::Arcs && cut_ < 0 && !dark_ && look.world > 0.3f;
    for (double& a : pulseAge_) a += dt;
    if (struck(dt, f, false, here, 0.36) || (here && sinceDrum_ > 1.3)) {
        const int k = pulses_++ % 8;
        pulseAge_[k] = 0;
        pulseHard_[k] = f.hit > 0.28f ? 0.55f + 0.45f * f.hit : 0.5f;
        pulseOwn_[k] = float(pulses_ % 997);
        if (pulses_ % 16 == 0) look.arcs[0] = float((int(look.arcs[0]) + 1) % 97);
        sinceDrum_ = 0;
    }
    float near = 0;
    for (int k = 0; k < 8; ++k) {
        look.node[k][0] = float(std::min(pulseAge_[k], 99.0));
        look.node[k][1] = pulseHard_[k];
        look.node[k][2] = pulseOwn_[k];
        near += pulseHard_[k] * float(std::exp(-pulseAge_[k] / (cuts ? 0.22 : 0.4)));
    }
    look.arcs[1] = std::min(near, 1.3f);
}

void Conductor::step(double dt, const Features& heard)
{
    // Beats against the strongest of the last while: in a loud master they barely stand out.
    Features f = heard;
    hitPeak_ = std::max({f.hit, hitPeak_ * float(std::exp(-dt / 12)), 0.5f});
    if (f.hit > 0) f.hit = std::min(1.f, f.hit / hitPeak_);
    sinceDrop_ += dt;
    t_ += dt;
    age_ += dt;
    look.burst = 0;
    look.kick = 0;

    // How loud against the loudest of the last while (songs are mastered at different levels).
    peak_ = std::max({f.loud, peak_ * float(std::exp(-dt / 30)), 0.05f});
    const float loud = f.loud / peak_;
    fast_ = towards(fast_, loud, dt, 0.08);
    slow_ = towards(slow_, loud, dt, 2.5);
    slower_ = towards(slower_, loud, dt, 6);

    judge(dt, f);
    keepTime(dt, f);
    lead(f);
    const Manner& manner = mannerOf(kind_);
    // A roll, and then either a breath and a stroke, or a stroke with all of the bass: that was the build, this is the drop.
    if (!led_ && ready_ && f.hit > 0.4f && f.bass > 0.5f && fast_ > 0.6f && sinceDrop_ > 12 && kind_ != Kind::Soft && !dark_
        && (gaps_[0] > std::max(1.7 * rollGap_, 0.2) || (low_ < 0.45f && f.bass > 0.75f))) { ready_ = false; rollFor_ = 0; drop(); }

    // A sudden silence in loud music is the breath before the drop: go dark and wait.
    const bool silent = fast_ < 0.2f && slow_ > 0.3f;
    quiet_ = silent ? quiet_ + dt : 0;
    // Only when it stops at once: music that fades away over seconds is no breath.
    recent_ = std::max(loud, recent_ * float(std::exp(-dt / 0.8)));
    const double ahead = led_ ? toLoud_ : 0; // a breath in a song one knows is only a breath before a great part
    if (!dark_ && quiet_ > 0.12 && recent_ > 0.45f && ahead < 4) dark_ = true;
    if (dark_ && fast_ > 0.5f && sinceDrop_ > 4 && !led_) drop();
    again_ = dark_ && !silent ? again_ + float(dt) : 0;
    if (again_ > 0.35f) dark_ = false; // the music only faded: come back gently
    // The other kind: no silence, only the bass is taken away for some seconds and then falls back in.
    low_ = towards(low_, f.bass, dt, 0.12);
    pulse_ = std::max(f.bass, pulse_ * float(std::exp(-dt / 0.8))); // short kicks with nothing between them are bass too
    // In soft music the bass comes and goes all the time: only all of it, gone and back at full strength, means something
    // (a hard song with a quiet start is taken for a soft one at first).
    const bool gentle = kind_ == Kind::Soft;
    if (low_ < (gentle ? 0.12f : 0.25f) && slow_ > 0.3f) thin_ += dt;
    else if (low_ > 0.4f) {
        if (!led_ && low_ > 0.5f && thin_ > 1.8 && !dark_ && fast_ > (gentle ? 0.82f : 0.72f) && sinceDrop_ > 16) drop();
        else thin_ = std::max(0.0, std::min(thin_, 6.0) - dt * 5); // one stray kick does not end the wait
    }

    const float enough = gentle ? 0.55f : 0.66f; // how loud it is when a place may come
    // A loud part, from its drop (or from when it has been loud for a while) until the bass has been gone, or a build has gone on, for longer than a fill
    // takes. Nothing changes while it lasts: a drop is 25 to 60 s long, and to be taken out of it halfway was what felt wrong.
    if (!part_ && loudFor_ > 5 && pulse_ > 0.45f && build_ < 0.2f) { part_ = true; partDrop_ = false; partFor_ = partRest_ = 0; }
    if (part_) {
        partFor_ += dt;
        partRest_ = pulse_ < 0.45f || slow_ < 0.45f || build_ > 0.35f || dark_ ? partRest_ + dt : std::max(0.0, partRest_ - 2 * dt);
        if (partRest_ > 2.6) part_ = partDrop_ = false;
    }
    if (scene_ == Scene::Mark && !logo_) enter(Scene::Form); // asked for the mark, and there is none
    if (forced_ < 0 && !dark_ && !egg_) {
        const bool isHeavy = isBig(scene_), places = anyPlace(), quiet = may(Scene::Form) || may(Scene::Drift) || !places;
        if (intro_ < 6 && opens()) { // the show opens with the artist's mark, which then comes apart
            intro_ += dt;
            if (scene_ != Scene::Mark) enter(Scene::Mark);
            opened_ = true;
        } else if (opened_) { // from the mark to wherever the music is by now
            opened_ = false;
            enter(places && (slow_ > 0.66f || !quiet) && (!led_ || !quiet || (partNow_ >= 0 && parts_[size_t(partNow_)].kind >= Part::Loud)) ? heavyOne() : quietOne(slow_ > 0.4f));
        } else {
        // A place, once it has come, is there for a while. Some quiet seconds only turn it down (calm_); when the quiet
        // lasts the cover comes back, and after it another place, never the same one again.
        // Soft music never has much bass: there only the loudness tells.
        const bool calm = gentle ? slow_ < 0.42f : (thin_ > 1 && pulse_ < 0.3f) || slow_ < 0.5f;
        calmFor_ = calm ? calmFor_ + dt : std::max(0.0, calmFor_ - 3 * dt);
        if (cut_ < 0) {
            if (isHeavy) {
                if ((calmFor_ > 7 && age_ > 10 && quiet && !part_ && !led_) || !places) { another(); enter(quietOne(false)); }
            } else {
                const bool low = slow_ < (scene_ == Scene::Form ? 0.46f : 0.36f);
                if (!quiet || (places && !may(scene_) && quietOne(false) == scene_)) enter(heavyOne());
                else if (!may(scene_) && quietOne(false) != scene_) enter(quietOne(false)); // it was just switched off
                else if (places && slow_ > enough && calmFor_ <= 0 && age_ > 4 && (dropped_ || loudFor_ > 5) && (!led_ || (partNow_ >= 0 && parts_[size_t(partNow_)].kind == Part::Middle && toLoud_ > 12))) enter(heavyOne()); // a build is not yet the drop
                else if (scene_ == Scene::Form ? !low && calmFor_ <= 0 : low) { if (age_ > 6) enter(quietOne(scene_ == Scene::Form)); }
            }
        }
        // Another place. Measured on the Sphere show: a place stays for a whole part of the song, and it changes in the
        // moment the bass is taken away: everything black for 1-3 s, and the new place is there with the next hit.
        // So: never in a loud part (part_), only in one that will not end; else not before 24 s, then at the first beat that is left out (or after 50 s).
        const bool gap = pulse_ < 0.45f, held = part_;
        const double stay = scene_ == Scene::Screens || domeOf(scene_) ? std::max(34.0, manner.stay) : manner.stay, most = scene_ == Scene::Screens || domeOf(scene_) ? 60 : manner.most; // (one has to have time to look round there)
        if (isBig(scene_) && cut_ < 0 && places && (!led_ || !may(scene_) || toLoud_ > 14) && (!may(scene_) || calmFor_ < 1.5) && (!may(scene_) || (held ? partFor_ > 100 && age_ > 100 && gap : build_ < 0.2f && ((age_ > stay && gap) || age_ > most)) || (scene_ == Scene::Sand && sand_ > 9))) {
            hits_ = 0;
            if (!held || !may(scene_) || scene_ != Scene::Sand) { another(); ++palette_; } // the sand has run out in the middle of it: it begins again
            next_ = held && may(scene_) && scene_ == Scene::Sand ? scene_ : heavyOne();
            if (next_ != scene_ || scene_ == Scene::Sand) {
                cut_ = 0;
                if (domeOf(scene_) && domeOf(next_)) nextTurn();
                shown_ = false;
                if (next_ == scene_) age_ = sand_ = 0;
            } else age_ = 1; // the only one there is: it stays, in other colours
        }
        }
    }

    loudFor_ = slow_ > enough ? loudFor_ + dt : 0;
    if (slow_ < 0.3f) dropped_ = false;
    sinceBurst_ += dt;
    Look to; // where this scene wants everything
    // The colours are the cover's own; which of them leads changes with every section.
    // A grey or white never leads a cover that has a real colour.
    const QVector3D& b = cover_[1];
    const float most = std::max({b.x(), b.y(), b.z()}), least = std::min({b.x(), b.y(), b.z()});
    const int first = most - least > 0.45f * most ? palette_ % 2 : 0;
    const QVector3D lead[3] = {cover_[first], cover_[1 - first], cover_[2]};
    const QVector3D tint = lead[0];
    float scale = 1, lift = 0, world = 0, own = 0, sign = 0, ghost = 0, aperture = 0.004f;
    switch (scene_) {
    case Scene::Form:
        break;
    case Scene::Drift: // a little of it comes loose
        to.spring = 18; to.damping = 4.5f; to.release = 0.10f; to.flow = 2.2f; to.flowScale = 1.3f; to.flowSpeed = 0.35f;
        to.trail = 0.03f; to.heat = 0.2f; to.twinkle = 0.3f; to.pull = 1.6f;
        to.sparkle = 0.5f; to.freeDim = 0.7f; to.sparkEven = 9;
        break;
    case Scene::Shatter: // thrown apart on the beat, back together before the next
        to.spring = 60; to.damping = 3.6f; to.release = 0.05f; to.flow = 0.5f; to.flowSpeed = 0.7f;
        to.trail = 0.03f; to.tint = 0.25f; to.heat = 0.05f; to.glow = 0.5f; to.shutter = 0.02f; to.pull = 0.8f;
        to.crush = 0.35f; to.sparkle = 1; to.freeDim = 0.6f; to.sparkEven = 30;
        break;
    case Scene::Threads: // glowing wires along its outline, another set on every beat
        to.spring = 130; to.damping = 15; to.flow = 0.1f; to.trail = 0.06f; to.threads = 1; to.even = 1;
        to.heat = 0; to.sparkle = 0.2f; to.freeDim = 1; to.sparkEven = 5; to.glow = 0.5f; to.size = 1.f; to.shutter = 0.004f;
        own = 1; scale = 0.80f; lift = -0.14f;
        break;
    case Scene::Mark: // the artist's mark alone; sparks behind it
        to.spring = 34; to.damping = 6; to.flow = 0.15f; to.trail = 0.03f; to.heat = 0; to.sparkle = 0.25f; to.sparkEven = 8;
        to.freeDim = 1; to.glow = 0.6f; to.size = 1.4f;
        world = own = ghost = 1; scale = 0.64f; lift = -0.30f;
        break;
    case Scene::Screens: // screens that show the cover, drawn as solid things; the particles are only the dust in the air
        to.spring = 34; to.damping = 6; to.flow = 0.15f; to.trail = 0.03f; to.heat = 0; to.sparkle = 0.25f; to.sparkEven = 8;
        to.freeDim = 1; to.glow = 0.55f; to.size = 1.2f;
        world = own = ghost = 1; scale = 0.64f;
        break;
    case Scene::Nebula: case Scene::Speakers: case Scene::Orbs: case Scene::Eye: case Scene::Land: case Scene::Lamps:
    case Scene::Dome: case Scene::Fountain: case Scene::Confetti: case Scene::Plumes: case Scene::Stars: case Scene::Beams:
    case Scene::Warp: case Scene::Halo: case Scene::Hole: case Scene::Galaxy: case Scene::Burst: case Scene::Aurora: case Scene::Feathers: case Scene::Rope: case Scene::Nodes: case Scene::Current: case Scene::Shell: case Scene::Field: case Scene::Arcs:
    case Scene::Bowl: case Scene::Arch: case Scene::Strings: case Scene::Rings: // the subject stands in a world of lines
        to.spring = 34; to.damping = 6; to.flow = 0.15f; to.trail = 0.025f; to.heat = 0; to.sparkle = 0.25f; to.sparkEven = 8;
        to.freeDim = 1; to.glow = 0.5f; to.size = 1.4f;
        world = own = 1;
        scale = scene_ == Scene::Rings || scene_ == Scene::Stars || scene_ == Scene::Eye ? 0.60f : 0.64f;
        lift = scene_ == Scene::Rings || scene_ == Scene::Stars || scene_ == Scene::Eye ? 0.f : -0.30f;
        if (scene_ >= Scene::Warp && scene_ != Scene::Aurora && scene_ != Scene::Feathers && scene_ != Scene::Current) { // these hang in the air
            scale = scene_ == Scene::Galaxy ? 0.56f : 0.60f;
            lift = 0;
            if (scene_ == Scene::Rope) { scale = 0.38f; to.spring = 60; to.damping = 15; if (curl_ < 0.5f) ghost = 1; } // it comes into the ring
            if (scene_ == Scene::Shell || scene_ == Scene::Arcs) scale = scene_ == Scene::Arcs ? 0.30f : 0.44f;
            if (scene_ == Scene::Hole) ghost = 1; // the hole itself is what one looks at
        }
        sign = scene_ == Scene::Bowl || scene_ == Scene::Dome || scene_ == Scene::Fountain || scene_ == Scene::Plumes || scene_ == Scene::Nebula ? 1.f : 0.f;
        if (scene_ == Scene::Feathers) { scale = 0.42f; to.trail = 0.004f; to.glow = 0.40f; } // small, under all that; nothing leaves a trail
        if (scene_ >= Scene::Rope) { to.trail = 0.006f; to.glow = scene_ == Scene::Current ? 0.40f : 0.45f; }
        if (scene_ == Scene::Confetti || scene_ == Scene::Stars) aperture = 0.012f; // near flakes are large and soft
        break;
    case Scene::Sand: // runs down from the top and lies glowing on the floor
        sand_ += dt;
        to.spring = 26; to.damping = 1.9f; to.flow = 0.45f; to.gravity = 3.4f; to.trail = 0.03f;
        to.tint = 0.15f; to.heat = 0.05f; to.shutter = 0.016f; to.floorGlow = 1;
        to.crush = 0.45f; to.sparkle = 0.8f; to.freeDim = 0.8f; to.sparkEven = 6;
        release_ = std::min(1.02f, float(sand_ / 7.5));
        break;
    }
    if (scene_ != Scene::Sand) release_ = towards(release_, to.release, dt, look.sandOrder > 0 ? 0.05 : 1.2);
    to.release = release_;

    const double ease = 0.6;
    // In the dark before the drop everything gathers unseen, so that the whole cover bursts.
    if (veil_ > 0 && !isBig(scene_)) { to.spring = 90; to.damping = 13; to.release = 0; release_ = 0; }
    if (dark_ && look.bright < 0.15f && scene_ != Scene::Screens) { // there the screens go out and the rocks stay
        to.spring = 110; to.damping = 18; to.flow = 0; to.swirl = 0; to.gravity = 0; to.pull = 0; to.threads = 0; world = own = sign = ghost = 0;
        to.freeDim = 1;
        spring_ = 110; damping_ = 18;
        look.flow = look.swirl = look.gravity = look.pull = look.threads = look.world = look.own = look.sign = look.ghost = 0;
        release_ = 0;
        look.release = 0;
        sinceBurst_ = 9;
    }
    // Thrown apart, the particles are let go for a moment (they fly), then called back.
    const float held = float(std::clamp((sinceBurst_ - letGo_ * 0.6) / (letGo_ * 0.8), 0.0, 1.0));
    spring_ = towards(spring_, to.spring, dt, ease);
    damping_ = towards(damping_, to.damping, dt, ease);
    look.spring = spring_ * held * held;
    look.damping = damping_ * (0.25f + 0.75f * held);
    look.release = release_;
    if (scene_ == Scene::Shatter || scene_ == Scene::Drift || scene_ == Scene::Sand) to.freeDim *= 1 + 2.2f * float(std::exp(-sinceBurst_ / 0.45));
    look.flow = towards(look.flow, to.flow, dt, ease) ;
    look.flowScale = towards(look.flowScale, to.flowScale, dt, ease);
    look.flowSpeed = towards(look.flowSpeed, to.flowSpeed, dt, ease);
    look.swirl = towards(look.swirl, to.swirl, dt, ease);
    look.gravity = towards(look.gravity, to.gravity, dt, 0.3);
    look.pull = towards(look.pull, to.pull, dt, ease);
    look.trail = towards(look.trail, to.trail, dt, ease);
    look.size = towards(look.size, to.size, dt, ease);
    look.shutter = towards(look.shutter, to.shutter, dt, ease);
    look.tint = towards(look.tint, to.tint, dt, 0.25);
    look.heat = towards(look.heat, to.heat, dt, ease);
    look.crush = towards(look.crush, to.crush, dt, ease);
    look.sparkle = towards(look.sparkle, to.sparkle, dt, ease);
    look.freeDim = towards(look.freeDim, to.freeDim, dt, 0.1);
    look.even = towards(look.even, to.even, dt, 0.2);
    look.threads = towards(look.threads, to.threads, dt, 0.15);
    // Another shape: the old one goes out, then the new one is put together.
    // Gently both ways (2026-12-20: it used to vanish in a tenth of a second with hard music and pop up again).
    const bool wanted = world > 0; // it is a place that comes or goes on, though its world may be nothing for a moment
    if (const int shape = egg_ ? 33 : shapeOf(scene_); shape && shape != look.shape && world > 0) {
        world = 0;
        if (look.world < 0.02f || look.own < 0.3f) { look.shape = shape; look.worldAge = 0; }
    }
    look.worldAge = look.world < 0.004f ? 0 : look.worldAge + float(dt);
    if (cut_ >= 0) world = 0; // the old place goes first; the subject stands alone for a moment
    look.world = towards(look.world, world, dt, world > look.world ? (!manner.cuts ? 2.2 : grows(scene_) ? 1.3 : 0.7) : manner.cuts ? 0.24 : 0.4);
    if (cut_ >= 0) {
        cut_ += dt;
        if (cut_ > (manner.cuts ? 0.28 : 0.4)) black_ = towards(black_, 1, dt, manner.cuts ? 0.09 : 0.3);
        if (cut_ > (manner.cuts ? 0.5 : 1.9) && !shown_) { // in the black: everything takes its new place unseen
            shown_ = true;
            enter(next_);
            if (const int shape = shapeOf(scene_)) look.shape = shape;
            look.world = 0;
            look.worldAge = 0;
        }
        if (shown_ && !manner.cuts && cut_ > 2.1) { // soft music: it comes up slowly
            cut_ = -1;
            slowly_ = 1;
            openAt_ = 0; if (openFor_ > 0) openFor_ = 1.8;
        }
        if (shown_ && manner.cuts && cut_ > 0.75 && (f.hit > 0.45f || cut_ > 1.5)) { // there it is, with the beat
            openAt_ = 0;
            cut_ = -1; // the black goes in a quarter of a second, the new place grows out of it (it used to be there at once)
            look.world = shapeOf(scene_) ? (grows(scene_) ? 0.12f : 0.35f) : 0.f;
            accent_ = grows(scene_) ? 0.8f : 1.1f;
            sinceAccent_ = 0;
            duckNext_ = 0;
            white_ = std::max(white_, 0.5f);
            punch_ = std::max(punch_, 0.3f);
        }
    } else black_ = towards(black_, veil_ > 0 ? 1.f : 0.f, dt, veil_ > 0 ? 0.12 : slowly_ > 0 ? 0.9 : 0.22);
    slowly_ -= dt / 4;
    veil_ -= dt;
    if (look.world < 0.003f && world <= 0) look.world = 0;
    const float strands[] = {0, 60, 50, 190, 18, 34, 26, 1, 280, 420, 1, 15, 110, 2, 1, 1, 1, 12, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
    look.strands = look.shape < int(std::size(strands)) ? strands[look.shape] : 1.f;
    look.bass = towards(look.bass, f.bass, dt, 0.06);
    look.own = towards(look.own, own, dt, own > look.own ? 0.5 : 0.3);
    // A subject that takes up little of its cover stands there larger, with its feet on the ground (or hovers, if it has none).
    if (own > 0 && clear_ && ghost == 0 && scene_ != Scene::Threads) {
        scale *= std::clamp(std::min(1.6f / (top_ - foot_), 1.3f / std::max(0.1f, side_)), 1.f, 1.7f);
        if (lift < -0.2f) lift = (scene_ == Scene::Feathers ? -0.72f : foot_ > -0.8f ? -0.70f : -0.94f) - scale * foot_;
        else lift = -scale * (top_ + foot_) / 2 * 0.8f;
    }
    // A cover without a clear subject: nobody stands in the places. The artist's mark hangs there instead, larger.
    // From one place to the next as well: else the shapes on the cover came up between them for a moment.
    if (!clear_ && wanted && scene_ != Scene::Screens && scene_ != Scene::Mark && scene_ != Scene::Hole) { ghost = 1; sign = logo_ && !(scene_ == Scene::Rope && curl_ < 0.5f) ? 1.f : 0.f; }
    if (!clear_ && (black_ > 0.7f || sinceDrop_ < 0.03) && ghost > look.ghost) { look.ghost = ghost; look.sign = sign; } // it is there when the light comes
    look.sign = towards(look.sign, sign, dt, 0.4);
    look.ghost = towards(look.ghost, ghost, dt, 0.12);
    look.aperture = towards(look.aperture, aperture, dt, 0.5);
    // The large mark: whole at first, faint; then only a few strokes of it that run along its lines; whole again, and
    // then it comes apart into threads. Later it stands in the dust, and now and then a beat pulls it apart for a moment.
    if (intro_ < 6) { const float x = float(std::clamp((intro_ - 4.2) / 1.7, 0.0, 1.0)); apart_ = x * x * (3 - 2 * x); }
    else if (hold_ > 0) { // apart for a moment, then together again quickly: as another one, if there are several
        hold_ -= dt;
        if (hold_ < 0.5 && !swapped_ && scene_ == Scene::Mark) { swapped_ = true; nextMark(); }
    }
    else apart_ = std::max(0.f, apart_ - float(dt) / 0.4f);
    look.mark = towards(look.mark, scene_ == Scene::Mark ? apart_ : 1.f, dt, 0.15);
    const bool opening = intro_ < 6, marked = scene_ == Scene::Mark;
    look.trace = towards(look.trace, marked && (opening ? intro_ > 1.9 && intro_ < 3.4 : calm_ > 0.5f) ? 1.f : 0.f, dt, 0.18);
    look.dust = towards(look.dust, marked && !opening ? 1.f : 0.f, dt, opening ? 0.05 : 0.7);
    lightBalls(dt, f, lead, ((marked && !opening) || scene_ == Scene::Orbs) && !dark_ && cut_ < 0);
    if (scene_ == Scene::Galaxy && cut_ < 0 && !dark_) twins(dt, f, manner.cuts);
    if (look.shape == 26) feathers(dt, f, manner.cuts);
    if (look.shape == 27) rope(dt, f, manner.cuts);
    if (look.shape == 28 || look.shape == 31) look.core = 0; // between two flashes it is to be black there
    if (look.shape == 28) nodes(dt, f, lead, manner.cuts);
    if (look.shape == 29) current(dt, f, manner.cuts);
    if (look.shape == 30) shell(dt, f, manner.cuts);
    if (look.shape == 31) field(dt, f, manner.cuts);
    if (look.shape == 32) arcs(dt, f, manner.cuts);
    dome(dt, f);
    look.solid = look.shape == 18 ? look.world : 0.f;
    look.wall = &wall_;
    if (scene_ == Scene::Screens || look.solid > 0) wall_.step(dt, f.hit, f.bass, fast_, manner.cuts, std::min(1.f, bright_));
    look.lift = towards(look.lift, lift, dt, 0.4);
    scale_ = towards(scale_, scale, dt, 0.4);
    const float round = float(t_) * 0.7f; // the light goes round the subject
    look.sun = QVector3D(std::sin(round) * 0.85f, 0.35f + 0.25f * std::sin(round * 0.6f), 0.45f + 0.3f * std::cos(round)).normalized();
    for (int k = 0; k < 3; ++k) for (int c = 0; c < 3; ++c) look.palette[k][c] = towards(look.palette[k][c], lead[k][c], dt, 0.15);
    look.threadLength = towards(look.threadLength, 0.07f + 0.10f * f.mid, dt, 0.25);
    look.sparkEven = towards(look.sparkEven, to.sparkEven, dt, ease);
    look.floorGlow = towards(look.floorGlow, to.floorGlow, dt, 0.3);
    look.glow = towards(look.glow, to.glow + f.bass * 0.25f, dt, 0.15);
    hatNow_ = std::max(hatNow_ * float(std::exp(-dt / 0.07)), 0.8f * f.hat); // a hat lights single grains here and there
    look.twinkle = towards(look.twinkle, to.twinkle + f.high * 0.6f, dt, 0.1) + 0.5f * (hatNow_ - hatWas_); hatWas_ = hatNow_;
    for (int k = 0; k < 3; ++k) look.tintColor[k] = towards(look.tintColor[k], tint[k], dt, 0.2);
    const QVector3D other = lead[1];
    for (int k = 0; k < 3; ++k) look.hotColor[k] = towards(look.hotColor[k], other[k], dt, 0.3);

    // The flow rides the middle of the sound; the bass breathes the depth in and out.
    look.flow *= 1 + f.mid * 0.5f * float(dt * 60) * 0.02f;
    look.depthScale = towards(look.depthScale, dark_ ? 0.3f : own > 0 ? scale_ * (1 + f.bass * 0.12f) : 1 + f.bass * 0.45f, dt, 0.07);
    look.homeScale = towards(look.homeScale, dark_ ? 0.82f : scale_ * (1 + f.bass * 0.035f), dt, dark_ ? 0.25 : 0.07);
    bright_ = towards(bright_, dark_ ? 0.f : (0.85f + 0.3f * fast_) * (thin_ > 1 && thin_ < 15 ? 1 - 0.55f * float(std::min(1.0, (thin_ - 1) / 4)) : 1.f), dt, dark_ ? 0.06 : 0.12);

    // Steps from beat to beat: quickly in hard music, gliding in soft. Without beats it creeps on.
    sinceRun_ += dt;
    if (f.hit > 0.3f && !dark_ && sinceRun_ > 0.2) { sinceRun_ = 0; ahead_ = std::min(ahead_ + 1, 3.0); }
    const double goes = ahead_ * (1 - std::exp(-dt / (manner.cuts ? 0.13 : 0.45)));
    ahead_ -= goes;
    run_ = std::fmod(run_ + goes + dt * 0.08 * fast_, 9600.0);
    look.run = float(run_);
    travel_ += dt * (0.45 + 1.5 * fast_ + 1.2 * f.bass);
    look.travel = float(std::fmod(travel_, 20000.0));
    look.wave[0] += float(dt);
    look.wave[2] += float(dt);
    if (f.hit > 0.3f && !dark_ && look.wave[0] > 0.28f) {
        look.wave[2] = look.wave[0]; look.wave[3] = look.wave[1];
        look.waves = (look.waves + 1) % 997;
        look.wave[0] = 0; look.wave[1] = isBig(scene_) ? f.hit : 0.75f * f.hit;
    }
    // And everything trembles more and more, but only a little: the shake turns the view some 20 pixels to and fro eleven times
    // a second, and with the trails that stay a moment every grain stood there twice, side by side, in stripes (2026-12-20).
    if (build_ > 0.05f && corePulse_ > 0.99f) shake_ = std::max(shake_, 0.12f * build_);
    if (f.hit > 0 && !dark_) {
        ++hits_;
        const bool isHeavy = isBig(scene_);
        if (f.hit > 0.3f && look.sign > 0.5f && ++signBeats_ % 16 == 0) nextMark();
        if (f.hit > 0.3f) look.sweep = float((int(look.sweep) + 1) % 997);
        look.kick = f.hit * (scene_ == Scene::Form ? 0.5f : scene_ == Scene::Drift ? 0.7f : scene_ == Scene::Rope ? 0.f : 0.4f);
        if (f.hit > 0.8f && sinceBurst_ > 0.35 && scene_ == Scene::Shatter) {
            look.burst = 1.7f * f.hit;
            sinceBurst_ = 0;
            letGo_ = 0.3;
        }
        if (f.hit > 0.5f && intro_ >= 6) { if (const int every = marks_ > 1 ? 10 : 16; ++markHits_ % every == every - 1) { apart_ = 1; hold_ = 1.2; swapped_ = false; } } // now and then it comes apart; otherwise it stands
        // Measured on the Sphere shows against their own sound: the picture is no meter that follows the loudness
        // (brightness against level: no relation). It is hit: a flash on about every second to fourth beat, 1.5 to
        // 2.3 times as bright, gone in 0.05-0.2 s (0.3-0.5 s in the soft scenes), and darker than before right after.
        // Colours change places with such a flash, about every fourth beat, not on every beat.
        if (isHeavy) {
            const bool mark = scene_ == Scene::Mark;
            // Measured in a whole show with its own sound: the flashes sit on the steady beat (on every one, or every
            // second), and only a third to two thirds of them have a kick under them; kicks between the beats light nothing.
            const bool known = f.sure > 0.5f;
            if (known ? f.onBeat && f.hit > 0.5f && sinceAccent_ > 0.36 : f.hit > 0.55f && sinceAccent_ > 0.45) { // never faster than that
                sinceAccent_ = 0;
                accent_ = std::max(accent_, mark || scene_ == Scene::Orbs ? 0.25f : (0.45f + 0.5f * f.hit) * manner.accent); // in the dust the balls of light are the flash
                duckNext_ = strobes(scene_) ? (scene_ == Scene::Warp ? 0.35f : scene_ == Scene::Current ? 0.40f : 0.88f) * manner.duck : 0.f; // the soft scenes never go dark (measured: 0-2% of the time, against 20-28%)
                if (mark || ++accents_ % 2 == 0) look.colorSet = float((int(look.colorSet) + 1) % 997);
                // Now and then what is built melts into threads for a moment, and stands again with the next strong beat.
                if (canMelt(scene_) && melts_ <= 0 && manner.cuts && --meltIn_ <= 0 && age_ > 4) { melts_ = 1.4 + 1.2 * chance(); meltIn_ = 9 + int(7 * chance()); }
                else if (melts_ > 0 && melts_ < 0.9) melts_ = 0;
            } else if (!known || f.onBeat) accent_ = std::max(accent_, (mark ? 0.05f : 0.15f) * f.hit);
        }
        if (f.hit > 0.5f) { look.threadSet = float((int(look.threadSet) + 1) % 997); look.threadLength += 0.14f * f.hit; }
        if (scene_ == Scene::Threads) look.kick = 0;
        // A kick pushes: everything comes nearer and trembles. A snare is light: a whiter flash. Not told apart: something of both.
        // Between the beats nothing lights up, it is only felt.
        const float push = f.kick > 0 ? 1.2f : f.snare > 0 ? 0.75f : 1.f, light = f.snare > 0 ? 1.2f : f.kick > 0 ? 0.8f : 1.f;
        const bool lit = f.sure <= 0.5f || f.onBeat;
        punch_ = std::max(punch_, f.hit * push * (isHeavy ? 0.22f : 0.08f));
        if (isHeavy) { shake_ = std::max(shake_, 0.5f * f.hit * push); if (lit) { flash_ = std::max(flash_, 0.12f * f.hit * light); if (f.hit > 0.7f) white_ = std::max(white_, 0.5f * f.hit * light); } }
    }
    sinceAccent_ += dt;
    melts_ -= dt;
    const float melted = !canMelt(scene_) ? 0.f : melts_ > 0 ? 1.f : !manner.cuts ? 0.22f * (0.5f + 0.5f * float(std::sin(t_ * 0.5))) : 0.f;
    look.melt = towards(look.melt, melted, dt, melted > look.melt ? 0.22 : 0.07);
    const bool heavyNow = isBig(scene_) && !(scene_ == Scene::Mark && intro_ < 6);
    accent_ *= float(std::exp(-dt / ((strobes(scene_) ? 0.09 : 0.32) * manner.fade)));
    if (accent_ < 0.35f && duckNext_ > 0) { duck_ = duckNext_; duckNext_ = 0; duckHold_ = 0.16; } // the dark comes as the flash goes
    if (duckHold_ > 0) duckHold_ -= dt;
    else duck_ *= float(std::exp(-dt / 0.22));
    rest_ = towards(rest_, !heavyNow ? 1.f : scene_ == Scene::Mark ? 0.9f : 0.74f, dt, 0.3);
    // The hard-lit places go in phrases of sixteen beats, as in the show: eight beats of everything, then less, one beat of
    // everything in between, and black for most of the last beat, so that the next phrase breaks out of nothing.
    // The speed of light has only thin lines in the quieter part; the others are turned down.
    float wide = 0.85f, gone = 0, full = 1;
    const bool warp = scene_ == Scene::Warp;
    if ((warp || phrases(scene_)) && manner.cuts && f.sure > 0.5f && fast_ > 0.45f && cut_ < 0) {
        const double since = std::max(0.0, pos_ - phrase_ + 0.02), in = std::fmod(since, 16.0);
        const bool second = std::fmod(since, 32.0) >= 16; // the others go black only every second time
        const bool less = in >= 8 && !(in >= 12 && in < 13);
        wide = !less ? 1.f : 0.f;
        full = less && !warp ? 0.5f : 1.f;
        gone = warp ? (in > 15.15 ? 1.f : 0.f) : second && in > 15.4 ? 1.f : 0.f;
        if (lastIn_ > 15 && in < 1) { accent_ = 1.1f; white_ = std::max(white_, 0.5f); sinceAccent_ = 0; duckNext_ = 0; duck_ = 0; punch_ = std::max(punch_, 0.3f); }
        lastIn_ = in;
    } else lastIn_ = 0;
    full_ = towards(full_, full, dt, full > full_ ? 0.03 : 0.15);
    look.wide = towards(look.wide, wide, dt, wide > look.wide ? 0.03 : 0.10);
    calm_ = towards(calm_, heavyNow ? float(std::clamp((calmFor_ - 0.8) / 2.0, 0.0, 1.0)) : 0.f, dt, 0.5);
    look.calm = calm_;
    look.bright = bright_ * full_ * (rest_ * (1 - 0.35f * calm_) * (1 - 0.45f * build_) + (heavyNow ? accent_ * (1 - 0.6f * build_) : 0.f));
    look.dim = dark_ ? 0.f : std::max({heavyNow ? duck_ * (1 - build_) : 0.f, black_, gone});
    flash_ = towards(flash_, 0, dt, 0.16);
    white_ = towards(white_, 0, dt, 0.1);
    look.white = white_;
    punch_ = towards(punch_, 0, dt, 0.22);
    shake_ = towards(shake_, 0, dt, 0.18);
    look.flash = flash_;
    look.split = scene_ == Scene::Feathers || scene_ == Scene::Rope || scene_ == Scene::Nodes || scene_ >= Scene::Shell ? 0.0006f : 0.0015f + 0.012f * shake_; // thousands of white points would all turn into coloured ones
    look.flashColor = QVector3D(1, 1, 1) * 0.6f + look.tintColor * 0.4f;

    // The camera never stops, but stays nearly in front: a subject is only a guess at the depth of a flat picture, and from the
    // side one sees that it is flat. At most about 7 degrees round and 4 up or down by itself; what lies
    // far behind turns with the camera anyway (sim.comp, Stage::lightData), so the place keeps moving as before.
    const float t = float(t_);
    swayBy_ = towards(swayBy_, manner.sway, dt, 4);
    const float sway = (scene_ == Scene::Warp || scene_ == Scene::Halo ? 0.05f : 0.085f) * (0.6f + 0.4f * std::min(swayBy_, 1.5f));
    sinceUser_ += dt;
    if (sinceUser_ > 2.5) { userYaw_ = towards(userYaw_, 0, dt, 0.9); userPitch_ = towards(userPitch_, 0, dt, 0.9); } // back to the front, slowly
    look.yaw = std::clamp(std::sin(t * 0.21f) * sway + std::sin(t * 0.083f + 1.3f) * 0.035f + shake_ * 0.02f * std::sin(t * 71) + userYaw_, -0.62f, 0.62f);
    look.pitch = std::clamp(std::sin(t * 0.13f + 0.7f) * 0.045f + (scene_ == Scene::Sand || scene_ == Scene::Bowl || scene_ == Scene::Hole ? 0.05f : 0.f) + shake_ * 0.015f * std::sin(t * 83) + userPitch_, -0.40f, 0.40f);
    const float far = scene_ == Scene::Form ? 1.f : 1.06f;
    look.distance = towards(look.distance, 4.6f * far * userZoom_ - punch_ - 0.55f * build_, dt, 0.12); // a build draws us in
    if (asked_.on && !later_) {
        leave_ += dt;
        const float x = float(std::min(1.0, leave_ / 0.45));
        look.dim = std::max(look.dim, x * x * (3 - 2 * x));
        if (leave_ > 0.47) {
            const Asked a = asked_;
            straight_ = true;
            egg(true, a.at >= 0 && a.wall <= 0 && a.playing ? a.at + leave_ : a.at, a.playing, a.wall, a.length);
        }
    }
    if (egg_) {
        running(dt, f);
        // Put forward or back: the picture comes up out of the dark at the new place instead of jumping there.
        const double song = songWall_ > 0 ? eggSongAt(nowSeconds()) + eggOffset() : heard_;
        if (wasAt_ >= 0 && !eggFixed_ && std::abs(song - wasAt_) > 1.5) leapAge_ = 0;
        wasAt_ = song;
        leapAge_ += dt;
        const float up = float(std::clamp(leapAge_ / 0.35, 0.0, 1.0));
        look.filmFade *= up * up * (3 - 2 * up);
    }
}

double filmRecAt(double u); // Film.cpp: Film::recAt
namespace { constexpr double kFilmStart = 50.80; } // Film::kStart: the song's second where the recording begins

double nowSeconds() // with Microsoft's library this is the performance counter, as the sound's time stamps are
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

double Conductor::eggSongAt(double wall) const { return songPlaying_ ? songAt_ + (wall - songWall_) : songAt_; }

void Conductor::eggNudge(double ahead, double sure)
{
    if (sure < 0.35) return;
    aheads_.push_back(ahead);
    if (aheads_.size() > 7) aheads_.erase(aheads_.begin());
    std::vector<double> v = aheads_;
    std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end());
    const double mid = v[v.size() / 2];
    ++nudges_;
    // At first straight there; later only drawn towards it, so the picture never jumps while one looks.
    if (nudges_ <= 3 || std::abs(mid - corr_) > 0.6) corr_ = mid;
    else corr_ += (mid - corr_) * 0.25;
}

void Conductor::eggMoved(double at, double wall)
{
    if (songWall_ > 0 && !bySound_) far_ = at - eggSongAt(wall); // the player goes on saying its own
    else { songAt_ = at; songWall_ = wall; songPlaying_ = true; bySound_ = true; far_ = 0; }
    corr_ = 0; nudges_ = 0; aheads_.clear();
    heard_ = at;
}

void Conductor::egg(bool on, double at, bool playing, double wall, double length)
{
    if (on && !egg_ && !straight_) {
        if (!asked_.on) leave_ = 0;
        asked_ = {true, playing, at, wall, length};
        return;
    }
    asked_ = {};
    straight_ = false;
    if (on && !egg_) {
        egg_ = true;
        eggFixed_ = eggHeard_ = false;
        eggHold_ = 0;
        eggDrops_ = 0;
        eggOff_ = 610.8; // the start of the song is the white flash out of which the two worlds come
        heard_ = std::max(at, 0.0);
        show_ = eggOff_ + heard_;
        eggPulse_ = flickAge_ = 9;
        sweepAge_ = sinceEggDrop_ = 99;
        songWall_ = -1;
        bySound_ = false;
        corr_ = far_ = 0;
        toldAt_ = wasAt_ = -1;
        leapAge_ = 9;
        nudges_ = 0;
        aheads_.clear();
        cut_ = -1;
        dark_ = false;
        intro_ = 99;
        eggAge_ = 0;
        opened_ = false;
        veil_ = 0;
        black_ = 0;
        enter(Scene::Aurora); // its settings for the particles: only dust here
        look.shape = 33;
        look.world = 1;
        look.worldAge = 0;
    } else if (!on && egg_) {
        egg_ = eggFixed_ = false;
        look.world = 0;
        look.film = 0;
        age_ = 0;
        enter(quietOne(false)); // and on as the music says
    }
    // What the player says: moved there (somebody moved it), or drawn towards it a little (it says it only now and then, a little late).
    if (on && at >= 0) heard_ = std::abs(at - heard_) > 1.0 ? at : heard_ + (at - heard_) * 0.3;
    if (on && at < 0 && bySound_ && songWall_ > 0 && wall > 0 && playing != songPlaying_) { // found by the sound: stands while paused
        songAt_ = eggSongAt(wall); songWall_ = wall; songPlaying_ = playing;
    }
    if (on && at >= 0 && wall > 0) {
        if (songWall_ > 0 && std::abs(at - eggSongAt(wall)) > (bySound_ ? 3.0 : 1.5)) { aheads_.clear(); nudges_ = 0; far_ = 0; toldAt_ = wall; } // moved: what the sound said is old
        bySound_ = false;
        songAt_ = at; songWall_ = wall; songPlaying_ = playing;
        if (length > 1) songLength_ = length;
    }
}

// The easter egg, frame by frame after the recording of ILLENIUM's show (watched without sound, only numbers kept).
// The pictures themselves are in pane.frag and light.frag (egg...), which know the show's times; here only the clock and the
// beats. Measured: in the first drop (11:51-12:36) everything lights up every 0.90 s, very evenly, and a great sweep of lines
// comes about every 8.6 s; in the second (13:18-13:48) the rays flicker about every 0.27 s; the builds and the rest do not flash.
void Conductor::running(double dt, const Features& f)
{
    auto smooth = [](double a, double b, double x) { const double t = std::clamp((x - a) / (b - a), 0.0, 1.0); return float(t * t * (3 - 2 * t)); };
    const bool sounds = f.level > 3e-4f || eggFixed_;
    if (sounds) heard_ += dt;
    sinceEggDrop_ += dt;
    eggBass_ = towards(eggBass_, f.bass, dt, 0.1);
    look.phoenix = eggWhich_ == 1 || eggWhich_ == 2;
    look.goBack = eggWhich_ == 3; // its clock is the song's own second
    if (eggWhich_) { // the phoenix: its clock is the recording of the show's end; the two songs lie on it without a break
        const double off = eggWhich_ == 1 ? -58.36 /* measured on the song itself, to 2 ms */ : eggWhich_ == 2 ? 0.86 : 0, whole = songLength_ > 1 ? songLength_ : eggWhich_ == 1 ? 366.25 : eggWhich_ == 2 ? 305.9 : 220.59;
        if (eggFixed_) show_ += dt;
        else show_ = (songWall_ > 0 ? eggSongAt(nowSeconds() + 0.012) + eggOffset() : heard_) + off;
        eggAge_ += dt;
        look.shape = 33;
        look.world = look.own = look.ghost = look.bright = 1;
        look.sign = look.core = look.build = look.melt = look.solid = look.dim = look.flash = look.white = 0;
        look.yaw = look.pitch = 0;
        look.filmAt = show_;
        look.film = 1; // out of the dark, slower at the song's beginning, where the two angels are
        look.filmFade = smooth(0.0, eggWhich_ == 1 && show_ - eggAge_ < -50 ? 2.4 : 0.8, eggAge_) * (1.f - smooth(whole + off - 4.0, whole + off - 0.3, show_));
        return;
    }
    if (eggFixed_) show_ += dt;
    else if (songWall_ > 0) {
        // The player says where the song is, the sound says how far off that is (eggNudge): the show's clock is the song's.
        // The recording (Film) starts at the song's 50.80 s, which is the show's 672.5 (11:12.5).
        show_ = eggSongAt(nowSeconds() + 0.012) + eggOffset() - kFilmStart + 672.5; // the picture is seen about a frame later
    } else {
        const double heard = heard_;
        // A drop near where the show has one: the show is put there (the song may be cut a little otherwise than in the show).
        const bool sudden = fast_ > 0.8f && slower_ < 0.55f && f.bass > 0.6f && f.hit > 0.4f;
        if ((eggHeard_ || sudden) && sinceEggDrop_ > 10) {
            const double here = heard + eggOff_;
            if (eggDrops_ == 0 && here > 690 && here < 736) { eggOff_ = 711.0 - heard; eggDrops_ = 1; sinceEggDrop_ = 0; sweepAge_ = 4.5; }
            else if (eggDrops_ <= 1 && here > 788 && here < 812) { eggOff_ = 798.0 - heard; eggDrops_ = 2; sinceEggDrop_ = 0; }
        }
        eggHeard_ = false;
        double want = heard + eggOff_;
        // Before a drop the build waits for it, 8 s at most: the show must not go off in the middle of a build.
        const double wait = eggDrops_ == 0 ? 710.6 : eggDrops_ == 1 && want > 770 ? 797.6 : 1e9;
        if (want > wait) {
            eggHold_ += dt;
            if (eggHold_ < 8) { eggOff_ = wait - heard; want = wait; }
            else { ++eggDrops_; eggHold_ = 0; }
        } else eggHold_ = 0;
        show_ = want;
    }
    const double S = show_;
    const bool drop1 = S >= 711 && S < 756, build2 = S >= 781 && S < 798, drop2 = S >= 798 && S < 828;
    eggPulse_ += dt;
    sweepAge_ += dt;
    flickAge_ += dt;
    const bool beat = eggFixed_ ? eggPulse_ >= 0.9 : f.sure > 0.5f ? f.onBeat && f.hit > 0.3f : f.hit > 0.5f;
    if ((beat && eggPulse_ > 0.7) || ((drop1 || build2) && eggPulse_ > 1.8)) { // never faster than the show's 0.9 s; nothing heard: on by itself
        eggPulse_ = 0;
        pulseN_ = (pulseN_ + 1) % 997;
        if (drop1 && sweepAge_ > 7.6) sweepAge_ = 0;
    }
    const bool flick = eggFixed_ ? flickAge_ >= 0.27 : f.hit > 0.25f && flickAge_ > 0.18;
    if (flick || (drop2 && flickAge_ > 0.5)) { flickAge_ = 0; flickN_ = (flickN_ + 1) % 997; }

    look.shape = 33;
    look.world = 1;
    look.own = 1;
    look.ghost = 1; // nobody stands there: the worlds are what one looks at
    look.sign = 0;
    look.core = look.build = look.melt = look.solid = 0;
    look.dim = 0;
    look.bright = 1;
    look.flash = look.white = 0;
    look.split = 0.0006f;
    look.trail = 0.006f;
    look.yaw = look.pitch = 0; // what is drawn flat (pane.frag) and the grains (sim.comp) must lie on one another
    look.distance = 4.6f;
    // Blue all through, as in the show; the rays of the second drop turn rose and peach towards its end.
    const float pink = 0.20f + 0.80f * smooth(809.0, 814.5, S); // some orange and rose from the start, nearly all of it at the end
    look.palette[0] = QVector3D(0.10f, 0.36f, 1.f);
    look.palette[1] = QVector3D(0.70f, 0.85f, 1.f);
    look.palette[2] = QVector3D(0.55f, 0.50f, 1.f);
    look.tintColor = look.palette[0];
    look.hotColor = look.palette[1];
    look.egg[0] = float(S);
    look.egg[1] = float(eggPulse_);
    look.egg[2] = float(pulseN_);
    look.egg[3] = float(sweepAge_);
    look.egg[4] = float(flickAge_);
    look.egg[5] = float(flickN_);
    look.egg[6] = eggBass_;
    look.egg[7] = pink;
    // The recorded part: the film over all of it (Film.h), in over the eclipse, out at the song's end.
    const double ft = filmRecAt(S - 672.5); // the song's time to the recording's (they are a few ms apart in places)
    look.filmAt = ft;
    eggAge_ += dt;
    look.film = 1; // the film draws all of the song (before the recording: as YouTube has it)
    const double end = (songLength_ > 1 ? songLength_ : 222.14) - kFilmStart;
    look.filmFade = smooth(0.0, 0.6, eggAge_) * (1.f - smooth(end - 3.0, end - 0.3, ft));

    // Where the earth and the moon are, how large, and where their light comes from: measured on frames of the recording
    // (half the window's height is 1; x to the right, y up; light: z towards us). See pane.frag for what is drawn with them.
    static const float earthA[][8] = { // time, x, y, radius, light x y z, how bright
        {612.0f, -1.10f, -0.56f, 0.96f, 0.45f, 0.80f, 0.40f, 0.62f}, {622.0f, -1.05f, -0.55f, 0.96f, 0.45f, 0.80f, 0.40f, 0.62f},
        {625.0f, -0.90f, -0.48f, 0.90f, 0.55f, 0.70f, 0.40f, 0.70f}, {628.0f, -0.57f, -0.04f, 0.60f, 0.85f, 0.35f, 0.40f, 0.95f},
        {631.0f, -0.32f, 0.06f, 0.41f, 0.80f, 0.45f, 0.40f, 1.15f}, {635.0f, 0.18f, 0.06f, 0.355f, 0.92f, 0.05f, 0.38f, 1.15f},
        {638.0f, 1.17f, -0.14f, 0.41f, 0.85f, 0.00f, 0.50f, 1.0f}, {641.0f, 0.68f, -0.56f, 0.675f, -0.30f, 0.40f, 0.85f, 1.0f},
        {644.0f, -0.60f, -0.66f, 0.765f, 0.0f, 0.30f, 0.95f, 1.05f}, {646.0f, -0.62f, -0.28f, 0.515f, 0.0f, 0.20f, 0.98f, 1.05f},
        {649.0f, -0.25f, -0.11f, 0.355f, 0.0f, 0.10f, 1.0f, 1.2f}, {652.0f, -0.10f, -0.08f, 0.40f, 0.0f, 0.10f, 1.0f, 1.25f},
        {654.5f, -0.02f, -0.12f, 0.40f, 0.0f, 0.10f, 1.0f, 1.25f}, {656.0f, 0.0f, -0.12f, 0.39f, 0.0f, 0.10f, 1.0f, 1.0f}};
    static const float earthB[][8] = {
        {683.0f, 0.0f, -1.40f, 0.675f, 0.0f, 0.50f, 0.85f, 1.3f}, {687.5f, 0.0f, -1.00f, 0.675f, 0.0f, 0.50f, 0.85f, 1.3f},
        {694.5f, 0.0f, -1.03f, 0.71f, 0.0f, 0.50f, 0.85f, 1.3f}, {702.5f, 0.0f, -1.18f, 0.92f, 0.0f, 0.45f, 0.88f, 1.3f},
        {709.5f, -0.05f, -1.15f, 1.07f, -0.10f, 0.40f, 0.90f, 1.3f}, {712.5f, -0.28f, -1.42f, 1.28f, -0.40f, 0.45f, 0.80f, 1.25f},
        {719.0f, -0.60f, -1.68f, 1.42f, -0.50f, 0.45f, 0.74f, 1.25f}, {722.5f, -0.71f, -1.75f, 1.45f, -0.50f, 0.45f, 0.74f, 1.25f},
        {727.0f, -0.89f, -1.76f, 1.50f, -0.50f, 0.45f, 0.74f, 1.25f}, {730.5f, -1.07f, -1.70f, 1.50f, -0.50f, 0.45f, 0.74f, 1.25f},
        {734.5f, -1.30f, -1.45f, 1.70f, -0.50f, 0.45f, 0.74f, 1.25f}, {738.5f, -1.40f, -1.10f, 1.75f, -0.50f, 0.45f, 0.74f, 1.25f},
        {748.5f, -1.71f, -0.10f, 1.96f, -0.50f, 0.45f, 0.74f, 1.3f}, {754.5f, -1.80f, -0.20f, 2.05f, -0.50f, 0.45f, 0.74f, 1.4f},
        {760.5f, -2.55f, -0.10f, 2.80f, -0.45f, 0.40f, 0.80f, 2.3f}, {768.5f, -2.47f, 0.20f, 3.00f, -0.40f, 0.35f, 0.85f, 2.6f},
        {776.5f, -2.20f, 0.60f, 2.95f, -0.20f, 0.20f, 0.95f, 2.6f}, {780.5f, -1.70f, 0.70f, 3.00f, 0.0f, 0.0f, 1.0f, 2.0f},
        {783.5f, -1.75f, 1.05f, 2.80f, 0.60f, -0.50f, -0.62f, 1.0f}, {792.0f, -1.20f, 2.30f, 3.30f, 0.50f, -0.60f, -0.62f, 1.0f},
        {796.5f, -1.30f, 2.60f, 3.60f, 0.35f, -0.70f, -0.62f, 1.0f}, {798.0f, -1.00f, 3.30f, 3.97f, 0.15f, -0.75f, -0.64f, 1.0f},
        {802.5f, -1.20f, 4.00f, 4.90f, 0.10f, -0.77f, -0.63f, 1.0f}, {806.5f, -0.50f, 5.00f, 5.90f, 0.05f, -0.78f, -0.62f, 1.0f},
        {813.5f, -0.30f, 6.40f, 7.06f, 0.0f, -0.78f, -0.62f, 1.0f}, {820.0f, 0.0f, 6.40f, 7.00f, 0.0f, -0.78f, -0.62f, 1.0f},
        {826.5f, 0.0f, 6.30f, 7.04f, 0.0f, -0.78f, -0.62f, 1.0f}, {853.0f, 0.0f, 6.30f, 7.04f, 0.0f, -0.78f, -0.62f, 1.0f}};
    static const float moon[][8] = {
        {612.0f, 1.17f, -0.24f, 1.070f, -0.37f, 0.34f, -0.86f, 1}, {622.0f, 1.25f, -0.26f, 1.070f, -0.37f, 0.34f, -0.86f, 1},
        {625.0f, 1.10f, -0.50f, 1.100f, -0.25f, 0.40f, -0.86f, 1}, {628.0f, 0.60f, -0.95f, 1.170f, 0.00f, 0.48f, -0.86f, 1},
        {631.0f, 0.55f, -1.05f, 1.280f, 0.00f, 0.48f, -0.86f, 1}, {633.0f, 0.10f, -0.90f, 1.050f, -0.09f, 0.48f, -0.86f, 1},
        {635.0f, -0.43f, -0.50f, 0.760f, -0.19f, 0.46f, -0.86f, 1}, {638.0f, -0.75f, -0.40f, 0.500f, -0.12f, 0.46f, -0.86f, 1},
        {641.0f, -0.55f, -0.08f, 0.250f, 0.00f, 0.50f, -0.86f, 1}, {644.0f, 0.04f, 0.20f, 0.210f, 0.00f, 0.50f, -0.86f, 1},
        {646.0f, 0.50f, 0.04f, 0.250f, -0.37f, 0.31f, -0.86f, 1}, {649.0f, 0.57f, -0.06f, 0.410f, -0.12f, 0.46f, -0.86f, 1},
        {652.0f, 0.12f, -0.12f, 0.410f, 0.19f, 0.43f, -0.86f, 1}, {654.5f, 0.0f, -0.12f, 0.415f, 0.20f, 0.70f, -0.70f, 0.6f},
        {656.0f, 0.0f, -0.12f, 0.41f, 0.0f, 0.50f, -0.87f, 0}, {658.0f, 0.03f, -0.18f, 0.415f, 0.0f, 0.50f, -0.87f, 0},
        {661.0f, 0.03f, -0.26f, 0.42f, 0.0f, 0.50f, -0.87f, 0}, {663.0f, 0.0f, -0.30f, 0.44f, 0.0f, 0.50f, -0.87f, 0},
        {666.0f, 0.03f, -0.38f, 0.45f, 0.0f, 0.50f, -0.87f, 0}, {670.0f, 0.03f, -0.44f, 0.47f, 0.0f, 0.50f, -0.87f, 0},
        {676.0f, 0.03f, -0.47f, 0.49f, 0.0f, 0.50f, -0.87f, 0}, {680.5f, 0.03f, -0.62f, 0.48f, 0.0f, 0.50f, -0.87f, 0},
        {681.8f, 0.03f, -0.64f, 0.50f, 0.0f, 0.50f, -0.87f, 0}, {683.0f, -0.05f, -0.22f, 0.70f, 0.0f, 0.50f, -0.87f, 0},
        {684.5f, 0.0f, -0.14f, 0.72f, 0.0f, 0.0f, -1.0f, 0}, {687.5f, -0.05f, 0.16f, 0.72f, 0.0f, -0.50f, -0.87f, 0},
        {690.5f, 0.0f, 0.10f, 0.72f, 0.0f, -0.45f, -0.89f, 0.5f}, {694.5f, 0.0f, 0.48f, 0.70f, 0.0f, -0.45f, -0.89f, 1},
        {702.5f, 0.04f, 0.82f, 0.72f, 0.0f, -0.45f, -0.89f, 1}, {709.5f, 0.21f, 1.20f, 0.76f, 0.0f, -0.45f, -0.89f, 1},
        {716.0f, 0.50f, 2.30f, 0.90f, 0.0f, -0.45f, -0.89f, 1}};
    static const float sun[][3] = {{653.0f, 0, 0.05f}, {654.5f, 0.7f, 0.10f}, {656.0f, 1.0f, 0.30f}, {658.0f, 1.0f, 0.45f}, {661.0f, 0.95f, 0.35f}, {666.0f, 0.95f, 0.35f}, {670.0f, 1.0f, 0.50f},
        {676.0f, 1.1f, 0.60f}, {682.0f, 1.15f, 0.62f}, {683.4f, 1.15f, 0.62f}, {684.2f, 1.1f, 0.30f}, {685.5f, 0.35f, 0.15f}, {687.0f, 0, 0.1f}}; // the ring: how strong, how long its rays
    static const float air[][3] = {{612.0f, 0.45f, 0.25f}, {626.0f, 0.45f, 0.20f}, {632.0f, 0.50f, 0.15f}, {640.0f, 0.50f, 0.15f}, {644.0f, 0.60f, 0.35f}, {650.0f, 0.50f, 0.35f}, {654.0f, 0.15f, 0.35f},
        {656.0f, 0.05f, 0.35f}, {683.0f, 0.05f, 0.35f}, {685.0f, 0.90f, 0.50f}, {690.0f, 0.80f, 0.50f}, {700.0f, 0.45f, 0.50f}, {711.0f, 0.40f, 0.45f}, {713.0f, 0.22f, 0.10f}, {766.0f, 0.12f, 0.08f},
        {776.0f, 0.15f, 0.20f}, {780.0f, 0.12f, 0.30f}, {784.0f, 0.03f, 0.20f}, {798.0f, 0.04f, 0.2f}, {830.0f, 0.08f, 0.2f}, {852.0f, 0, 0.2f}}; // the glow in the air around what is lit; how washed out the earth is
    static const float neckAt[][3] = {{711.0f, 60, 1.45f}, {716.0f, 55, 1.45f}, {720.0f, 48, 1.50f}, {724.0f, 32, 1.60f}, {730.0f, 18, 1.90f}, {738.0f, 8, 2.60f}, {756.0f, 5, 2.90f}}; // the neck of the lines: degrees up from the right, how far from the earth's middle (in its radius)
    static const float raysAt[][3] = {{798.0f, 0.0f, -0.68f}, {830.0f, 0.0f, -0.68f}}; // where the rays run out from: the middle, low
    auto through = [](const float* k, int n, int wide, double at, float* out) { // smoothly through its marks; standing before the first and after the last
        auto row = [&](int i, int c) { return k[i * wide + c]; };
        const float t = float(at);
        if (t <= row(0, 0) || n < 2) { for (int c = 1; c < wide; ++c) out[c - 1] = row(0, c); return; }
        if (t >= row(n - 1, 0)) { for (int c = 1; c < wide; ++c) out[c - 1] = row(n - 1, c); return; }
        int i = 0;
        while (i + 2 < n && t >= row(i + 1, 0)) ++i;
        const float t0 = row(i, 0), t1 = row(i + 1, 0), h = t1 - t0, x = (t - t0) / h, x2 = x * x, x3 = x2 * x;
        for (int c = 1; c < wide; ++c) {
            const float p0 = row(i, c), p1 = row(i + 1, c);
            const float m0 = i > 0 ? (p1 - row(i - 1, c)) / (t1 - row(i - 1, 0)) : (p1 - p0) / h, m1 = i + 2 < n ? (row(i + 2, c) - p0) / (row(i + 2, 0) - t0) : (p1 - p0) / h;
            out[c - 1] = (2 * x3 - 3 * x2 + 1) * p0 + (x3 - 2 * x2 + x) * h * m0 + (-2 * x3 + 3 * x2) * p1 + (x3 - x2) * h * m1;
        }
    };
#define ALONG(table, out) through(&table[0][0], int(std::size(table)), int(std::size(table[0])), S, out)
    float e[7], m[7], ring[2], haze[2], at[2];
    ALONG(moon, m);
    { // Into the eclipse, the moon goes to where the recording has it (Film, 470, 424 and 126 of 960), which takes over at 658.5
        const float k = 2 * std::min(aspect_, 1.f / 0.5625f), f = smooth(650.0, 657.0, S); // the film's units (its width 1) in half heights
        const float to[3] = {(470.f / 960 - 0.5f) * k, -(424.f / 960 - 0.28125f) * k, 126.f / 960 * k};
        for (int c = 0; c < 3; ++c) m[c] += (to[c] - m[c]) * f;
    }
    if (S < 656) ALONG(earthA, e);
    else if (S >= 683.0) ALONG(earthB, e);
    else { for (int k = 0; k < 7; ++k) e[k] = m[k]; e[2] *= 0.95f; e[3] = 0; e[4] = 0.1f; e[5] = 1; e[6] = 1; } // behind the moon: it is the light of the ring
    ALONG(sun, ring);
    ALONG(air, haze);
    for (auto& n : look.node) for (float& v : n) v = 0;
    for (auto& n : look.lamp) for (float& v : n) v = 0;
    auto put = [](float* to, float a, float b, float c, float d) { to[0] = a; to[1] = b; to[2] = c; to[3] = d; };
    const float night = smooth(780.0, 783.0, S), gone = 1 - smooth(848.5, 852.2, S);
    put(look.node[0], e[0], e[1], std::max(e[2], 0.05f), e[6]);
    put(look.lamp[0], e[3], e[4], e[5], haze[1]);
    put(look.node[1], 1.9f + 0.012f * float(S - 610), 0.40f, -0.30f, night);
    put(look.node[2], m[0], m[1], std::max(m[2], 0.05f), std::max(m[6], 0.f));
    put(look.lamp[2], m[3], m[4], m[5], 1 - smooth(710.9, 711.2, S)); // with the drop the moon is gone
    put(look.node[3], 0.3f + 0.004f * float(S - 610), 0.10f, 0.20f, 0);
    put(look.node[4], std::max(ring[0], 0.f), std::max(ring[1], 0.02f), 0, 0);
    // The glow: around the earth while it is small, else at the part of its edge that is nearest to the middle of the window.
    const bool eclipse = S >= 655 && S < 683.5;
    float gx = eclipse ? m[0] : e[0], gy = eclipse ? m[1] : e[1];
    const float gr = eclipse ? m[2] : e[2], far = std::sqrt(gx * gx + gy * gy);
    if (gr > 1.0f) { const float k = far > 1e-3f ? std::max(0.f, far - gr) / far : 0.f; gx *= k; gy *= k; }
    put(look.node[6], gx, gy, 1.0f + 1.3f * std::min(gr, 1.2f), std::max(haze[0], 0.f) * gone);
    ALONG(raysAt, at);
    const float rays = smooth(798.0, 798.3, S) * (1 - 0.72f * smooth(825.5, 828, S)) * (1 - smooth(828, 830.5, S));
    put(look.node[7], rays, at[0], at[1], smooth(808, 810, S) * (1 - 0.7f * smooth(813, 816, S)));
    const float black = smooth(811.0, 811.2, S) * (1 - smooth(812.5, 812.7, S));
    // The second build: bursts of rays fall towards the earth's edge, as in the recording (there at 1:51.5, 1:54, 1:56.5, 1:59.5, 2:02, 2:03).
    static const double bursts[] = {783.8, 786.4, 789.0, 791.8, 794.3, 795.3, 826.4, 827.3, 828.2}; // the last four: what is left of the rays after the second drop
    int burst = -1;
    for (int k = 0; k < int(std::size(bursts)); ++k) if (S >= bursts[k]) burst = k;
    const double fromStart = songWall_ > 0 ? std::max(0.0, S - 621.7) : S - 610.8; // the song starts with the white flash; the show had 11 s before it
    put(look.node[8], 1 - smooth(0.0, 2.8, fromStart), black, gone, burst >= 0 ? float(S - bursts[burst]) : 9.f);
    put(look.node[9], float(burst < 6 ? burst : 10 + 2 * (burst - 6)), float(S - 811.05), smooth(826, 832, S) * gone, 0); // z: the white light at the earth's edge at the end
    // The lines of the first drop (sim.comp): loops that all go through one point; rings around another; rings around the earth.
    // The lines of the first drop (sim.comp): shells like an hourglass over the earth. Its neck sways for a while.
    ALONG(neckAt, at);
    const float sway = 1 - smooth(720, 726, S), turn = (at[0] + 5 * sway * float(std::sin(0.9 * (S - 711)))) * 0.0174533f, out = at[1] * (1 + 0.06f * sway * float(std::sin(1.3 * (S - 711))));
    put(look.lamp[4], e[0] + e[2] * out * std::cos(turn), e[1] + e[2] * out * std::sin(turn), 0, smooth(711.0, 711.25, S) * (1 - smooth(753.5, 756.3, S)));
    put(look.lamp[5], 1.06f + 1.35f * smooth(717, 729, S), 0.85f - 0.70f * smooth(722, 734, S), 1 - smooth(724, 730, S), 1 + 0.9f * smooth(720, 736, S)); // how far out the outermost shell is (one at first, many later); how far behind the earth the neck lies; the funnel; how broad the strokes are
#undef ALONG
}

// Four plain patterns, in parts of eight bars: quiet, full, full, a break, full.
Features Synth::other(double dt)
{
    t_ += dt;
    const long long step = (long long)std::floor(t_ / beat_ * 2); // half beats
    const bool fresh = step != last_;
    last_ = step;
    const int half = int(step % 8), bar = int(step / 8), part = bar / 8 % 5;
    const bool full = part == 1 || part == 2 || part == 4;
    float hit = 0;
    Features f;
    switch (Kind(kind_)) {
    case Kind::Hard: { const float p[2][8] = {{1, 0, 0, .6f, .9f, 0, .5f, 0}, {1, 0, .5f, 0, .9f, .5f, 0, .7f}}; hit = p[bar % 2][half]; f.deep = 0.68f; break; }
    case Kind::Dance: hit = half % 2 == 0 ? 0.9f : 0; f.deep = 0.6f; break;
    case Kind::Soft: hit = half == 0 ? 0.7f : half == 4 && bar % 2 ? 0.45f : 0; f.deep = 0.3f; break;
    case Kind::Band: { const float p[8] = {.9f, 0, .7f, .5f, 0, .6f, .8f, 0}; hit = p[half]; f.deep = 0.36f; break; }
    }
    if (!full) hit *= part == 3 ? 0 : 0.5f;
    if (!fresh) hit = 0;
    if (hit > 0) bass_ = std::max(bass_, hit);
    bass_ *= float(std::exp(-dt / 0.18));
    f.loud = (full ? 0.9f : part == 3 ? 0.3f : 0.45f) * (0.85f + 0.15f * bass_);
    f.bass = bass_;
    f.mid = full ? 0.6f : 0.3f;
    f.high = full ? 0.4f : 0.15f;
    f.hit = hit;
    f.bpm = float(60 / beat_);
    f.sure = 0.9f;
    f.onBeat = hit > 0 && half % 2 == 0;
    f.four = kind_ == int(Kind::Dance) ? 1.f : 0.f;
    (half % 4 == 0 ? f.kick : f.snare) = hit;
    return f;
}

Features Synth::next(double dt)
{
    if (kind_ >= 0) return other(dt);
    t_ += dt;
    const double total = 66 * 4; // beats in one round
    const double b = std::fmod(t_ / beat_, total);
    const double bar = b / 4;
    Features f;
    float hit = 0;
    double grid = 1;
    enum { Intro, Build, Gap, Drop, Break } part;
    double from = 0, to = 8;
    if (bar < 8) { part = Intro; from = 0; to = 8; }
    else if (bar < 16) { part = Build; from = 8; to = 16; }
    else if (bar < 17) { part = Gap; }
    else if (bar < 33) { part = Drop; }
    else if (bar < 41) { part = Break; }
    else if (bar < 45) { part = Build; from = 41; to = 45; }
    else if (bar < 46) { part = Gap; }
    else if (bar < 62) { part = Drop; }
    else { part = Break; }
    const float p = float((bar - from) / (to - from));
    if (part == Build) grid = p < 0.5f ? 1 : p < 0.8f ? 0.5 : 0.25;
    else if (part == Drop) grid = 0.5;
    const long long step = (long long)std::floor(t_ / beat_ / grid);
    const bool fresh = step != last_;
    last_ = step;
    const double inBar = std::fmod(b, 4);
    switch (part) {
    case Intro:
        f.loud = 0.2f; f.mid = 0.15f;
        if (fresh && std::fmod(std::floor(b), 2) == 0) hit = 0.35f;
        break;
    case Build:
        f.loud = 0.34f + 0.5f * p; f.mid = 0.2f + 0.4f * p; f.high = p;
        if (fresh) hit = 0.4f + 0.3f * p;
        break;
    case Gap:
        break;
    case Drop: {
        f.loud = 1; f.mid = 0.5f + 0.5f * float(std::sin(6.2831853 * b * 2));
        const int half = int(std::floor(inBar * 2));
        if (fresh) { hit = half == 0 ? 1.f : half == 4 ? 0.8f : half == 7 ? 0.5f : 0.f; high_ = 1; }
        break;
    }
    case Break:
        f.loud = 0.3f; f.mid = 0.3f;
        if (fresh && std::fmod(std::floor(b), 2) == 0) hit = 0.3f;
        break;
    }
    if (hit > 0) bass_ = std::max(bass_, hit);
    bass_ *= float(std::exp(-dt / 0.18));
    high_ *= float(std::exp(-dt / 0.05));
    f.bass = bass_ * (part == Drop ? 1.f : 0.6f);
    f.high = std::max(f.high * 0.5f, high_ * (part == Drop ? 0.8f : 0.f));
    f.loud *= 0.8f + 0.2f * bass_;
    f.hit = hit;
    f.bpm = float(60 / beat_);
    f.sure = 0.9f;
    f.onBeat = hit > 0 && std::fmod(b, 1) < 0.2;
    (int(std::floor(inBar)) == 2 && part != Build ? f.snare : f.kick) = hit;
    return f;
}
