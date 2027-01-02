#include "DomeDirector.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace {
double soft(double a, double b, double x) { x = std::clamp((x - a) / (b - a), 0.0, 1.0); return x * x * (3 - 2 * x); }
float to(float from, double want, double dt, double seconds) { return from + (float(want) - from) * float(1 - std::exp(-dt / seconds)); }
double noise(int n, int j) { const double q = std::sin(n * 12.9898 + j * 78.233) * 43758.5453; return q - std::floor(q); }
void set(float* o, double a, double b, double c, double d) { o[0] = float(a); o[1] = float(b); o[2] = float(c); o[3] = float(d); }
// How the light of each place beats, as measured: how much of a loud part is flicker (all of the screen lit and black in turn, every 0.139 s, half and half, seven flashes a run, 4 to 17, then a second of rest);
// how dark it gets between two beats; how long it takes to fade, in parts of the time from drum to drum.
// rest: how much of it is lit between two runs. swell: it comes and goes with the bar instead, half a second up and a second or more down to half (the planets when nothing has dropped, the round door, the neon).
// lamps: it has solid lamps, which lead; without them the light in the air comes with the grains. white: how often the grains are white in a flash (never where the colours are all it is about).
struct Way { float flicker, dark, fall, rest, swell; int lamps; float white; };
const Way kWay[DomeShot::Many] = {{0, 0, .4f, 1, 0, 1, 0}, /* gate */ {.28f, .95f, .45f, .12f, 0, 1, .34f}, /* vault */ {.10f, .96f, .42f, .10f, 0, 1, .40f}, /* giant */ {.48f, .92f, .45f, .55f, 0, 1, .34f}, /* bolt */ {.60f, .95f, .40f, .32f, 0, 0, .45f}, /* pillars */ {.32f, .92f, .62f, .30f, 0, 1, .42f}, /* cocoon */ {.40f, .95f, .45f, .07f, 0, 1, .45f},
    /* gates */ {.65f, .95f, .42f, .07f, 0, 1, .45f}, /* crater */ {.65f, .95f, .42f, .10f, 0, 0, .42f}, /* silk */ {.50f, .88f, .45f, .80f, 0, 0, 0}, /* lamps */ {.58f, .95f, .45f, .20f, 0, 1, .38f}, /* planets */ {.55f, .88f, .50f, .40f, 1, 0, 0}, /* neon */ {0, .55f, .80f, 1, 1, 1, 0}, /* nave */ {.25f, .88f, .60f, .30f, 0, 1, .30f}, /* fire */ {0, .88f, .85f, .10f, 0, 0, 0}, /* portal */ {0, .62f, .80f, 1, 1, 1, 0}};
constexpr float kPush = .30f; // the camera hardly moves with a drum: in the recordings not at all
}

float DomeDirector::dice(int k) const { return float(noise(beats_ + 31 * drops_, k)); }

// Without the strobe a lamp comes up softer, fades slower and keeps part of its light until the next beat (keep; those that stand for a whole bar go out as before).
float DomeDirector::flash(Lamp& l, double dt, float up, float stay, float down, float keep)
{
    if (mild_) { if (keep < 0) keep = down > .8f ? 0.f : .70f; up = std::max(up, .08f); down *= 1.6f; l.low = to(l.low, keep * l.strong * std::exp(-std::max(0.0, l.age - 1.2) / .6), dt, .10); } else l.low = 0;
    l.age += dt;
    const double want = l.age < up + stay ? l.strong : l.strong * std::exp(-(l.age - up - stay) / (down * .45));
    l.now = l.age < up + stay ? to(l.now, std::max(want, double(l.now)), dt, up * .4) : std::min(l.now, float(want) + (l.now - float(want)) * float(std::exp(-dt / .03)));
    return std::max(l.now, l.low);
}

bool DomeDirector::breaks(const Moment& m, int least)
{
    if (big_) loud_ = 0;
    if (!m.dropped && (big_ || loud_ < least || !bar_ || build_ > .15f || m.dark || drop_ < 12)) return false;
    loud_ = 0; return true;
}

void DomeDirector::enter(int which, bool byDrop)
{
    if (which == DomeShot::Cocoon && byDrop) which = DomeShot::Gates; // the cocoon is seen from afar before a drop, with the drop one is in it
    which_ = which; next_ = 0; veil_ = 1; loud_ = 0; age_ = 0; drop_ = byDrop ? 0 : 99; for (Lamp& l : a_) l = {}; for (double& c : clock_) c = 0; std::fill(std::begin(v_), std::end(v_), 0.f); eye_ = 0; push_ = 0; std::fill(std::begin(lit_), std::end(lit_), 0.f); std::fill(std::begin(turn_), std::end(turn_), 0.f); std::fill(std::begin(aim_), std::end(aim_), 0.f); calm_ = 0; big_ = 0; build_ = 0; hush_ = 0; run_ = false; rest_ = .4; holdFor_ = 0; left_ = 0;
    passFor_ = 0; grown_ = byDrop;
    clock_[2] = 99; clock_[0] = 40 + 60 * noise(int(t_ * 7), 3); clock_[1] = 200 * noise(int(t_ * 7), 5); tint_[0] = 1; tint_[1] = .97f; tint_[2] = 1; full_ = byDrop ? 1.f : full_;
}

void DomeDirector::step(const Moment& heard)
{
    if (!which_) return;
    Moment m = heard; const double dt = m.dt; t_ += dt; age_ += dt; drop_ += dt; sinceBeat_ += dt;
    // A breath of a single beat and then everything at once is a drop too: only after drums in a loud part, and only a gap longer than those of late.
    const float now = std::max({m.bass, m.mid, m.high}); most_ = std::max(now, most_ * float(std::exp(-dt / 1.5))); usual_ *= std::exp(-dt / 9); sinceThin_ += dt;
    if (now < .22f) { if (thin_ == 0) may_ = most_ > .55f && sinceBeat_ < 1.4 && (full_ > .3f || build_ > .12f); thin_ += dt; }
    else if (now > .32f && thin_ > 0) { breath_ = may_ && thin_ > std::max(.16, 1.3 * usual_); usual_ = std::max(usual_, thin_); thin_ = 0; sinceThin_ = 0; }
    if (!m.dropped && breath_ && sinceThin_ < .15 && m.hit > .45f && drop_ > 9 && age_ > 3 && !m.gentle) m.dropped = true;
    if (may_ && thin_ > std::max(.10, 1.3 * usual_) && thin_ < 2.5 && drop_ > 8 && age_ > 2 && !m.gentle) m.dark = true;
    if (m.dropped) { m.dark = false; breath_ = false; drop_ = 0; ++drops_; }
    // the steady beat: with every one; without it the drums themselves
    struck_ = bar_ = false;
    if (m.hit > .28f && !m.dark && sinceBeat_ > .17 && (m.sure < .5f || m.hit > .45f || std::abs(m.beat - std::round(m.beat)) < .16)) { if (sinceBeat_ > .24 && sinceBeat_ < 1.3) gap_ += (sinceBeat_ - gap_) * .30; struck_ = true; sinceBeat_ = 0; ++beats_; loud_ = full_ > .55f || (m.gentle && m.slow > .72f) ? loud_ + 1 : std::max(0, loud_ - 1); }
    const double b = std::floor(m.beat + .06); if (m.sure > .5f ? b != beatWas_ && std::fmod(b, 4) == 0 : struck_ && beats_ % 4 == 0) bar_ = true; beatWas_ = b;
    if (const double d = m.beat - beatRaw_; d > 0 && d < .2 && dt > 0) one_ = to(float(one_), std::clamp(dt / d, .25, 1.2), dt, 1.0); beatRaw_ = m.beat;
    level_ = to(level_, m.loud, dt, .25);
    const double loud = m.dark ? full_ : soft(.46, .70, m.slow) * soft(.22, .5, m.loud) * (1 - .55 * m.build) * (1 - .8 * soft(1.4, 3.4, sinceBeat_));
    full_ = m.dropped ? 1.f : to(full_, std::max(loud, drop_ < 4 ? 1.0 : 0.0), dt, loud > full_ ? .8 : 1.8);
    build_ = to(build_, m.build, dt, .3); hush_ = to(hush_, m.dark ? 1 : 0, dt, m.dark ? .04 : .05);
    calm_ = full_ < .3f ? calm_ + dt : 0;
    shot = DomeShot{}; shot.which = which_; memcpy(shot.tone, tones_, sizeof tones_); shot.t = t_; shot.dt = float(dt); shot.fade = m.fade; shot.turn[0] = m.yaw; shot.turn[1] = m.pitch; shot.zoom = std::clamp(1 / std::max(.3f, m.zoom), .6f, 2.f);
    if (next_) { veil_ -= float(dt / (m.gentle ? .9 : .45)); if (veil_ <= 0) { const int to1 = next_; goOn(to1, false); veil_ = 0; } } else veil_ = std::min(1.f, veil_ + float(dt / (m.gentle ? 1.2 : .6)));
    const bool real = struck_; mild_ = m.mild;
    // What carries the grains (they must go with the rhythm, whatever the recordings do): every drum throws them outwards (dm.glsl, dust; the last two drums, so that nothing
    // jumps when the next one comes), and on their own way they go quickly with it and slowly until the next.
    for (Wave& w : wave_) w.age += dt;
    const bool ticked = std::floor(m.beat) != clockWas_ && !real && m.sure > .6f && full_ > .5f && !m.dark && !m.gentle && sinceBeat_ > .7 * one_ && m.loud > .3f;
    if ((m.dropped || real || ticked) && (m.dropped || wave_[0].age > .15)) {
        const double rise = m.gentle ? .20 : .060, back = m.gentle ? .60 : .21; const auto fling = [&](double a) { return soft(0, rise, a) * std::exp(-std::max(a - rise, 0.0) / back); };
        wave_[1] = {wave_[0].age, std::min(2.2f, wave_[0].hard + wave_[1].hard * float(fling(wave_[1].age) / std::max(.02, fling(wave_[0].age))))}; // what is left of the one before goes on in it
        wave_[0] = {0, m.dropped ? 2.1f : ticked && !real ? .7f : (.55f + .60f * m.hit) * (.35f + .70f * full_) * (m.gentle ? .45f : 1.f) * (bar_ ? 1.2f : 1.f) * (1 - .4f * build_)}; }
    { const double a = wave_[0].age, rise = m.gentle ? .20 : .05, fall = m.gentle ? .6 : .15, h = a < rise ? a / rise : std::exp(-(a - rise) / fall), much = m.gentle ? .5 : .55 + .45 * full_; surge_ = to(surge_, 1 - .75 * much * (1 - soft(.6, 1.5, a)) + 1.9 * much * std::min(1.3f, wave_[0].hard) * h, dt, .015); go_ = dt * surge_; glide_ = dt * (.55 + .45 * surge_); }
    beat(m, real);
    const DomeShot begun = shot; const int was = which_; shot.which = which_; run(m); if (which_ != was) { shot = begun; shot.which = which_; run(m); } // it went over to its other place just now
    shot.fade *= veil_ * veil_ * (3 - 2 * veil_);
    if (grown_) { grown_ = false; age_ = std::max(age_, 6.0); } // (after its first picture: with that the camera takes its place)
    // Who or what each place is about, how far away: the camera goes a little to and fro and keeps looking at it. (It once only went aside: everything stood left of the middle for the first half minute.)
    static const float kAim[DomeShot::Many][2] = {{0, 14}, {.13f, 13.7f}, {0, 36}, {0, 13.3f}, {0, 13.7f}, {0, 21}, {0, 36}, {0, 40}, {0, 20}, {0, 17}, {0, 40}, {0, 16.5f}, {0, 22}, {0, 40}, {0, 16}, {0, 27}};
    shot.eye[0] *= .5f; shot.aim[0] = kAim[which_][0]; shot.aim[1] = kAim[which_][1];
    // The beat goes through all of a place, not only through its lamps (the recordings at 60 pictures a second: up within a twentieth of a second, there for a tenth, gone after another two; what hangs in
    // the air lights up with it, and between two beats it is dark): a wave through the dust (dm.glsl, dust), the light in the air, and the camera is thrown forward a little.
    strokeAge_ += dt;
    if (m.dropped) { strokeAge_ = 0; stroke_ = 1.9f; }
    else if (struck_) { const float hard = (.45f + .65f * m.hit) * (.30f + .75f * full_) * (m.gentle ? .35f : 1.f) * (bar_ ? 1.15f : 1.f) * (1 - .6f * build_); if (hard > .8f * stroke_ * float(std::exp(-4 * strokeAge_))) { strokeAge_ = 0; stroke_ = hard; } }
    const double up1 = m.gentle ? .14 : .035, stay1 = m.gentle ? .12 : .07, down1 = m.gentle ? .55 : .17, on = strokeAge_ < up1 ? strokeAge_ / up1 : std::exp(-std::max(0.0, strokeAge_ - up1 - stay1) / down1);
    const float now1 = float(stroke_ * on * (1 - hush_)), air = 1 + (m.gentle || mild_ ? .10f : .30f) * full_ * (2.1f * std::min(now1, 1.3f) - 1);
    hat_ = std::max(hat_ * float(std::exp(-dt / .07)), m.hat); shot.hat = hat_ * (1 - hush_);
    shot.beat[0] = now1; shot.beat[1] = float(wave_[0].age); shot.beat[2] = wave_[0].hard * (1 - hush_); shot.beat2[0] = float(wave_[1].age); shot.beat2[1] = wave_[1].hard * (1 - hush_); shot.beat2[2] = m.gentle ? .20f : .060f; shot.beat2[3] = m.gentle ? .60f : .21f;
    // the light in the air: a red or a yellow one is many times as bright to the eye as the blue it was measured in
    const float lum = .25f * tones_[0][0] + .65f * tones_[0][1] + .10f * tones_[0][2], dim = std::pow(std::min(1.f, .13f / std::max(lum, .02f)), .48f);
    for (int k = 0; k < 8; ++k) for (int c = 0; c < 3; ++c) shot.glow[k][c] *= air * dim;
    for (int c = 0; c < 3; ++c) shot.haze[c] *= air * dim;
    shot.eye[2] -= kAim[which_][1] * .004f * now1;
    if (run_) shot.beat[0] = .5f;
    if (passFor_ > 0) { passAt_ += dt; shot.pass = std::max(.0011f, 1 - float(passAt_ / passFor_)); shot.dive = dive_; if (passAt_ >= passFor_) passFor_ = 0; }
    gates(m, real);
}

// The flicker: it begins with a drum, when the bass stays on, and is over after some flashes; each of them lights something else. What is asked here is asked before the place itself has its turn: a flash is a beat to it.
void DomeDirector::beat(const Moment& m, bool real)
{
    const double dt = m.dt; const Way& way = kWay[which_]; flashAt_ += dt; rest_ -= dt; holdFor_ -= dt;
    // The beat is known and it is loud, but this drum was not heard: the light goes on with the clock.
    const bool ticks = std::floor(m.beat) != clockWas_; clockWas_ = std::floor(m.beat); if (ticks && !real && !struck_ && m.sure > .6f && full_ > .5f && !m.dark && !m.gentle && sinceBeat_ > .7 * one_ && build_ < .5f && m.loud > .3f) { strokeAge_ = 0; stroke_ = .6f; }
    swellAt_ += dt; if (bar_ || (struck_ && swellAt_ > 2.6)) swellAt_ = 0; const bool swelling = way.swell > 0 && !(which_ == DomeShot::Planets && big_); swells_ = to(swells_, swelling ? 1 : 0, dt, .3);
    steady_ = to(steady_, m.bass, dt, m.bass < steady_ ? .07 : .35);
    const bool may = way.flicker > 0 && !m.gentle && !m.mild && !m.dark && !next_ && !swelling && m.loud > .25f && age_ > 1.2;
    auto flash1 = [&] {
        struck_ = true; ++beats_; for (Lamp& l : a_) { l.now *= .10f; l.age = 9; }
        strong_ = .78f + .46f * dice(21); const float d = dice(22); parts_[0] = parts_[1] = parts_[2] = 1;
        if (!way.lamps || (which_ == DomeShot::Gate && v_[1] > .5f)) parts_[1] = d < .5f && which_ != DomeShot::Bolt ? .25f : 1; else if (d < .20f) parts_[0] = .04f, parts_[1] = .05f; else if (d < .40f) parts_[1] = .15f; // only the grains; no light in the air. (Never the lamps alone: in the recordings the grains are there in every flash.)
        pale_ = dice(23) < way.white ? .9f : 0.f;
    };
    if (run_) {
        struck_ = false; // the drums wait
        const bool over = m.dark || m.dropped || m.mild || next_ || (toDrop_ ? build_ < .45f : m.loud < .12f);
        if (over) { run_ = false; rest_ = .5; }
        else if (flashAt_ >= every_) {
            flashAt_ -= every_;
            if (!toDrop_ && --left_ <= 0) { run_ = false; strokeAge_ = .8 * std::clamp(gap_, .30, 1.0); /* dark until the next drum */ const double share = std::clamp(double(way.flicker) * (.6 + .8 * steady_) * (big_ ? 1.15 : .8), .05, .85), length = rest_ > -99 ? -rest_ : 1; rest_ = std::clamp(length * (1 / share - 1) * (.6 + .8 * dice(25)), .22, 7.0); holdFor_ = dice(26) < .45f ? std::min(rest_, .25 + 1.0 * dice(27)) : 0; flashAt_ = 9; }
            else flash1();
        }
    } else if (may && rest_ <= 0 && real && full_ > .5f && (drop_ > .9 || drop_ > 90) && (build_ < .2f || build_ > .72f)) {
        toDrop_ = build_ > .72f; static const int kLong[9] = {4, 5, 6, 7, 7, 8, 10, 12, 17}; left_ = kLong[std::min(8, int(dice(24) * 9))]; run_ = true; rest_ = 0; holdFor_ = 0; flashAt_ = 0;
        every_ = .1387; if (m.sure > .5f) { const double n = std::max(1.0, std::round(one_ / .1387)), q = one_ / n; if (std::abs(q / .1387 - 1) < .15) every_ = q; } // so many to a beat of this song
        flash1();
    }
}

// What of the place is lit at this moment. The lamps lead, the grains follow a picture of the recording later.
void DomeDirector::gates(const Moment& m, bool)
{
    const double dt = m.dt; const Way& way = kWay[which_]; double lit; float pale = 0; const float* parts = nullptr;
    if (run_) { const double half = .5 * every_; lit = strong_ * std::min(std::clamp(flashAt_ / .008, 0.0, 1.0), std::clamp((half - flashAt_) / .014 + 1, 0.0, 1.0)); parts = parts_; pale = pale_; }
    else if (holdFor_ > 0) lit = way.rest;
    else {
        const double T = std::clamp(gap_, .30, 1.0), up = m.gentle ? .14 : m.mild ? .060 : .030, stay = .28 * T, fall = (m.mild ? std::max(.60f, way.fall) : way.fall) * T, age = strokeAge_;
        const double on = age < up ? age / up : 1 - soft(up + stay, up + stay + fall, age), stays = soft(std::max(.75, 1.45 * T), std::max(.75, 1.45 * T) + .5, age); double deep = (m.gentle ? .16 : m.mild ? .15 * way.dark : way.dark) * full_ * (1 - .55 * build_);
        if (swells_ > .01f) { // up in half a second, down in more than one
            const double a = swellAt_, up1 = soft(0, .45, a), down1 = a < .45 ? 1 : std::exp(-(a - .45) / .95), wave = std::max(up1 * down1, .9 * std::exp(-(a + 1.2) / .95)); lit = 1 - swells_ * (m.mild ? .35 : 1) * way.dark * (m.gentle ? .45 : .35 + .65 * full_) * (1 - wave); deep *= 1 - swells_;
        } else lit = 1;
        lit *= 1 - deep * (1 - std::max(on, stays)) * (1 - soft(.2, .9, hush_));
    }
    for (int k = 0; k < 2; ++k) shot.gate[k] = float(lit * (parts ? parts[k] : 1.f));
    late_ = (late_ + 1) % int(was_late_.size()); was_late_[size_t(late_)] = {t_, float(lit * (parts ? parts[2] : 1.f)), pale}; const Was* then = &was_late_[size_t(late_)];
    for (int k = 0; k < int(was_late_.size()); ++k) { const Was& w = was_late_[size_t((late_ + int(was_late_.size()) - k) % int(was_late_.size()))]; if (w.t > t_ || w.t < t_ - .2) break; then = &w; if (w.t <= t_ - .015) break; }
    shot.gate[2] = then->grain; shot.gate[3] = then->pale; (void)dt;
    if (which_ == DomeShot::Bolt && run_ && pale_ > .5f) for (int c = 0; c < 3; ++c) shot.glow[0][c] += .20f * shot.tone[3][c]; // a white flash of the name lights the whole sky behind it
    if (!way.lamps || (which_ == DomeShot::Gate && v_[1] > .5f)) { shot.gate[1] = then->grain * (parts ? parts[1] : 1.f); if (!way.lamps) shot.gate[0] = then->grain; }
}

void DomeDirector::run(const Moment& m)
{
    if (which_ == DomeShot::Gate) gate(m); else if (which_ == DomeShot::Vault) vault(m); else if (which_ == DomeShot::Giant) giant(m); else if (which_ == DomeShot::Bolt) bolt(m); else if (which_ == DomeShot::Pillars) pillars(m); else if (which_ == DomeShot::Cocoon) cocoon(m); else if (which_ == DomeShot::Gates) gates(m); else if (which_ == DomeShot::Crater) crater(m); else if (which_ == DomeShot::Silk) silk(m); else if (which_ == DomeShot::Lamps) lamps(m); else if (which_ == DomeShot::Planets) planets(m); else if (which_ == DomeShot::Neon) neon(m); else if (which_ == DomeShot::Nave) nave(m); else if (which_ == DomeShot::Fire) fire(m); else portal(m);
}

void DomeDirector::goOn(int which, bool drop, double over)
{
    const int from = which_;
    const float full = full_, level = level_, veil = veil_; const int loud = loud_; enter(which, drop); veil_ = veil; level_ = level; loud_ = loud; full_ = std::max(full, full_); age_ = 6; // nothing in it has to grow first
    if (which == DomeShot::Giant || which == DomeShot::Cocoon) loud_ = 0; // counted from here
    passFor_ = over; passAt_ = 0; dive_ = from == DomeShot::Cocoon ? 2.6f : 0;
    if (drop) { big_ = 1; clock_[2] = 0; v_[6] = 1; v_[5] = 1; loud_ = 0; }
}

// the lamps strike the walls with the beat; before the drop they stop, stone after stone goes, black; then the gate runs apart (0 s), its walls are
// white-hot threads (5 s and on), a golden stream crosses (9 s), its lines and its name come back (17 s) and it stands again.
void DomeDirector::gate(const Moment& m)
{
    const double dt = m.dt; DomeShot& s = shot; const float *R = s.tone[0], *O = s.tone[1]; (void)O; const float up = m.gentle ? .35f : .035f, stay = m.gentle ? .25f : .13f, down = m.gentle ? 1.2f : .22f;
    if (breaks(m, 28)) { clock_[2] = 0; big_ = 1; } // it runs apart
    clock_[2] += dt; const double apart = clock_[2];
    if (big_ && (apart > 21 || (apart > 9 && calm_ > 3))) big_ = 0;
    v_[1] = to(v_[1], big_ ? 1 : 0, dt, big_ ? .30 : 1.7); // how far apart
    if (struck_) {
        const float w = .75f + .45f * m.hit; const float d = dice(1); if (d < .36f || d > .72f) a_[0].hit(w); if (d >= .36f) a_[1].hit(w); a_[2].hit(w); if (m.snare > 0 || beats_ % 2) a_[3].hit(w);
        if (beats_ % 8 == 0) { const float k = dice(4); const float c[4][3] = {{1.f, .97f, 1.f}, {-.30f, 0, 0}, {.92f, .95f, 1.f}, {-.06f, 0, 0}}; const float* q = c[int(k * 3.99f)]; for (int i = 0; i < 3; ++i) tint_[i] = q[0] < 0 ? s.tone[0][i] * (1 + q[0]) - q[0] : q[i]; }
    }
    const double lamps = (1 - .92 * soft(.25, .7, build_)) * (1 - hush_), quiet = 1 - full_, breathe = .5 + .5 * std::sin(t_ * .8);
    const float l = flash(a_[0], dt, up, stay, down), r = flash(a_[1], dt, up, stay, down), red = flash(a_[2], dt, up, stay, down * 1.6f), wink = flash(a_[3], dt, up, stay * .6f, down);
    const double left = (std::max(double(l) * (.35 + .75 * full_), .015 + .25 * quiet * breathe)) * lamps, right = (std::max(double(r) * (.35 + .75 * full_), .015 + .25 * quiet * (1 - breathe))) * lamps;
    v_[2] = to(v_[2], 1 - hush_, dt, .06);
    clock_[1] += go_ * (.6 + 2.8 * full_ + 1.9 * v_[1]); clock_[3] += go_ * (1 + 2.2 * full_ + 3 * std::exp(-drop_ * .8));
    const double hot = soft(3.5, 6.5, apart) * v_[1], stream = soft(8.5, 9.5, apart) * (1 - soft(16, 18.5, apart)) * v_[1], lines = soft(14.5, 17, apart) * (1 - soft(21, 25, apart)) * (big_ || apart < 26 ? 1 : 0);
    const double white = v_[1] > .02 ? .34 + .22 * full_ + .55 * std::max(l, r) : 0;
    set(s.fx[0], std::max(left, white * v_[1] * (.5 + .5 * l)) * v_[2], std::max(right, white * v_[1] * (.5 + .5 * r)) * v_[2], (.42 + .34 * full_ + .42 * red + .2 * build_) * (1 - .55 * hush_), (.34 + .30 * full_ + .55 * wink) * (1 - .8 * soft(.5, .95, build_)) * v_[2]);
    set(s.fx[1], v_[1], clock_[1], soft(1.5, 7, apart) * v_[1], hot * (.55 + .6 * std::max(l, r)));
    set(s.fx[2], stream, std::max(0.0, apart - 8.5), clock_[3], (.32 + .34 * full_ + .22 * red) * (1 - .75 * soft(.7, 1, build_)) * (1 - .8 * hush_));
    set(s.fx[3], tint_[0], tint_[1], tint_[2], lines); set(s.fx[4], (1 - v_[1]) * soft(.35, 1, build_) * .95, 0, 0, (.55 + .55 * full_) * (1 - .85 * hush_));
    // light that stands in the air behind the walls' edges
    set(s.lamp[0], 1500, 575, 235, .95); set(s.glow[0], .30 * right * tint_[0] * (1 - v_[1]), .24 * right * tint_[1] * (1 - v_[1]), .32 * right * tint_[2] * (1 - v_[1]), 1.25);
    set(s.lamp[1], 470, 560, 235, .95); set(s.glow[1], .27 * left * (1 - v_[1]), .24 * left * (1 - v_[1]), .34 * left * (1 - v_[1]), 1.25);
    set(s.lamp[2], 973, 620, 330, 1.1); const double door = s.fx[0][2]; set(s.glow[2], .050 * door * R[0], .050 * door * R[1], .050 * door * R[2], 1.5);
    set(s.lamp[3], 960, 640, 900, .55); set(s.glow[3], .045 * v_[1] * (.6 + red) * R[0], .045 * v_[1] * (.6 + red) * R[1], .045 * v_[1] * (.6 + red) * R[2], 1.5);
    // the camera: near at first, then slowly back; into it with the drop
    const double want = big_ ? -1.6 + 1.9 * soft(4, 20, apart) : -1.3 + 3.3 * soft(0, 26, age_) + .5 * std::sin(age_ * .10); eye_ = age_ < .05 ? float(want) : to(eye_, want, dt, m.dropped ? .3 : 1.6);
    push_ = to(push_, 0, dt, .16); if (struck_) push_ += kPush * .05f * m.hit; s.eye[2] = eye_ - push_; s.eye[0] = float(.35 * std::sin(age_ * .13)); s.eye[1] = float(.12 * std::sin(age_ * .17)); s.bloom = .085f;
}

// the windows overhead light row after row, the lamps at the ribs' feet, and through it fly grains in threads. Red; for some bars all white.
void DomeDirector::vault(const Moment& m)
{
    const double dt = m.dt; DomeShot& s = shot; const float *R = s.tone[0], *O = s.tone[1]; (void)O; s.horizon = 737; const float up = m.gentle ? .35f : .035f, stay = m.gentle ? .3f : .13f, down = m.gentle ? 1.3f : .24f;
    if (breaks(m, 32)) { v_[3] = 1; clock_[2] = 0; big_ = 1; v_[5] = 1; }
    clock_[2] += dt; clock_[1] += go_ * (.7 + 3.6 * full_ + 5 * std::exp(-clock_[2] * 1.1) * (big_ ? 1 : 0)); clock_[3] += go_ * (1 + 3.0 * full_);
    if (struck_) { const float w = .8f + .45f * m.hit; const int k = beats_ % 4; a_[0].hit(w); a_[1 + k % 3].hit(w); if (full_ > .6f && dice(2) > .5f) { a_[1].hit(w); a_[2].hit(w); } a_[4].hit(w); a_[5].hit(m.snare > 0 || beats_ % 2 ? w : .4f * w); if (beats_ % 16 == 0 && drop_ > 3) v_[5] = full_ > .55f && dice(6) > .45f ? 1.f : 0.f; }
    if (big_ && drop_ > 7 && beats_ % 16 == 8) big_ = 0;
    v_[4] = to(v_[4], v_[5] > .5f && full_ > .4f && hush_ < .5f && (m.gentle || mild_ || (run_ ? pale_ > .5f : strokeAge_ < .60 * std::clamp(gap_, .30, 1.0))) ? 1 : 0, dt, m.gentle ? .5 : mild_ ? .35 : .012); // white with the beat, coloured again before the next: a quarter of a second and a sixth (measured at 1:03 of the recording)
    const double lamps = (1 - hush_), base = .16 + .40 * full_, slow = .5 + .5 * std::sin(t_ * .7); float f[6]; for (int k = 0; k < 6; ++k) f[k] = flash(a_[k], dt, up, stay, down);
    const double grow = 1 - .0 * build_; double row[4]; for (int k = 0; k < 4; ++k) { const double lit = std::max({base, .95 * f[k == 0 ? 1 : k == 1 ? 2 : 3] * (.35 + .75 * full_), k == 1 ? .8 * f[0] * full_ : 0.0, .30 * (1 - full_) * std::exp(-std::pow(std::fmod(t_ * .55 + 4 - k, 5.0) - 1.2, 2.0) * 1.6), build_ * soft(k * .2, k * .2 + .3, build_)}); row[k] = lit * lamps * grow; }
    set(s.fx[0], row[0], row[1], row[2], row[3]);
    const double foot = (.42 + .30 * full_), t0 = std::max(foot, double(f[4])), t1 = std::max(foot, double(f[5])); set(s.fx[1], t0 * lamps, t0 * lamps, t1 * lamps * .95, t1 * lamps * .95);
    v_[0] = to(v_[0], (.30 + .70 * full_) * (1 - .7 * hush_) , dt, .25); v_[3] = to(v_[3], 0, dt, .9);
    set(s.fx[2], v_[0] * (1 - .45 * v_[9]), clock_[1], .50 + .50 * full_, v_[4]);
    set(s.fx[3], (.18 + .62 * full_) * (1 - hush_), (.30 + .55 * full_ + .3 * f[5]) * (1 - hush_), (.24 + .66 * full_ + .15 * f[5]) * (1 - hush_), 0);
    set(s.fx[4], (.18 + .55 * full_ * slow + .75 * f[0] + .7 * build_) * (1 - hush_), v_[4], (.35 + .75 * f[4] * full_) * (1 - hush_), (.42 + .28 * f[0]) * (1 - .3 * full_) * (1 - hush_));
    set(s.fx[5], (.45 + .5 * full_) * (1 - .8 * hush_), (.75 - .45 * full_ + .2 * build_) * (1 - .9 * hush_), v_[3] * v_[3] * .55, clock_[3]);
    set(s.fx[6], (.10 * full_ + 1.3 * f[5] * (v_[4] > .5f || beats_ % 8 < 2 ? 1 : 0)) * (1 - hush_), v_[8], 0, 0);
    v_[9] = full_ > .5f && v_[4] < .5f && beats_ / 16 % 3 == 1 ? 1.f : 0.f; v_[8] = to(v_[8], v_[9] * (.35 + .75 * std::max(f[4], f[0])) * (1 - hush_), dt, m.gentle ? .6 : v_[9] > v_[8] ? .05 : .16); // for some bars the room at its end is full of light
    // the windows' light in the air under them
    const double air = row[1] * .5 + row[2] * .5; const double w = v_[4]; const auto air3 = [&](double k, double r, double g, double b) { return std::array<double, 3>{k * (r + (1.0 - r) * w * .9), k * (g + (.96 - g) * w * .9), k * (b + (1.05 - b) * w * .9)}; };
    { const auto c = air3((.055 + .06 * w) * air, R[0], R[1] + .02 * R[0], R[2] + .006 * R[0]); set(s.lamp[0], 960, 420, 470, 1.15); set(s.glow[0], c[0], c[1], c[2], 1.6); } { const auto c = air3(.026 * air, R[0], R[1] + .02 * R[0], R[2] + .006 * R[0]); set(s.lamp[1], 960, 120, 900, .7); set(s.glow[1], c[0], c[1], c[2], 1.5); }
    for (int k = 0; k < 2; ++k) { set(s.lamp[2 + k], k ? 1450 : 470, 860, 210, 1.5); const double q = .045 * t0 * lamps; set(s.glow[2 + k], q * R[0], q * R[1], q * R[2], 1.6); }
    { const double q = .09 * v_[0]; const auto c = air3(q, .6 * R[0] + .4 * O[0], .6 * R[1] + .4 * O[1], .6 * R[2] + .4 * O[2]); set(s.lamp[4], 960, 780, 330, .75); set(s.glow[4], c[0], c[1], c[2], 1.5); }
    s.haze[0] = float(.0014 * R[0] + .006 * w * air); s.haze[1] = float(.0014 * R[1] + .007 * w * air); s.haze[2] = float(.0014 * R[2] + .009 * w * air);
    // slowly forward, back again; a push with every kick
    const double want = -3.2 * std::sin(age_ * .055) - (big_ ? 2.2 * std::exp(-clock_[2] * .4) : 0); eye_ = age_ < .05 ? float(want) : to(eye_, want, dt, .7); push_ = to(push_, 0, dt, .15); if (struck_) push_ += kPush * .09f * m.hit;
    s.eye[2] = eye_ - push_; s.eye[0] = float(.7 * std::sin(age_ * .11)); s.eye[1] = float(.25 * std::sin(age_ * .15)); s.bloom = .10f;
}

// black before a lamp, in a rain of light (quiet); dotted lines with the beat; red grains rise and are him (the build); with the drop a red mountain, and white grains blown past him.
void DomeDirector::giant(const Moment& m)
{
    const double dt = m.dt; DomeShot& s = shot; const float *R = s.tone[0], *O = s.tone[1]; (void)O; const float up = m.gentle ? .4f : .03f, stay = m.gentle ? .4f : .14f, down = m.gentle ? 1.6f : .30f;
    if (breaks(m, 32)) { big_ = 1; clock_[2] = 0; v_[6] = m.dropped ? 1.f : .5f; v_[0] = std::max(v_[0], .75f); v_[1] = std::max(v_[1], .55f); }
    // The colonnade in two lights: white lines round him when it is quiet and while it builds; in the long loud parts the lines are neon and we go through them.
    if (bar_ && !next_ && build_ < .1f && full_ > .7f && (big_ ? clock_[2] > 13 : age_ > 9 && loud_ > 12)) { goOn(DomeShot::Neon, false, .45); v_[6] = .55f; v_[5] = dice(9) > .5f ? 1.f : 0.f; return; }
    clock_[2] += dt; clock_[0] += go_ * (.8 + .9 * full_); if (big_ && (clock_[2] > 24 || (clock_[2] > 9 && calm_ > 3))) big_ = 0;
    if (struck_) { const float w = .8f + .4f * m.hit; a_[0].hit(w); if (beats_ % 2 == 0) a_[1].hit(w); if (beats_ % 4 == 0) a_[2].hit(w); if (beats_ % 8 == 0) v_[5] = dice(3) > .4f ? 1.f : 0.f; }
    const float line = flash(a_[0], dt, up, stay, down), col = flash(a_[1], dt, up, stay, down * 1.3f), whirl = flash(a_[2], dt, .06f, .5f, 1.2f);
    v_[0] = to(v_[0], big_ ? 1 : soft(.15, .85, build_), dt, big_ ? .12 : .5);       // him, of red grains
    v_[1] = to(v_[1], big_ ? .72 + .28 * full_ : .55 * soft(.35, 1, build_), dt, big_ ? .30 : 1.0);
    const bool wash = big_ && (std::fmod(clock_[2], 12.0) > 5.5); v_[2] = to(v_[2], wash ? 1 : 0, dt, .35); v_[6] = to(v_[6], 0, dt, .8);
    clock_[3] += go_ * (1.3 + .8 * line); clock_[4] += go_ * (1 + 1.4 * line);
    const double red = std::max(v_[0], v_[1]), lamp = std::max(0.0, 1 - 1.1 * red) * (.55 + .45 * full_ + .35 * line) * (1 - hush_) * std::min(1.0, age_ / 1.2);
    v_[3] = to(v_[3], full_ > .45f && !big_ ? 1 : 0, dt, .5);
    set(s.fx[0], lamp, (.02 + .85 * line * (.10 + .90 * full_) + .25 * v_[3]) * std::max(0.0, 1 - 1.15 * red) * (1 - hush_), (.75 - .3 * v_[3]) * (1 - .8 * red) * (1 - .9 * hush_) + .25 * hush_, clock_[0]);
    set(s.fx[1], v_[0] * (1 - .85 * hush_), v_[1] * (1 - .9 * hush_), v_[2] * (.75 + .4 * line), clock_[3]);
    set(s.fx[2], (.25 + .85 * whirl) * v_[3] * (1 - hush_) * std::max(0.0, 1 - 1.1 * red) + .16 * (1 - full_) * (1 - red) * (1 - hush_), clock_[4], (.75 * v_[5] * v_[3] * (.4 + .7 * line) + .10 * red) * (1 - hush_), (.015 + .75 * col * (.08 + .92 * full_) + .24 * v_[3]) * std::max(0.0, 1 - 1.15 * red) * (1 - hush_));
    set(s.fx[3], v_[6] * v_[6] * .8, 0, 0, 0);
    // the lamp over him
    const double pulse = .85 + .15 * line; set(s.lamp[0], 952, -40, 330, .95); set(s.glow[0], .46 * lamp * pulse, .37 * lamp * pulse, .345 * lamp * pulse, 1.45); set(s.lamp[1], 952, 60, 760, 1.15); set(s.glow[1], .068 * lamp * pulse, .058 * lamp * pulse, .058 * lamp * pulse, 1.7);
    const double glow = red * (1 - hush_) * (.6 + .5 * line); set(s.lamp[2], 952, -30, 420, .85); set(s.glow[2], .32 * glow * R[0], .32 * glow * R[1], .32 * glow * R[2], 1.5); set(s.lamp[3], 952, 760, 1050, .75); set(s.glow[3], .06 * v_[1] * glow * R[0], .06 * v_[1] * glow * R[1], .06 * v_[1] * glow * R[2], 1.6);
    const double want = big_ ? .8 + 1.6 * soft(0, 20, clock_[2]) : -.9 + 1.8 * soft(0, 30, age_); eye_ = age_ < .05 ? float(want) : to(eye_, want, dt, 1.4); push_ = to(push_, 0, dt, .16); if (struck_) push_ += kPush * .05f * m.hit;
    s.eye[2] = eye_ - push_; s.eye[0] = float(.45 * std::sin(age_ * .12)); s.eye[1] = float(.15 * std::sin(age_ * .16)); s.bloom = .08f;
}

// the name, full of red grains; with the beats lightning grows out of its letters, white with the strongest; black; then light flies past us on every side.
void DomeDirector::bolt(const Moment& m)
{
    const double dt = m.dt; DomeShot& s = shot; const float *R = s.tone[0], *O = s.tone[1]; (void)O;
    if (breaks(m, 32)) { big_ = 1; clock_[2] = 0; }
    clock_[2] += dt; if (big_ && (clock_[2] > 9 || (clock_[2] > 5 && calm_ > 2))) { big_ = 0; age_ = std::max(age_, 20.0); }
    if (struck_) { const float w = .7f + .5f * m.hit; a_[0].hit(w); if (beats_ % 4 == 0 || m.snare > 0) a_[1].hit(w);
        if (stroke1_[strokeAt_].age > (full_ > .5f ? .30 : .55)) { const float side = strokeAt_ & 1 ? 1.f : -1.f; const int id = stroke1_[strokeAt_].id + 1; strokeAt_ = (strokeAt_ + 1) % 3; stroke1_[strokeAt_] = {0, side * (dice(31) > .5f ? 1.f : -1.f) * (.10f + .52f * dice(32)), .07f + .24f * dice(33), (.35f + .65f * m.hit) * (.25f + .75f * full_), id}; } } // each drum lights up another part of the clouds
    for (Stroke& q : stroke1_) q.age += dt;
    const float grow = flash(a_[0], dt, m.gentle ? .4f : .05f, m.gentle ? .3f : .10f, m.gentle ? 1.6f : .55f, .20f), white = flash(a_[1], dt, .03f, .12f, .35f, 0) * (mild_ ? .45f : 1.f);
    const double calmReach = .06 + .10 * (.5 + .5 * std::sin(t_ * .5)), reach = calmReach + (.25 + .75 * grow) * full_ * 1.05 + 1.3 * build_ * build_; v_[0] = to(v_[0], reach, dt, reach > v_[0] ? .06 : .30);
    clock_[0] += go_ * (.6 + 1.1 * full_ + 1.5 * build_); clock_[4] += go_ * (1 + 1.5 * full_);
    v_[1] = to(v_[1], big_ && clock_[2] < 6.5 ? 1 : 0, dt, big_ ? .05 : .8); v_[2] = to(v_[2], big_ && clock_[2] > .35 && clock_[2] < 1.7 ? 0 : 1, dt, big_ && clock_[2] < 1.7 ? .12 : .35); // gone for some beats, then back out of the light that flies past v_[3] = to(v_[3], clock_[2] > 3.5 && clock_[2] < 16 ? 1 : 0, dt, 1.2);
    const double on = v_[2] * (1 - hush_) * std::min(1.0, age_ / .8), hot = std::clamp(std::max(double(white) * full_ * .85, soft(.45, .95, build_)), 0.0, 1.0);
    set(s.fx[0], on, .75 + .45 * full_ + .35 * grow, clock_[0], hot); set(s.fx[1], big_ ? v_[0] : v_[0], 1, v_[1] * (1 - hush_), std::min(clock_[2], 60.0));
    if (!big_ && v_[1] < .02f) s.fx[1][3] = 0;
    set(s.fx[2], v_[3] * (1 - .7 * hush_) * (.45 + .5 * full_), clock_[4] , std::clamp(1 - .8 * (full_ > .5f && !big_ ? 1.0 : 0.0), 0.0, 1.0), 1 + .9 * std::exp(-age_ / 5.0)); clock_[3] += dt * (1 + .6 * full_); set(s.fx[3], (.35 + .5 * grow * full_) * on, clock_[3], (.20 + .10 * std::sin(t_ * .23) + .16 * full_ + .25 * build_ * build_) * (1 - .9 * hush_) * std::min(1.0, age_ / 1.5), (1 - .85 * hush_) * std::min(1.0, age_ / 1.5));
    for (int k = 0; k < 3; ++k) { const Stroke& q = stroke1_[k]; const double rise = mild_ ? .07 : .025, a = q.age, fall = m.gentle ? .9 : mild_ ? .42 : .26, lit1 = (a < rise ? a / rise : std::exp(-(a - rise) / fall) + .30 * std::exp(-std::pow((a - rise - .20) / .05, 2))) * q.hard * (mild_ ? .62 : 1) * (1 - hush_); set(s.fx[4 + k], q.x, q.y, lit1, q.id);
        set(s.lamp[4 + k], 960 + 1371 * q.x, 540 - 1371 * q.y, 430, .8); for (int c = 0; c < 3; ++c) s.glow[4 + k][c] = float(.045 * lit1 * (.35 * R[c] + .45 * O[c] + .30)); s.glow[4 + k][3] = 1.4f; }
    const double lit = on * (.35 + .8 * grow * full_ + .8 * hot); set(s.lamp[0], 960, 560, 640, .55); for (int c = 0; c < 3; ++c) s.glow[0][c] = float(.045 * lit * (R[c] * (1 - .7 * hot) + .25 * O[c] + hot)); s.glow[0][3] = 1.5f;
    for (int k = 0; k < 2; ++k) { const double q = v_[1] * std::exp(-clock_[2] * .35) * (.8 + .4 * grow); set(s.lamp[1 + k], k ? 1900 : 20, 660, 620, .55); set(s.glow[1 + k], .13 * q, .075 * q, .055 * q, 1.2); } set(s.lamp[3], 960, 600, 1100, .8); set(s.glow[3], .016 * v_[1], .011 * v_[1], .012 * v_[1], 1.5);
    push_ = to(push_, 0, dt, .16); if (struck_) push_ += kPush * .06f * m.hit; s.eye[2] = float(-push_ - .9 * build_ * build_ + .4 * std::sin(age_ * .1)); s.eye[0] = float(.4 * std::sin(age_ * .12)); s.eye[1] = float(.15 * std::sin(age_ * .17)); s.bloom = float(.11 + .05 * hot);
}

// grains rush at us out of the dark, slabs of light rise between them; a lamp comes on over who stands there, the pillars are dotted lines that flash with the
// beat, white and coloured in turn; before the drop only the lamp and his black figure; with it lightning all over the stone.
void DomeDirector::pillars(const Moment& m)
{
    const double dt = m.dt; DomeShot& s = shot; const float *R = s.tone[0], *O = s.tone[1]; s.horizon = 600; const float up = m.gentle ? .4f : .035f, stay = m.gentle ? .4f : .13f, down = m.gentle ? 1.5f : .28f;
    if (breaks(m, 32)) { big_ = 1; clock_[2] = 0; v_[6] = m.dropped ? 1.f : .4f; v_[1] = 0; v_[8] = 1.f; }
    clock_[2] += dt; if (big_ && (clock_[2] > 30 || (clock_[2] > 9 && calm_ > 3))) big_ = 0;
    if (struck_) { const float w = .75f + .45f * m.hit; a_[0].hit(w); a_[1 + beats_ % 3].hit(w); if (full_ > .6f && dice(2) > .55f) a_[1 + (beats_ + 1) % 3].hit(w); if (beats_ % 4 == 0) a_[4].hit(w); if (beats_ % (mild_ ? 8 : 2) == 0) v_[5] = dice(3) > .45f ? 1.f : 0.f; }
    float f[5]; for (int k = 0; k < 5; ++k) f[k] = flash(a_[k], dt, up, stay, k == 4 ? .9f : down);
    const double start = soft(.6, 5.5, age_) * (1 - soft(12, 17, age_)), again = big_ ? std::exp(-clock_[2] * .35) : 0, slabs = std::max(drop_ > 90 || age_ < 17 ? start : 0.0, again); // the slabs: at the beginning, and again with the drop
    v_[1] = to(v_[1], std::max({slabs, .18 + .10 * f[4], .0}), dt, big_ && clock_[2] < 1 ? .12 : .9); v_[2] = to(v_[2], std::max(slabs * (.75 + .5 * f[0]), (.12 + .30 * f[4]) * (1 - .8 * build_)), dt, .06);
    v_[3] = to(v_[3], big_ ? 1 : .0 + .25 * soft(.5, 1, full_) * soft(12, 24, age_), dt, big_ ? .15 : 1.2); // lightning
    const double shown = soft(5, 11, age_) + again, alone = build_ > .02f ? soft(.22, .72, build_) : 0, rush = std::max((1 - soft(8, 16, age_)) * soft(0, 1.5, age_), .10 * (1 - full_)) + .9 * again;
    clock_[0] += go_ * (.8 + 1.5 * full_ + 1.6 * v_[3]); clock_[1] += go_ * (.8 + .8 * full_); clock_[3] += go_ * (2.6 + 4.5 * again + 3.0 * start); v_[6] = to(v_[6], 0, dt, .8); v_[4] = to(v_[4], v_[5] > .5f && full_ > .35f ? 1 : .15 * f[4], dt, m.gentle ? .5 : calmer(.04));
    const double on = (1 - hush_), lamp = std::min(1.0, shown) * (.55 + .30 * f[4] + .25 * alone) * (1 - .92 * hush_), dots = std::min(1.0, shown) * (.22 + .55 * full_ * (.4 + .6 * f[0]) + .2 * full_) * (1 - .93 * alone) * on;
    v_[7] = to(v_[7], big_ && int(clock_[2] / 6.4) % 2 == 1 ? 1 : 0, dt, .5); // his colour changes, and the lamp's
    set(s.fx[0], lamp, v_[1], v_[2] * on, rush * on * .8); set(s.fx[1], dots, v_[4], v_[3] * (1 - alone) * on, clock_[0]);
    set(s.fx[2], (.10 + .75 * f[0] * (.3 + .7 * full_)) * std::min(1.0, shown) * (1 - alone) * (1 - .6 * v_[3]) * on, (.10 + .30 * full_ + .85 * v_[3]) * std::min(1.0, shown) * (1 - .96 * alone) * on, 1 - v_[7], v_[7] * .85);
    set(s.fx[3], (.25 + .55 * full_) * std::min(1.0, shown) * (1 - .8 * alone) * on, (.30 + .45 * full_ + .3 * f[0]) * std::min(1.0, shown) * (1 - .85 * alone) * on, v_[3] * (.35 + .65 * f[0]) * on * (1 - alone), clock_[3]);
    const double wide = .35 * full_ * (1 - .5 * v_[3]) + .30 * v_[3]; set(s.fx[4], wide + f[1] * full_, wide + f[2] * full_, wide + f[3] * full_, wide + .8 * f[0] * full_); set(s.fx[5], v_[6] * v_[6] * .7, clock_[1], slabs, 0);
    set(s.lamp[0], 960, 600, 300, 1.2); for (int c = 0; c < 3; ++c) s.glow[0][c] = float(.055 * lamp * (1 - .6 * v_[7]) + .10 * v_[2] * slabs * (.8 * R[c] + .5 * O[c])); s.glow[0][3] = 1.4f;
    set(s.lamp[1], 960, 700, 1000, .7); for (int c = 0; c < 3; ++c) s.glow[1][c] = float(.030 * v_[4] * dots + .020 * dots * R[c] + .024 * v_[3] * on * (v_[4] * .8 + .2 * O[c])); s.glow[1][3] = 1.5f; for (int c = 0; c < 3; ++c) s.haze[c] = float(rush * on * (c == 2 ? .010 : c == 0 ? .0022 : .0016));
    // forward all the time, back again with the drop
    const double want = -5.5 * soft(6, 60, age_) + (big_ ? 2.0 * std::exp(-clock_[2] * .5) - 1.8 * soft(0, 26, clock_[2]) : 0); eye_ = age_ < .05 ? 3.f : to(eye_, want, dt, 1.5); push_ = to(push_, 0, dt, .16); if (struck_) push_ += kPush * .06f * m.hit;
    s.eye[2] = eye_ - push_; s.eye[0] = float(.5 * std::sin(age_ * .10)); s.eye[1] = float(.2 * std::sin(age_ * .13)); s.bloom = .09f;
}

// a vault far away, there for the length of a beat and gone again, white and golden in turn; in between only who stands in its door and the heaps of sparks
// beside it. It comes nearer all the time. Later its air turns; then the whole hall is full of grains that stream out of it.
void DomeDirector::cocoon(const Moment& m)
{
    const double dt = m.dt; DomeShot& s = shot; const float *R = s.tone[0], *O = s.tone[1]; s.horizon = 690; const float up = m.gentle ? .4f : .035f, stay = m.gentle ? .5f : .16f, down = m.gentle ? 1.8f : .32f;
    // In the recording one comes nearer all the time and is in it at last: a build flies us to its door, with the drop we are through (gates). Without a build it draws us in when it has been loud for a while.
    if (breaks(m, 32)) { if (m.dropped) { goOn(DomeShot::Gates, true, .42); return; } big_ = 1; clock_[2] = 0; v_[5] = 1; }
    if (big_ && clock_[2] > 1.2) { goOn(DomeShot::Gates, true, .95); return; } // nothing dropped: no cut, we fly in at its door
    clock_[2] += dt; if (big_ && (clock_[2] > 28 || (clock_[2] > 9 && calm_ > 3))) big_ = 0;
    if (struck_) { const float w = .8f + .4f * m.hit; if (full_ > .35f || beats_ % 2 == 0 || m.gentle) a_[0].hit(w); a_[1].hit(w); if (beats_ % 4 == 0) a_[2].hit(w); if (full_ > .5f ? beats_ % (mild_ ? 8 : 2) == 0 : beats_ % (mild_ ? 8 : 4) == 0) v_[5] = v_[5] > .5f ? 0.f : 1.f; }
    const float beat = flash(a_[0], dt, up, stay, down), quick = flash(a_[1], dt, up, stay, down * .8f), bar = flash(a_[2], dt, .05f, .3f, 1.1f);
    const double on = 1 - hush_, near = std::min(1.0, age_ / 1.5);
    v_[1] = to(v_[1], v_[5], dt, m.gentle ? .8 : calmer(.03));                                  // white or golden
    v_[2] = to(v_[2], big_ || (full_ > .5f && loud_ > 14) ? 1 : .8 * soft(.2, .8, build_), dt, big_ ? .25 : .8);     // its air turns
    v_[3] = to(v_[3], big_ && clock_[2] > .3 ? .55 + .45 * full_ : .16 * full_ * soft(14, 26, age_) + .6 * soft(.25, .9, build_), dt, big_ ? 1.6 : 1.5); v_[6] = to(v_[6], 0, dt, .8);
    clock_[0] += go_ * (.9 + 1.0 * full_ + 1.6 * build_); clock_[1] += go_ * (1 + 1.6 * full_ + 2.5 * std::exp(-clock_[2] * .7) * (big_ ? 1 : 0)); clock_[3] += go_ * (1 + 1.5 * full_ + 4 * std::exp(-clock_[2] * .8) * (big_ ? 1 : 0));
    const double rest = .06 + (mild_ ? .30 : .10) * full_ + .10 * bar + .45 * build_ * build_ + .22 * v_[2], light = std::max(rest, beat * (.45 + .60 * full_)) * on * near;
    set(s.fx[0], light * (1 - .45 * v_[2]), v_[1], clock_[0], light * (.75 - .35 * v_[2])); set(s.fx[1], light * (.34 - .08 * v_[2]), v_[2] * (.30 + .50 * beat) * on, clock_[1], v_[3] * on * (.60 + .55 * quick));
    v_[4] = to(v_[4], soft(10, 16, age_), dt, .5); // the heaps settle into boards with a name
    set(s.fx[2], clock_[3], (.35 + .40 * bar + .3 * quick * full_) * on * (1 - .7 * v_[4]), v_[4] * (.40 + .35 * quick) * on, .10 + .35 * v_[3] * on); set(s.fx[3], (.15 + .5 * full_) * on, 0, (.55 + .35 * quick) * (1 - .9 * hush_) * near, 0); set(s.fx[4], v_[6] * v_[6] * .8, 0, 0, 0);
    // light in the haze round the vault, as large as this is seen
    const double far = 30.0 / std::max(8.0, 30.0 + eye_), size = 520 * far, y = 690 - 150 * far; set(s.lamp[0], 960, y, size, .95); const double w = v_[1]; for (int c = 0; c < 3; ++c) s.glow[0][c] = float(.085 * light * (w + (1 - w) * (.45 * R[c] + .75 * O[c]))); s.glow[0][3] = 1.35f;
    set(s.lamp[1], 960, 700, 1100, .75); for (int c = 0; c < 3; ++c) s.glow[1][c] = float(.020 * light * (w + (1 - w) * (.5 * R[c] + .7 * O[c])) + .030 * v_[3] * on * (.8 * R[c] + .4 * O[c])); s.glow[1][3] = 1.5f;
    const double afar = 22 - 24.5 * (1 - std::exp(-age_ / 13)), in1 = big_ ? 1 : soft(.05, .95, build_), want = afar + (-25.5 - afar) * in1 * in1; eye_ = age_ < .05 ? 22.f : to(eye_, want, dt, big_ ? .45 : 1.6 - 1.1 * in1); push_ = to(push_, 0, dt, .16); if (struck_) push_ += kPush * .10f * m.hit;
    s.eye[2] = eye_ - push_; s.eye[0] = float(.4 * std::sin(age_ * .10)); s.eye[1] = float(.2 * std::sin(age_ * .13)); s.bloom = .10f;
}
// gates of solid light over a floor of grains. We go through them, faster when it is loud; with every beat the light runs from the
// furthest to the nearest, white and coloured in turn; with the drop all of them at once.
void DomeDirector::gates(const Moment& m)
{
    const double dt = m.dt; DomeShot& s = shot; const float *R = s.tone[0], *O = s.tone[1]; s.horizon = 737; const float up = m.gentle ? .4f : .035f, stay = m.gentle ? .4f : .12f, down = m.gentle ? 1.6f : .30f;
    if (breaks(m, 32)) { big_ = 1; clock_[2] = 0; v_[6] = m.dropped ? 1.f : .4f; v_[5] = 1; }
    clock_[2] += dt; if (big_ && (clock_[2] > 26 || (clock_[2] > 9 && calm_ > 3))) big_ = 0; if (calm_ > 5 && !big_ && age_ > 14) fadeTo(DomeShot::Cocoon); // quiet for long: outside again
    if (struck_) { const float w = .8f + .4f * m.hit; a_[0].hit(w); clock_[4] = 0; v_[7] = w; const float d = dice(3); v_[10] = big_ && beats_ % 4 == 0 ? 1.f : d < .38f ? 1.f : d < .69f ? .12f : 1.f; v_[11] = big_ && beats_ % 4 == 0 ? 1.f : d < .38f ? .12f : 1.f; if (beats_ % 4 == 0) a_[1].hit(w); if (full_ > .5f ? beats_ % (mild_ ? 8 : 2) == 0 : beats_ % 8 == 0) v_[5] = v_[5] > .5f ? 0.f : 1.f; }
    const float beat = flash(a_[0], dt, up, stay, down), bar = flash(a_[1], dt, .05f, .3f, 1.0f); const double on = 1 - hush_; clock_[4] += dt;
    v_[1] = to(v_[1], v_[5] > .5f && full_ > .3f ? 1 : 0, dt, m.gentle ? .8 : calmer(.03)); v_[6] = to(v_[6], 0, dt, .8); v_[2] = to(v_[2], big_ ? 1 : 0, dt, big_ ? .1 : 1.2);
    v_[8] = to(v_[8], mild_ ? .45f + .55f * v_[10] : v_[10], dt, m.gentle ? .5 : calmer(.03)); v_[9] = to(v_[9], mild_ ? .45f + .55f * v_[11] : v_[11], dt, m.gentle ? .5 : calmer(.03)); // which side is lit: left, right, or both
    clock_[1] += go_ * (.8 + 1.3 * full_); clock_[3] += go_ * (1 + full_); const double speed = m.gentle ? 1.1 : .9 + 2.6 * full_ + 2.0 * build_ + 13 * v_[6] * v_[6] + 1.6 * v_[2];
    clock_[0] += glide_ * speed * (1 - .7 * hush_); if (clock_[0] >= 8.5) { const double n = std::floor(clock_[0] / 8.5); clock_[0] -= 8.5 * n; clock_[5] = std::fmod(clock_[5] + n, 42); for (int k = 0; k < 6; ++k) lit_[k] = lit_[k + 1]; lit_[6] = 0; } // one of them is behind us: what was the second is the first
    // the light of each: a wave from far to near with the beat
    double L[7]; const double step = m.gentle ? .22 : .045, rest = (.05 + (mild_ ? .33 : .05) * full_ + .10 * bar) * (1 - .8 * build_); for (int k = 0; k < 7; ++k) { const double x = k - clock_[0] / 8.5 /* where it is by now */, a = clock_[4] - (6 - x) * step, w = a < 0 ? 0 : a < up + stay ? std::min(1.0, a / up) : std::exp(-(a - up - stay) / (down * .5)); const double wave = v_[7] * w * (.35 + .75 * full_), all = v_[2] * (.14 + .80 * beat), creep = build_ * soft(x / 7, x / 7 + .2, 1.15 - build_) * .8; L[k] = std::max({rest, wave, all, creep}) * on * soft(0, .8, 6 - x); lit_[k] = std::max(float(L[k]), lit_[k] * float(std::exp(-dt / (hush_ > .3f ? .03 : m.gentle ? .7 : mild_ ? .26 : .11)))); L[k] = lit_[k]; } // what the last beat lit goes out in its own time
    set(s.fx[0], L[0], L[1], L[2], L[3]); set(s.fx[1], L[4], L[5], L[6], v_[1]);
    set(s.fx[2], (.65 + .85 * full_ + .3 * beat) * on, clock_[1], (.60 + 1.0 * full_) * on, (.10 + .55 * full_ + .45 * v_[2]) * on); set(s.fx[3], (.45 + .35 * beat) * on * soft(1, 4, age_), (.45 + .5 * full_) * on, (.55 + .35 * beat) * on, clock_[3]);
    set(s.fx[4], v_[6] * v_[6] * .6, .25 + .30 * full_ + .30 * v_[2], .9, 0); set(s.fx[6], clock_[0], v_[8], v_[9], clock_[5]);
    double sum = 0; for (double l : L) sum += l / 7; const double w = v_[1]; set(s.lamp[0], 960, 640, 560, .75); for (int c = 0; c < 3; ++c) s.glow[0][c] = float(.060 * sum * (.40 * w + (1 - w) * (.55 * R[c] + .6 * O[c]))); s.glow[0][3] = 1.5f;
    set(s.lamp[2], 960, 745, 190, 1.0); for (int c = 0; c < 3; ++c) s.glow[2][c] = float(.16 * sum * (.45 * w + (1 - w) * (.5 * R[c] + .6 * O[c]))); s.glow[2][3] = 1.3f; // round the one they lead to
    set(s.lamp[1], 960, 500, 1300, .8); for (int c = 0; c < 3; ++c) s.glow[1][c] = float(.036 * sum * (w * .55 * (c == 2 ? 1.08 : .95) + (1 - w) * (.6 * R[c] + .45 * O[c]))); s.glow[1][3] = 1.4f; for (int c = 0; c < 3; ++c) s.haze[c] = float(.0012 * R[c] + .004 * sum * w);
    push_ = to(push_, 0, dt, .15); if (struck_) push_ += kPush * .05f * m.hit; s.eye[2] = -push_; s.eye[0] = float(1.1 * std::sin(age_ * .16)); s.eye[1] = float(.35 * std::sin(age_ * .21)); s.bloom = .10f;
}

// a shaft of light falls on him in the middle of a sunken land. Each beat runs outwards over it, cold and warm in turn; before the drop everything begins to fall upwards;
// with it the land is thrown up in a ring, and the rocks come apart.
void DomeDirector::crater(const Moment& m)
{
    const double dt = m.dt; DomeShot& s = shot; const float *R = s.tone[0], *O = s.tone[1]; s.horizon = 640; const float up = m.gentle ? .4f : .035f, stay = m.gentle ? .4f : .12f, down = m.gentle ? 1.6f : .34f;
    if (breaks(m, 32)) { big_ = 1; clock_[2] = 0; v_[6] = m.dropped ? 1.f : .4f; if (clock_[5] <= 0) clock_[5] = .02; }
    clock_[2] += dt; if (big_ && (clock_[2] > 26 || (clock_[2] > 9 && calm_ > 3))) big_ = 0;
    if (struck_) { const float w = .75f + .45f * m.hit; a_[0].hit(w); if (beats_ % 4 == 0) a_[1].hit(w); if (beats_ % 32 == 0) v_[5] = v_[5] > .5f ? 0.f : 1.f;
        const float since = shock_[shockAt_].far / 17, hard = (.40f + .60f * m.hit) * (.40f + .60f * full_) * (m.kick > 0 || m.snare <= 0 ? 1.f : .60f) * std::clamp(since / .34f, .25f, 1.f); shockAt_ = (shockAt_ + 1) % 4; shock_[shockAt_] = {0, hard}; } // in a roll many weak ones, not one great shaking
    const float beat = flash(a_[0], dt, up, stay, down), bar = flash(a_[1], dt, .05f, .3f, 1.2f); const double on = 1 - hush_, in = std::min(1.0, age_ / 2.5);
    for (Shock& q : shock_) q.far += float(dt) * (m.gentle ? 8 : 17);
    if (clock_[5] > 0) { clock_[5] += dt * 17; if (clock_[5] > 60) clock_[5] = 0; }
    v_[1] = to(v_[1], v_[5] > .5f && full_ > .25f ? 1 : 0, dt, 1.6); v_[2] = to(v_[2], big_ ? 1 : 0, dt, big_ ? .1 : 1.4); v_[3] = to(v_[3], build_ > .3f && !big_ ? 1 : 0, dt, .8); v_[4] = to(v_[4], big_ && clock_[2] < 10 ? 1 : 0, dt, big_ ? .25 : 2.5); v_[6] = to(v_[6], 0, dt, .9);
    clock_[0] += dt * (1 + 1.1 * full_ + 1.2 * build_); clock_[1] += dt * (1 + .8 * full_); clock_[3] += dt * (.85 + .30 * full_ + .25 * v_[2]); // at an even pace: what goes with the drum is the wave
    for (int k = 0; k < 4; ++k) { s.fx[5][k] = shock_[k].far; s.fx[6][k] = float(shock_[k].hard * soft(0, .9, shock_[k].far) * std::exp(-shock_[k].far / 15) * soft(44, 30, shock_[k].far) * on); }
    set(s.fx[0], (.62 + .20 * bar + .35 * build_) * (1 - .9 * hush_) * in, 1 + .9 * v_[2] - .35 * build_, clock_[0], v_[3]);
    set(s.fx[1], (.34 + .50 * full_ + .18 * beat * full_ + .35 * v_[2]) * on * in, v_[1], 0, 0);
    set(s.fx[2], (.03 + .30 * beat * full_ + .45 * beat * v_[2]) * on * in * (1 - .5 * build_), (.02 + .06 * full_ + .85 * v_[2]) * on * in * (1 - .8 * build_), v_[1] * .9, clock_[1]);
    set(s.fx[3], (.80 + .12 * beat) * on * in, v_[6] * .45, (.15 + .55 * full_ + .7 * v_[2]) * on, clock_[3]); set(s.fx[4], (.35 + .5 * full_) * on * in, clock_[1], v_[6] * v_[6] * .5, clock_[5]);
    constexpr bool own = true; const float cold[3] = {own ? R[0] : .17f, own ? R[1] : .115f, own ? R[2] : 1.05f}; set(s.lamp[0], 960, 380, 150, 3.4); for (int c = 0; c < 3; ++c) s.glow[0][c] = float(.085 * s.fx[0][0] * cold[c]); s.glow[0][3] = 1.3f;
    set(s.lamp[1], 960, 800, 420, .30); for (int c = 0; c < 3; ++c) s.glow[1][c] = float(.10 * s.fx[1][0] * (.6 * O[c] + .4 * (own ? O[c] : R[c]))); s.glow[1][3] = 1.4f; set(s.lamp[2], 960, 660, 1200, .7); for (int c = 0; c < 3; ++c) s.glow[2][c] = float(.022 * s.fx[1][0] * ((1 - .7 * v_[1]) * cold[c] + .8 * v_[1] * O[c])); s.glow[2][3] = 1.6f;
    const double want = big_ ? 1.6 - 3.2 * soft(0, 26, clock_[2]) : 2.2 - 4.6 * soft(0, 45, age_); eye_ = age_ < .05 ? float(want) : to(eye_, want, dt, 1.4); push_ = to(push_, 0, dt, .16); if (struck_) push_ += kPush * .06f * m.hit;
    s.eye[2] = eye_ - push_; s.eye[0] = float(1.3 * std::sin(age_ * .09)); s.eye[1] = float(.35 + .35 * std::sin(age_ * .12)); s.bloom = .09f;
}

// Levity, 4:50: threads of every colour over the whole screen. One kind of them after the other lights up with the beats; the mark in the middle comes undone between them.
void DomeDirector::silk(const Moment& m)
{
    const double dt = m.dt; DomeShot& s = shot; const float up = m.gentle ? .4f : .04f, stay = m.gentle ? .4f : .12f, down = m.gentle ? 1.7f : .40f;
    if (breaks(m, 32)) { big_ = 1; clock_[2] = 0; v_[6] = m.dropped ? 1.f : .4f; }
    clock_[2] += dt; if (big_ && (clock_[2] > 26 || (clock_[2] > 9 && calm_ > 3))) big_ = 0;
    if (struck_) { const float w = .75f + .45f * m.hit; a_[beats_ % 4].hit(w); if (full_ > .65f && dice(2) > .5f) a_[(beats_ + 2) % 4].hit(w); a_[4].hit(w); if (beats_ % 4 == 0) a_[5].hit(w); }
    float f[6]; for (int k = 0; k < 6; ++k) f[k] = flash(a_[k], dt, up, stay, k == 5 ? 1.2f : down, k == 4 ? .15f : -1.f); const double on = 1 - hush_, in = std::min(1.0, age_ / 2.0);
    v_[1] = to(v_[1], .45 + .35 * full_ + .20 * build_ + (big_ ? .2 : 0), dt, big_ ? .4 : 1.5); v_[2] = to(v_[2], big_ ? 1 : 0, dt, big_ ? .1 : 1.5); v_[6] = to(v_[6], 0, dt, .9);
    clock_[0] += go_ * (.9 + 1.7 * full_ + 1.4 * v_[2]); clock_[1] += go_ * (.022 + .055 * full_ + .06 * v_[2] - .05 * build_) * (m.gentle ? .6 : 1); clock_[3] = std::fmod(clock_[3] + glide_ * (.35 + 1.1 * full_ + 1.2 * v_[2] + 9 * v_[6] * v_[6]), 33.0 * 40);
    v_[3] = to(v_[3], build_ > .05f ? .1 : .30 + .75 * (1 - f[4]) * full_, dt, f[4] > .6f ? .06 : .35); // undone between the beats, whole with them
    set(s.fx[0], (.55 + .55 * full_) * on * in, std::min(1.f, v_[1]), clock_[0], .10 * f[5] + .55 * v_[6]); set(s.fx[1], (.25 + .75 * f[4] * (.3 + .7 * full_)) * on * in, (.35 + .45 * full_ + .5 * f[4] * full_) * on * in, v_[3], 0);
    set(s.fx[2], clock_[3], .22 * std::sin(age_ * .06), v_[6] * v_[6] * .6, (.30 + .6 * full_) * on * in); const double rest = .30 + .15 * full_ + .25 * v_[2]; set(s.fx[3], rest + 1.0 * f[0] * (.3 + .7 * full_), rest + 1.0 * f[1] * (.3 + .7 * full_), rest + 1.0 * f[2] * (.3 + .7 * full_), rest + 1.0 * f[3] * (.3 + .7 * full_));
    set(s.lamp[0], 960, 540, 330, .9); const double g = (.03 + .05 * f[4] * full_) * on * in; set(s.glow[0], g, .95 * g, g, 1.4); const float *R = s.tone[0]; set(s.lamp[1], 960, 540, 1200, .7); for (int c = 0; c < 3; ++c) s.glow[1][c] = float(.014 * (.5 + full_) * on * in * (.6 * R[c] + .4 * (c == 2 ? 1 : .3))); s.glow[1][3] = 1.6f;
    const double want = big_ ? 1.0 - 1.4 * soft(0, 20, clock_[2]) : .8 * std::sin(age_ * .08); eye_ = age_ < .05 ? float(want) : to(eye_, want, dt, 1.4); push_ = to(push_, 0, dt, .16); if (struck_) push_ += kPush * .10f * m.hit;
    s.eye[2] = eye_ - push_; s.eye[0] = float(.7 * std::sin(age_ * .11)); s.eye[1] = float(.4 * std::sin(age_ * .14)); s.bloom = .10f;
}

// Dab The Sky, 41:00 on; Levity, 12:20 on: lamps in pairs, one after the other with the beats, now one side, now both; a glowing orb at the end; blue lamps and a red orb, for some bars all of one
// colour. With the drop a ring runs out of the orb over floor and walls, and threads creep over these.
void DomeDirector::lamps(const Moment& m)
{
    const double dt = m.dt; DomeShot& s = shot; const float *R = s.tone[0], *O = s.tone[1]; s.horizon = 760; const float up = m.gentle ? .4f : .035f, stay = m.gentle ? .4f : .12f, down = m.gentle ? 1.6f : .34f;
    if (breaks(m, 32)) { big_ = 1; clock_[2] = 0; v_[6] = m.dropped ? 1.f : .4f; clock_[4] = .01; v_[5] = 1; }
    clock_[2] += dt; if (big_ && (clock_[2] > 28 || (clock_[2] > 9 && calm_ > 3))) big_ = 0;
    if (struck_) { const float w = .75f + .45f * m.hit; const int k = beats_ % 8; if (k < 5) a_[k].hit(w); else for (int i = 0; i < 5; ++i) a_[i].hit(w); if (full_ > .6f && k < 5) a_[(k + 2) % 5].hit(w * .8f); a_[5].hit(w); const float d = dice(2); v_[10] = k >= 5 || d < .4f ? 0.f : d < .7f ? .92f : -.92f; if (beats_ % 16 == 0) v_[5] = dice(7) > .55f ? 1.f : 0.f; if (big_ && beats_ % 8 == 0) clock_[4] = .01; }
    float f[6]; for (int k = 0; k < 6; ++k) f[k] = flash(a_[k], dt, up, stay, down); const double on = 1 - hush_, in = std::min(1.0, age_ / 2.0);
    v_[1] = to(v_[1], v_[5] > .5f && full_ > .3f ? 1 : 0, dt, m.gentle ? 1.0 : .10); v_[2] = to(v_[2], big_ ? 1 : 0, dt, big_ ? .15 : 1.4); v_[4] = to(v_[4], (mild_ ? .45f : 1.f) * v_[10], dt, m.gentle ? .5 : calmer(.04)); v_[6] = to(v_[6], 0, dt, .9); if (clock_[4] > 0) { clock_[4] += dt * 34; if (clock_[4] > 70) clock_[4] = 0; }
    const double slow = .5 + .5 * std::sin(t_ * .6), rest = (.16 + .20 * full_ + .12 * slow * (1 - full_)) * (1 - .9 * soft(.25, .85, build_)); double L[5]; for (int k = 0; k < 5; ++k) { const double open = soft(.4 * k, .4 * k + 1.2, age_ * .8); L[k] = std::max(rest, double(f[k]) * (.35 + .85 * full_)) * on * open; }
    clock_[0] += go_ * (.8 + 1.5 * full_ + v_[2]); clock_[1] += go_ * (.8 + full_); const double orb = (.60 + .30 * f[5] * full_ + .45 * build_ + .35 * v_[2]) * (1 - .85 * hush_) * in;
    set(s.fx[0], L[0], L[1], L[2], L[3]); set(s.fx[1], L[4], orb, v_[1], (.08 + .55 * full_ * f[5] * (beats_ % 8 >= 4 ? 1 : .35) + .35 * v_[2]) * on);
    set(s.fx[2], (.30 + .45 * full_ * f[5] + .25 * v_[2]) * on * in, (.35 + .55 * f[5] * full_) * on * in * (1 - .6 * build_), (.45 + .4 * full_) * on * soft(4, 8, age_), (.10 + .35 * full_ + .25 * v_[2]) * on * soft(2, 7, age_));
    set(s.fx[3], (.50 + .7 * full_) * on * in, v_[2] * on * (.65 + .5 * f[5]), (.45 + .7 * full_) * on * in, clock_[0]); set(s.fx[4], v_[6] * v_[6] * .5, clock_[4], clock_[4] > 0 ? 1.1 * std::exp(-clock_[4] / 34) * on : 0, v_[4]);
    // They swing: hardly when it is quiet, wide and crossing each other after the drop (what the stage lamps had); before the drop they come to rest, turned to the middle.
    v_[8] = to(v_[8], (.05 + .16 * full_ + .24 * v_[2]) * (1 - .9 * soft(.2, .7, build_)), dt, 1.2); v_[9] = to(v_[9], .34 * soft(.2, .9, build_) * (big_ ? 0 : 1), dt, .8); clock_[3] += glide_ * (.35 + .75 * full_ + .5 * v_[2]) * (m.gentle ? .5 : 1); set(s.fx[5], clock_[1], v_[8], std::fmod(clock_[3], 6.2831853 * 100), -v_[9]);
    constexpr bool own = true; const float cold[3] = {own ? R[0] : .05f, own ? R[1] : .13f, own ? R[2] : 1.1f}, warm[3] = {own ? O[0] : 1.f, own ? O[1] : .09f, own ? O[2] : .008f}; double sum = 0; for (double l : L) sum += l / 5;
    set(s.lamp[0], 960, 520, 620, 1.0); set(s.lamp[1], 960, 815, 260, .9); for (int c = 0; c < 3; ++c) { s.glow[0][c] = float(.055 * sum * (cold[c] + (warm[c] - cold[c]) * v_[1])); s.glow[1][c] = float(.075 * orb * warm[c]); s.haze[c] = float(.0025 * sum * cold[c]); } s.glow[0][3] = 1.6f; s.glow[1][3] = 1.3f;
    const double want = big_ ? -3.4 - 2.5 * soft(0, 28, clock_[2]) : 3.0 - 5.5 * soft(0, 45, age_); eye_ = age_ < .05 ? float(want) : to(eye_, want, dt, 1.5); push_ = to(push_, 0, dt, .16); if (struck_) push_ += kPush * .07f * m.hit;
    s.eye[2] = eye_ - push_; s.eye[0] = float(1.0 * std::sin(age_ * .10)); s.eye[1] = float(.3 * std::sin(age_ * .13)); s.bloom = .11f;
}

// Levity, 18:40 to 23:00; Wooli, 2:14 to 3:12: planets light up in turn round the name; they are drawn together, burst, and all is clouds; a bubble goes by in these; then they are planets again.
void DomeDirector::planets(const Moment& m)
{
    const double dt = m.dt; DomeShot& s = shot; const float* R = s.tone[0]; const float up = m.gentle ? .4f : .04f, stay = m.gentle ? .4f : .13f, down = m.gentle ? 1.7f : .42f;
    if (breaks(m, 32)) { big_ = 1; clock_[2] = 0; v_[6] = m.dropped ? 1.f : .4f; v_[8] = v_[8] > 0 ? -1.f : 1.f; }
    clock_[2] += dt; if (big_ && (clock_[2] > 24 || (clock_[2] > 9 && calm_ > 3))) big_ = 0;
    if (struck_) { const float w = .75f + .45f * m.hit; a_[beats_ % 3].hit(w); if (full_ > .65f && dice(2) > .5f) a_[(beats_ + 1) % 3].hit(w); a_[3].hit(w); if (beats_ % 2 == 0) a_[4].hit(w); }
    float f[5]; for (int k = 0; k < 5; ++k) f[k] = flash(a_[k], dt, up, stay, down); const double on = 1 - hush_, in = std::min(1.0, age_ / 2.0);
    v_[1] = to(v_[1], big_ ? 1 : 0, dt, big_ ? .22 : 2.2); v_[2] = to(v_[2], !big_ ? soft(.15, .9, build_) : 0, dt, big_ ? .5 : .9); v_[6] = to(v_[6], 0, dt, .8); v_[7] = to(v_[7], big_ && clock_[2] > 1.2 ? 1 : 0, dt, big_ ? 1.3 : 1.2);
    clock_[0] += go_ * (.7 + 1.1 * full_ + 1.2 * build_); clock_[1] += go_ * (1.0 + 1.6 * full_ + 7 * v_[6]); const double each = .35 + .75 * full_;
    set(s.fx[0], (.28 + .22 * full_ + .25 * v_[1] + .2 * build_) * on * in, 1.1 * f[0] * each * on, 1.1 * f[1] * each * on, 1.1 * f[2] * each * on);
    set(s.fx[1], v_[6] * 1.6, (.40 + .45 * full_) * on * in, (.10 + .8 * f[4] * full_) * on, clock_[0]); set(s.fx[2], (.45 + .6 * f[3] * each) * on * in, (.35 + .4 * full_) * on * in, v_[1], clock_[1]);
    set(s.fx[3], (.30 + .5 * full_) * on * in, v_[2], v_[7] * (.75 + .3 * f[3]) * on, 0); set(s.fx[4], v_[6] * v_[6] * .5, 0, 0, 0);
    const double go = clock_[2] * .16; set(s.fx[7], v_[8] * (4.6 - 1.15 * std::min(go, 4.0)) , -.35 + .5 * std::sin(go * 1.3), -13.5 + 2.2 * soft(1, 14, clock_[2]), 2.7 * v_[7]);
    constexpr bool own = true; const float cold[3] = {own ? R[0] : .05f, own ? R[1] : .10f, own ? R[2] : 1.0f}; const double neb = (.050 + .045 * full_ + .035 * f[4] * full_) * on * in; const double q = clock_[0] * .06;
    set(s.lamp[0], 960 + 330 * std::sin(q), 470 + 120 * std::cos(q * 1.3), 620, .75); set(s.lamp[1], 960 - 420 * std::cos(q * .8), 640 + 130 * std::sin(q), 560, .8); set(s.lamp[2], 960, 760, 1200, .55); for (int k = 0; k < 3; ++k) for (int c = 0; c < 3; ++c) s.glow[k][c] = float(neb * cold[c] * (k == 2 ? .7 : 1.) + (c == 1 ? 0 : .022 * v_[1] * (.5 + .7 * f[3]) * (c ? .55 : 1.0))); for (int k = 0; k < 3; ++k) s.glow[k][3] = 1.6f;
    const double want = big_ ? -.8 - 1.6 * soft(0, 24, clock_[2]) : 1.2 * std::sin(age_ * .07); eye_ = age_ < .05 ? float(want) : to(eye_, want, dt, 1.4); push_ = to(push_, 0, dt, .16); if (struck_) push_ += kPush * .08f * m.hit;
    s.eye[2] = eye_ - push_; s.eye[0] = float(.8 * std::sin(age_ * .11)); s.eye[1] = float(.4 * std::sin(age_ * .14)); s.bloom = .11f;
}
// Wooli's short film and Dab The Sky at 6:50: we go between rows of pillars of which only the edges are lit; every beat sends light through them from far to near, on one side, on the other or on
// both; blue with a green lamp and magenta with a violet one in turn; before the drop the light climbs up the edges; with it they tremble and the smoke is thrown about.
void DomeDirector::neon(const Moment& m)
{
    const double dt = m.dt; DomeShot& s = shot; const float *R = s.tone[0], *O = s.tone[1]; s.horizon = 700; const float up = m.gentle ? .4f : .035f, stay = m.gentle ? .4f : .12f, down = m.gentle ? 1.6f : .36f;
    if (m.dropped) { goOn(DomeShot::Giant, true, .25); return; } // the drop is his
    if (age_ > 10 && bar_ && build_ > .12f && !big_) { goOn(DomeShot::Giant, false, .7); return; } if (calm_ > 4 && age_ > 12) fadeTo(DomeShot::Giant);
    if (breaks(m, 32)) { big_ = 1; clock_[2] = 0; v_[6] = m.dropped ? 1.f : .4f; v_[5] = v_[5] > .5f ? 0.f : 1.f; }
    clock_[2] += dt; if (big_ && (clock_[2] > 26 || (clock_[2] > 9 && calm_ > 3))) big_ = 0;
    if (struck_) { const float w = .75f + .45f * m.hit; a_[0].hit(w); if (full_ > .25f || beats_ % 2 == 0) { clock_[4] = 0; v_[7] = w; const float d = dice(3); v_[10] = d < .45f || big_ ? 0.f : d < .72f ? .9f : -.9f; } if (beats_ % 4 == 0) a_[1].hit(w); if (beats_ % 16 == 0) v_[5] = v_[5] > .5f ? 0.f : 1.f; }
    const float beat = flash(a_[0], dt, up, stay, down), bar = flash(a_[1], dt, .05f, .3f, 1.0f); const double on = 1 - hush_, in = std::min(1.0, age_ / 2.0);
    clock_[4] += dt; v_[1] = to(v_[1], v_[5], dt, m.gentle ? 1.2 : .18); v_[2] = to(v_[2], big_ ? 1 : 0, dt, big_ ? .2 : 1.6); v_[3] = to(v_[3], .10 + .35 * full_ + .55 * v_[2] - .1 * build_, dt, .6); v_[4] = to(v_[4], (mild_ ? .45f : 1.f) * v_[10], dt, m.gentle ? .5 : calmer(.04)); v_[6] = to(v_[6], 0, dt, .8);
    clock_[1] += go_ * (.9 + 1.5 * full_ + 1.0 * v_[2]); clock_[3] += go_ * (1 + .8 * full_ + 1.5 * build_); clock_[0] += glide_ * (.7 + 1.6 * full_ + 1.4 * build_ + 1.0 * v_[2] + 7 * v_[6] * v_[6]) * (1 - .7 * hush_) * (m.gentle ? .6 : 1); if (clock_[0] >= 7.5) { const double n = std::floor(clock_[0] / 7.5); clock_[0] -= 7.5 * n; clock_[5] = std::fmod(clock_[5] + n, 42); }
    const double run = 48 - clock_[4] * (m.gentle ? 26 : 120); // from the end of the hall to us in under half a second
    set(s.fx[0], (.26 + .24 * full_ + .55 * beat * full_ + .10 * bar) * on * in, run, clock_[4] < 2 && run > -8 ? (mild_ ? .55 : 1) * v_[7] * (.30 + .85 * full_) * on : 0, .9 * v_[6] + .10 * v_[2] * beat);
    set(s.fx[1], (.50 + .55 * full_ + .30 * beat * full_) * on * in * (1 - .5 * build_), clock_[1], v_[3], v_[2] * .6); set(s.fx[2], (.45 + .35 * bar + .30 * v_[2] + .4 * build_) * (1 - .9 * hush_) * in, (.55 + .55 * beat * (.3 + .7 * full_)) * on * soft(1, 3, age_), (.45 + .6 * full_) * on * in, v_[1]);
    set(s.fx[3], (.35 + .5 * full_) * on * in, clock_[3], clock_[3], .25 + .5 * full_ + 1.2 * build_); set(s.fx[4], v_[6] * v_[6] * .6, v_[4], 0, 0); set(s.fx[6], clock_[0], 0, 0, clock_[5]);
    constexpr bool own = true; const double w = v_[1]; float line[3], lamp[3]; for (int c = 0; c < 3; ++c) { static const float l0[3] = {.05f, .20f, 1.15f}, l1[3] = {1.05f, .05f, .85f}, g0[3] = {.14f, 1.f, .16f}, g1[3] = {.30f, .12f, 1.15f}; line[c] = own ? float(R[c] * (1 - w) + O[c] * w) : float(l0[c] * (1 - w) + l1[c] * w); lamp[c] = own ? O[c] : float(g0[c] * (1 - w) + g1[c] * w); }
    set(s.lamp[0], 960, 230, 420, 1.2); set(s.lamp[1], 960, 640, 1000, .7); set(s.lamp[2], 960, 930, 420, .3); for (int c = 0; c < 3; ++c) { s.glow[0][c] = float(.045 * s.fx[2][0] * lamp[c]); s.glow[1][c] = float(.022 * (s.fx[0][0] + .5 * s.fx[0][2] * std::exp(-clock_[4] * 5)) * line[c]); s.glow[2][c] = float(.035 * s.fx[2][0] * lamp[c]); } s.glow[0][3] = s.glow[2][3] = 1.4f; s.glow[1][3] = 1.6f;
    push_ = to(push_, 0, dt, .16); if (struck_) push_ += kPush * .05f * m.hit; s.eye[2] = -push_; s.eye[0] = float(1.5 * std::sin(age_ * .13)); s.eye[1] = float(.4 * std::sin(age_ * .17)); s.bloom = .12f;
}

// Wooli's short film, 0:23 to 0:32: the church draws itself from its end; the beats run through its lines from the arch to us, on one side, the other, or both; before the drop it goes out bay by
// bay until only the arch burns; with it the lines are lightning, and after some bars they are a church again.
void DomeDirector::nave(const Moment& m)
{
    const double dt = m.dt; DomeShot& s = shot; const float *R = s.tone[0]; s.horizon = 690; const float up = m.gentle ? .4f : .035f, stay = m.gentle ? .4f : .12f, down = m.gentle ? 1.6f : .36f;
    if (breaks(m, 32)) { big_ = 1; clock_[2] = 0; v_[6] = m.dropped ? 1.f : .4f; }
    clock_[2] += dt; if (big_ && (clock_[2] > 24 || (clock_[2] > 9 && calm_ > 3))) big_ = 0;
    if (struck_) { const float w = .75f + .45f * m.hit; a_[0].hit(w); if (full_ > .25f || beats_ % 2 == 0) { clock_[4] = 0; v_[7] = w; const float d = dice(3); v_[10] = d < .45f || big_ ? 0.f : d < .72f ? .9f : -.9f; } if (beats_ % 2 == 0) a_[1].hit(w); if (beats_ % 4 == 0) a_[2].hit(w); }
    const float beat = flash(a_[0], dt, up, stay, down), two = flash(a_[1], dt, up, stay, down), bar = flash(a_[2], dt, .05f, .3f, 1.0f); const double on = 1 - hush_;
    clock_[4] += dt; clock_[1] += go_ * (1 + full_); clock_[3] += go_ * (1 + 1.6 * full_); v_[2] = to(v_[2], big_ ? 1 : 0, dt, .2); v_[4] = to(v_[4], (mild_ ? .45f : 1.f) * v_[10], dt, m.gentle ? .5 : calmer(.04)); v_[6] = to(v_[6], 0, dt, .8);
    const double wild = big_ ? (clock_[2] < 7 ? 1 : std::fmod(clock_[2], 6.4) < 2.4 ? .75 : 0) : 0; v_[3] = to(v_[3], wild, dt, wild > v_[3] ? .10 : 1.0); // undone; whole again; and once more
    const double run = 50 - clock_[4] * (m.gentle ? 26 : 125), gone = soft(.15, .9, build_) * (big_ ? 0 : 1), drawn = std::min(1.0, soft(.2, 5.5, age_)) * (1 - .85 * gone);
    set(s.fx[0], (.24 + .26 * full_ + (mild_ ? .20 : .50) * beat * full_ + .25 * v_[2]) * on, run, clock_[4] < 2 && run > -6 ? (mild_ ? .28 : 1) * v_[7] * (.30 + .90 * full_) * on : 0, v_[3]);
    set(s.fx[1], (.50 + .30 * full_ + .55 * two * (.3 + .7 * full_) + .8 * gone) * on, drawn, v_[4], (.10 + .16 * full_ + .55 * bar * full_) * on); set(s.fx[2], (.40 + .55 * two * full_) * on * soft(2, 4, age_), (.30 + .45 * full_) * on, clock_[1], v_[6] * v_[6] * .5);
    set(s.fx[3], clock_[3], (.35 + .6 * full_) * on, (.55 + .40 * two * full_ + .3 * gone) * on * soft(1, 3, age_), v_[2] * bar * .6);
    constexpr bool own = true; const float line[3] = {own ? R[0] : .045f, own ? R[1] : .10f, own ? R[2] : 1.2f}; const float* red = own ? s.tone[1] : s.tone[0]; const double wash = (.5 + .5 * bar) * full_ * on;
    set(s.lamp[0], 960, 770, 300, 1.0); set(s.lamp[1], 960, 600, 900, .8); set(s.lamp[2], 40, 640, 300, 1.7); set(s.lamp[3], 1880, 640, 300, 1.7); for (int c = 0; c < 3; ++c) { s.glow[0][c] = float(.085 * s.fx[1][0] * line[c]); s.glow[1][c] = float(.020 * (s.fx[0][0] + v_[3] * .6) * line[c]); s.glow[2][c] = float(.10 * wash * red[c] * (1 + v_[4] * .8)); s.glow[3][c] = float(.10 * wash * red[c] * (1 - v_[4] * .8)); } for (int k = 0; k < 4; ++k) s.glow[k][3] = k < 2 ? 1.5f : 1.3f;
    const double want = big_ ? -1.6 - 2.6 * soft(0, 24, clock_[2]) : 2.4 - 5.2 * soft(0, 45, age_); eye_ = age_ < .05 ? float(want) : to(eye_, want, dt, 1.5); push_ = to(push_, 0, dt, .16); if (struck_) push_ += kPush * .06f * m.hit;
    s.eye[2] = eye_ - push_; s.eye[0] = float(1.2 * std::sin(age_ * .10)); s.eye[1] = float(.4 * std::sin(age_ * .13)); s.bloom = .12f;
}

// Wooli, 0:50: a wall of fire behind the mark. It leaps with every beat; before the drop it sinks to embers; with it, it stands up over everything.
void DomeDirector::fire(const Moment& m)
{
    const double dt = m.dt; DomeShot& s = shot; const float *R = s.tone[0]; s.horizon = 600; const float up = m.gentle ? .4f : .05f, stay = m.gentle ? .4f : .10f, down = m.gentle ? 1.8f : .55f;
    if (breaks(m, 32)) { big_ = 1; clock_[2] = 0; v_[6] = m.dropped ? 1.f : .4f; }
    clock_[2] += dt; if (big_ && (clock_[2] > 26 || (clock_[2] > 9 && calm_ > 3))) big_ = 0;
    if (struck_) { const float w = .75f + .45f * m.hit; a_[0].hit(w); if (beats_ % 4 == 0) a_[1].hit(w); }
    const float beat = flash(a_[0], dt, up, stay, down, .15f), bar = flash(a_[1], dt, .08f, .3f, 1.3f); const double on = 1 - hush_, in = soft(0, 3.5, age_);
    v_[2] = to(v_[2], big_ ? 1 : 0, dt, big_ ? .12 : 2.0); v_[6] = to(v_[6], 0, dt, 1.3); const double low = big_ ? 0 : soft(.1, .8, build_);
    const double high = (.30 + .32 * full_ + .38 * beat * (.25 + .75 * full_) + .15 * bar * full_ + .45 * v_[2] + 1.0 * v_[6]) * (1 - .82 * low) * (1 - .9 * hush_) * in; v_[1] = to(v_[1], high, dt, high > v_[1] ? .07 : .30);
    clock_[0] += go_ * (1.6 + .9 * full_ + 1.4 * v_[2] + 2.5 * v_[6] + .6 * beat); clock_[1] += go_ * (1 + full_ + 2 * low);
    set(s.fx[0], v_[1], (.60 + .40 * full_ + .30 * beat * full_) * (.25 + .75 * std::min(1.0, v_[1] * 2.2)) * (1 - .92 * hush_) * in, clock_[0], v_[6] * v_[6] * .8); set(s.fx[1], (.35 + .5 * full_ + .7 * low + .5 * v_[2]) * (1 - .6 * hush_) * in, (.45 + .35 * full_ + .55 * low + .25 * beat) * (1 - .5 * hush_) * in, (.35 + .55 * full_) * std::min(1.0, v_[1] * 2.0) * on, 1 + .8 * full_ + .8 * v_[2]); set(s.fx[2], (.45 + .5 * v_[2] + .3 * beat) * std::min(1.0, v_[1] * 1.5), clock_[1], 0, 0);
    constexpr bool own = true; const float hot[3] = {own ? R[0] : 1.f, own ? R[1] : .15f, own ? R[2] : .012f}; const double heat = s.fx[0][1] * (.4 + .8 * v_[1]); set(s.lamp[0], 960, 640, 640, .75); set(s.lamp[1], 960, 420, 1200, .8); for (int c = 0; c < 3; ++c) { s.glow[0][c] = float(.060 * heat * hot[c]); s.glow[1][c] = float(.008 * heat * hot[c]); } s.glow[0][3] = 1.4f; s.glow[1][3] = 1.5f;
    const double want = big_ ? 1.6 - 2.4 * soft(0, 26, clock_[2]) : 2.0 - 3.4 * soft(0, 40, age_); eye_ = age_ < .05 ? float(want) : to(eye_, want, dt, 1.4); push_ = to(push_, 0, dt, .16); if (struck_) push_ += kPush * .06f * m.hit;
    s.eye[2] = eye_ - push_; s.eye[0] = float(.9 * std::sin(age_ * .10)); s.eye[1] = float(.25 * std::sin(age_ * .13)); s.bloom = .12f;
}

// Wooli's round door: first only its rim in the dark; the rings turn by a notch with every beat and light runs out over them; before the drop they turn faster and faster while the light draws
// in to the rim; with it a furnace stands open behind the disc and everything streams out.
void DomeDirector::portal(const Moment& m)
{
    const double dt = m.dt; DomeShot& s = shot; const float *R = s.tone[0], *O = s.tone[1]; s.horizon = 600; const float up = m.gentle ? .4f : .035f, stay = m.gentle ? .4f : .11f, down = m.gentle ? 1.6f : .34f;
    if (breaks(m, 32)) { big_ = 1; clock_[2] = 0; v_[6] = m.dropped ? 1.f : .4f; }
    clock_[2] += dt; if (big_ && (clock_[2] > 26 || (clock_[2] > 9 && calm_ > 3))) big_ = 0;
    if (struck_) { const float w = .75f + .45f * m.hit; a_[0].hit(w); clock_[4] = 0; v_[7] = w; if (beats_ % 4 == 0) a_[1].hit(w); if (beats_ % 16 == 0) v_[5] = dice(5) > .5f ? 1.f : 0.f; for (int k = 0; k < 7; ++k) if ((beats_ + k) % (k % 3 == 2 ? 2 : 1) == 0) aim_[k] += (k & 1 ? -1.f : 1.f) * 6.2831853f / 24 * (beats_ % 4 == 0 ? 2.f : 1.f); }
    const float beat = flash(a_[0], dt, up, stay, down), bar = flash(a_[1], dt, .05f, .3f, 1.1f); const double on = 1 - hush_, open = soft(.8, 5, age_); clock_[4] += dt;
    const double spin = .03 + .05 * full_ + 1.6 * build_ * build_ + .22 * v_[2] + 2.2 * v_[6]; for (int k = 0; k < 7; ++k) { aim_[k] += float((k & 1 ? -1 : 1) * dt * spin * (1 + .12 * k)); turn_[k] += (aim_[k] - turn_[k]) * float(1 - std::exp(-dt / (m.gentle ? .35 : .055))); }
    v_[1] = to(v_[1], v_[5] > .5f && full_ > .4f ? 1 : 0, dt, .25); v_[2] = to(v_[2], big_ ? 1 : 0, dt, big_ ? .15 : 1.6); v_[6] = to(v_[6], 0, dt, .8); v_[3] = to(v_[3], big_ ? std::max(1.05 * std::exp(-clock_[2] * .42), beats_ % 8 < 2 ? .85 * beat : 0.0) : 0, dt, big_ ? .07 : 1.2);
    double L[7]; const double step = m.gentle ? .20 : .042; for (int k = 0; k < 7; ++k) { const double a = clock_[4] - k * step, w = a < 0 ? 0 : a < up + stay ? std::min(1.0, a / up) : std::exp(-(a - up - stay) / (down * .5)), shut = build_ > .05 && !big_ ? soft(double(k) / 7 - .1, double(k) / 7 + .2, 1.25 - build_ * 1.3) : 1; const double raw = std::max(.10 + (mild_ ? .34 : .16) * full_ + .10 * bar + .15 * v_[2], v_[7] * w * (.30 + .85 * full_)) * on * open * shut; lit_[k] = std::max(float(raw), lit_[k] * float(std::exp(-dt / (hush_ > .3f ? .03 : m.gentle ? .7 : mild_ ? .26 : .11)))); L[k] = lit_[k]; }
    clock_[3] += go_ * (1 + full_); clock_[1] = std::fmod(clock_[1] + glide_ * (.035 + .075 * full_ + .05 * v_[2] + .55 * v_[6]) * (m.gentle ? .6 : 1) * (1 - .7 * build_ * (big_ ? 0 : 1)), 4000.0);
    set(s.fx[0], L[0], L[1], L[2], L[3]); set(s.fx[1], L[4], L[5], beat * full_, v_[1] * .75 + .35 * v_[3]); set(s.fx[2], (.20 + .45 * bar * full_ + .30 * full_) * on * open, (.70 + .35 * beat * full_ + .7 * build_ + .4 * v_[2]) * (1 - .85 * hush_) * std::min(1.0, age_ / 1.2), v_[3], .35 + .4 * build_);
    s.fx[1][2] = float(L[6]); set(s.fx[3], (.25 + .65 * full_ + .35 * beat * full_ + .3 * v_[2]) * on * open * (1 - .75 * build_ * (big_ ? 0 : 1)), (.25 + .45 * full_) * on * open, (.60 + .35 * beat * full_) * on * open * (1 - .8 * std::min(1.f, v_[3] * 1.2f)), clock_[3]); set(s.fx[4], v_[6] * v_[6] * .5, clock_[1], .10 * full_ + .55 * v_[6], 0);
    set(s.fx[5], std::fmod(turn_[0], 6.2831853f), std::fmod(turn_[1], 6.2831853f), std::fmod(turn_[2], 6.2831853f), std::fmod(turn_[3], 6.2831853f)); set(s.fx[7], std::fmod(turn_[4], 6.2831853f), std::fmod(turn_[5], 6.2831853f), std::fmod(turn_[6], 6.2831853f), 0);
    constexpr bool own = true; const float cold[3] = {own ? R[0] : .07f, own ? R[1] : .12f, own ? R[2] : 1.12f}, warm[3] = {own ? O[0] : 1.1f, own ? O[1] : .38f, own ? O[2] : .07f}; double sum = 0; for (double l : L) sum += l / 7;
    set(s.lamp[0], 960, 610, 300, 1.0); set(s.lamp[1], 960, 600, 1050, .75); for (int c = 0; c < 3; ++c) { s.glow[0][c] = float(.050 * s.fx[2][1] * (.5 + .5 * warm[c]) + .11 * v_[3] * warm[c]); s.glow[1][c] = float((.040 * s.fx[3][0] + .055 * sum) * cold[c] + .030 * v_[3] * warm[c]); } s.glow[0][3] = 1.3f; s.glow[1][3] = 1.6f;
    const double want = big_ ? -2.5 - 4.5 * soft(0, 26, clock_[2]) : 3.5 - 6.5 * soft(0, 45, age_); eye_ = age_ < .05 ? 6.f : to(eye_, want, dt, 1.6); push_ = to(push_, 0, dt, .16); if (struck_) push_ += kPush * .08f * m.hit;
    s.eye[2] = eye_ - push_; s.eye[0] = float(1.0 * std::sin(age_ * .11)); s.eye[1] = float(.4 * std::sin(age_ * .14)); s.bloom = .11f;
}

// The same places were shown in red to one artist's music and in violet, blue or green to another's: here they always take the cover's own colours, whatever it is (red or none was left as the recordings
// were, and many covers so looked alike). A grey cover gives silver, a pale one pale light; even the white light has a breath of the cover in it.
void DomeDirector::colours(const float (*palette)[3], float colourful)
{
    const DomeShot plain; memcpy(tones_, plain.tone, sizeof tones_);
    float h[3] = {}, s[3] = {}, l[3] = {}; for (int k = 0; k < 3; ++k) { const float *c = palette[k], hi = std::max({c[0], c[1], c[2]}), lo = std::min({c[0], c[1], c[2]}), d = hi - lo; l[k] = hi; s[k] = hi > 1e-4f ? d / hi : 0; if (d > 1e-5f) h[k] = hi == c[0] ? std::fmod((c[1] - c[2]) / d + 6, 6.f) : hi == c[1] ? (c[2] - c[0]) / d + 2 : (c[0] - c[1]) / d + 4; }
    auto apart = [](float a, float b) { const float d = std::fmod(std::abs(a - b), 6.f); return std::min(d, 6 - d); };
    int k = 0; for (int m = 1; m < 3; ++m) if (s[k] < .30f && s[m] > s[k] + .12f) k = m; // the first is the one most of it has; a grey one gives way to a colour
    // A pure red, green or yellow looks like a traffic light: a little to the side of it, and never quite pure, they look like light.
    auto kind = [](float x) { x = std::fmod(x + 6, 6.f); auto near = [&](float c, float w) { const float d = std::remainder(x - c, 6.f) / w; return std::exp(-d * d); }; return x + .16f * near(0, .35f) - .22f * near(1, .35f) + .42f * near(2, .5f) - .10f * near(4, .3f); };
    for (float& x : h) x = std::fmod(kind(x) + 6, 6.f);
    const float at = h[k], full = std::min(std::clamp((s[k] - .08f) / .42f, 0.f, 1.f), colourful); int other = -1; for (int m = 0; m < 3; ++m) if (m != k && s[m] > .25f && apart(h[m], at) > .45f && (other < 0 || s[m] * l[m] > s[other] * l[other])) other = m;
    auto hue = [](float x, float pale, float* o) { x = std::fmod(x + 6, 6.f); const float r = std::clamp(std::abs(x - 3) - 1, 0.f, 1.f), g = std::clamp(2 - std::abs(x - 2), 0.f, 1.f), b = std::clamp(2 - std::abs(x - 4), 0.f, 1.f); const float v[3] = {r * r, g * g, b * b}; for (int i = 0; i < 3; ++i) o[i] = v[i] + (1 - v[i]) * pale; };
    // second: the cover's own second colour, else the neighbour that is lighter, as orange is beside red; hot: lighter still
    const float step = at < .5f || at > 5.72f ? .50f : at < 1.6f ? -.42f : at < 3.f ? .6f : at > 4.4f ? .75f : -.75f, two = other >= 0 ? h[other] : at + step, grey = .86f * (1 - full) * (1 - full);
    hue(at, .022f + grey, tones_[0]); hue(two, .03f + grey, tones_[1]); hue(other >= 0 ? two : at + step * 1.5f, .42f + .4f * grey, tones_[2]);
    for (int t = 0; t < 3; ++t) if (tones_[t][2] > .9f && tones_[t][0] < .35f && tones_[t][1] < .30f) { tones_[t][0] += .02f; tones_[t][1] += .06f; } // blue alone is too dark to see
    float tint[3]; hue(at, .45f, tint); for (int c = 0; c < 3; ++c) tones_[3][c] = plain.tone[3][c] * (1 - .46f * full) + tint[c] * .46f * full;
}
