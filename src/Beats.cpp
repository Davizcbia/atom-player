#include "Beats.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr double kHops = Bands::kHops; // a second
float unit(float v) { return std::clamp(v, 0.f, 1.f); }

}

Beats::Beats(int rate) : bands_(rate), drums_(kPast, 0.f) { reset(); }

void Beats::reset()
{
    bands_.clear();
    net_.reset();
    for (auto& f : seen_) f = {};
    kick_ = {}; snare_ = {}; hat_ = {};
    std::fill(drums_.begin(), drums_.end(), 0.f);
    now_ = 0; period_ = next_ = 0; sure_ = 0; clearK_ = clearS_ = clearH_ = 1; untilFit_ = 100; away_ = 0; ledFor_ = 0; barKnown_ = false;
    usualK_ = usualS_ = heardK_ = heardS_ = {};
    beats_ = learnt_ = 0; fired_ = -1; lastHit_ = -1000; lastDrum_ = -100000;
    out_ = {};
}

Beats::Out Beats::take()
{
    const Out o = out_;
    out_.hit = out_.kick = out_.snare = out_.hat = out_.beat = 0;
    out_.onBeat = false;
    return o;
}

void Beats::feed(const float* mono, int frames)
{
    for (int i = 0; i < frames; ++i) if (bands_.push(mono[i])) hop();
}

// One kind of drum: at the top of its likelihood. power: how strong the sound is, against the last ones of its kind.
float Beats::find(Finder& f, float likely, float need, float power, bool sounds)
{
    ++f.since;
    float strong = 0;
    if (sounds && f.since >= 12 && f.last > need && likely <= f.last) {
        strong = unit(0.25f + 0.6f * f.power / std::max(0.02f, f.typical));
        f.since = 0;
        f.typical += (f.power - f.typical) * (f.typical <= 0 ? 1.f : 0.15f);
    }
    f.last = likely;
    f.power = power;
    return strong;
}

// Where in the grid a moment lies, in quarters of a beat, and how far from that quarter (in hops).
long long Beats::slotOf(double at, double& off) const
{
    const double pos = 4 * (double(beats_) + (at - next_) / period_), near = std::round(pos); // next_ is the beat called beats_
    off = (pos - near) * period_ / 4;
    return (long long)near;
}

// One two-hundredth of a second.
void Beats::hop()
{
    auto place = [](long long slot) { return size_t(((slot % kSlots) + kSlots) % kSlots); };
    seen_[size_t(now_ % kSeen)] = bands_.frame;
    auto back = [&](int ago) -> const Bands::Frame& { return seen_[size_t((now_ - ago + kSeen * 2) % kSeen)]; };
    // What began kWait hops ago, now that it is known how it went on; and what begins right now, less sure.
    const auto heard = net_.hear(bands_.frame.data());
    const float* const sure = heard.data(), * const fast = sure + 3;

    const bool sounds = bands_.loud > bands_.loudPeak * 0.015f && bands_.loudPeak > 2e-7f;
    const double then = double(now_ - kWait), t = double(now_) / kHops;
    // How clear the drums of this song are decides how clear one has to be: in a dense loud mix the best ones are certain,
    // in a soft song they are always a little doubtful.
    clearK_ = std::max(sure[0], clearK_ * 0.99965f); // halves in 10 s
    clearS_ = std::max(sure[1], clearS_ * 0.99965f);
    const float known = pure ? 1.f : unit(sure_ * 3); // without a steady beat to go by one has to be clearer: a singer alone has strokes too
    (void)known;
    // How clear one has to be follows how clear the drums of this song are: nearly certain in music full of them, less where they are played lightly.
    auto need = [](float c) { return c > 0.72f ? std::min(0.90f * c, 0.76f) : std::max(0.22f, 0.648f - 1.35f * (0.72f - c)); };
    float needK = need(clearK_), needS = need(clearS_);
    if (!pure && period_ > 0 && sure_ > 0.3f) { // where the pattern has a drum, a fainter one will do; where it never had one, it has to be clearer
        double off;
        const size_t slot = place(slotOf(then, off));
        const float on = float(std::exp(-off * off / 18));
        needK += sure_ * (0.08f - 0.45f * on * usualK_[slot]);
        needS += sure_ * (0.08f - 0.45f * on * usualS_[slot]);
        // Where every beat has its kick, a "snare" between the beats is mostly an open hat or a note of the bass.
        if (out_.four > 0.6f && slot % 4 != 0) needS = std::max(needS, 0.9f);
    }
    const Bands::Frame& is = back(kWait - 3);
    const Bands::Frame& was = back(kWait + 4);
    auto more = [&](int b) { return std::max(0.f, is[size_t(b)] - was[size_t(b)]); };
    const float k = find(kick_, sure[0], needK, more(0) + more(1) + 0.5f * (more(2) + more(3)) + 0.2f * is[1], sounds);
    const float s = find(snare_, sure[1], needS, more(7) + more(10) + more(12) + 0.2f * is[7], sounds);
    clearH_ = std::max(sure[2], clearH_ * 0.99965f);
    if (const float h = find(hat_, sure[2], 0.60f, more(14) + more(15) + more(16), sounds); h > 0) { out_.hat = std::max(out_.hat, h); if (hats) hats->push_back({t, h}); }
    float strong = std::max(k, s);
    if (k > 0) { out_.kick = std::max(out_.kick, k); if (kicks) kicks->push_back({t, k}); }
    if (s > 0) { out_.snare = std::max(out_.snare, s); if (snares) snares->push_back({t, s}); }
    float any = 0;
    for (int b = 0; b < Bands::kCount; ++b) any += more(b) * (11.f / Bands::kCount);
    drums_[size_t(now_ % kPast)] = std::max(0.f, sure[0] - 0.15f) + std::max(0.f, sure[1] - 0.15f) + 0.02f * any;
    if (ledFor_ > 0) --ledFor_; else if (--untilFit_ <= 0) { fit(); untilFit_ = 60; barKnown_ = false; }

    float fire = 0;
    if (strong > 0) {
        lastDrum_ = now_;
        if (period_ > 0) { // the grid leans towards every drum that falls near it, and remembers where in the bar it was
            double off = then - 1 - next_;
            off -= period_ * std::round(off / period_);
            if (std::abs(off) < 7) next_ += off * 0.08;
            const size_t i = place(slotOf(then - 1, off));
            if (std::abs(off) < 6) {
                if (k > 0) heardK_[i] = 1;
                if (s > 0) heardS_[i] = 1;
            }
        }
        if (then - double(lastHit_) > 11) fire = strong;
    }
    const float now = std::max(fast[0], fast[1]);
    if (sounds && now > 0.90f && now_ - lastHit_ > 18) fire = std::max(fire, 0.7f); // beyond doubt
    if (period_ > 0) {
        double off;
        // a quarter of a beat is over, and what was in it is known: learn
        const long long over = (long long)std::floor(4 * (double(beats_) + (double(now_ - kWait - 8) - next_) / period_));
        if (learnt_ > over || over - learnt_ > 8) learnt_ = over;
        while (learnt_ < over) {
            const size_t i = place(++learnt_);
            if (sounds) { usualK_[i] += (heardK_[i] - usualK_[i]) * 0.3f; usualS_[i] += (heardS_[i] - usualS_[i]) * 0.3f; }
            heardK_[i] = heardS_[i] = 0;
        }
        const long long slot = slotOf(double(now_), off);
        const size_t i = place(slot), j = place(slot + kSlots / 2); // a bar, or every other bar
        const float usual = std::max({usualK_[i], usualS_[i], 0.5f * (usualK_[i] + usualK_[j]), 0.5f * (usualS_[i] + usualS_[j])});
        const bool going = sure_ > 0.45f && sounds && double(now_ - lastDrum_) < period_ * 2.2 + kWait && bands_.quick > 0.4f * bands_.loud;
        if (!pure && going && usual > 0.5f && slot != fired_ && now_ - lastHit_ > 14) {
            const bool begins = now > 0.35f && off > -4 && off < 7;
            const bool due = slot % 4 == 0 && off >= 4 && off < 7; // on a beat the picture answers even if the mix hides the drum
            if (begins || due) { fire = std::max(fire, 0.35f + 0.6f * usual); fired_ = slot; }
        }
        if (double(now_) >= next_) {
            out_.beat = std::max(out_.beat, 0.05f + 0.95f * std::max(usualK_[i], usualS_[i]));
            if (grid) grid->push_back({t, usual});
            next_ += period_;
            ++beats_;
        }
        float least = 1;
        for (size_t b = 0; b < kSlots; b += 4) least = std::min(least, 0.5f * (usualK_[b] + usualK_[(b + 4) % kSlots])); // one fill does not count
        out_.four = least;
        out_.bar = barKnown_ && !pure ? int(((beats_ - 1) % 4 + 4) % 4) : -1; // beats_ is the next one
        out_.phase = float(std::clamp(1 - (next_ - double(now_)) / period_, 0.0, 1.0));
        out_.bpm = float(60 * kHops / period_);
    }
    out_.sure = pure ? 0.f : sure_; // nobody is to go by a beat that is only reckoned
    if (fire > 0) {
        lastHit_ = now_;
        out_.hit = std::max(out_.hit, fire);
        if (period_ > 0) { // what was found late began kWait ago
            double near = 1e9;
            for (double at : {double(now_) - 2, then}) { const double off = (at - next_) / period_; near = std::min(near, std::abs(off - std::round(off)) * period_); }
            out_.onBeat |= near < 9;
        }
        if (hits) hits->push_back({t, fire});
    }
    ++now_;
}

void Beats::lead(double period, double at, int bar, float sure)
{
    sure_ += (sure - sure_) * 0.5f;
    if (sure < 0.25f || period < 20) { if (sure_ < 0.2f) ledFor_ = 0; return; }
    const bool near = period_ > 0 && std::abs(period / period_ - 1) < 0.03;
    if (!near) { usualK_ = usualS_ = heardK_ = heardS_ = {}; next_ = at; beats_ = 0; period_ = period; }
    else {
        period_ += (period - period_) * 0.6;
        double off = at - next_; off -= period_ * std::round(off / period_);
        next_ += std::abs(off) < 0.12 * period_ ? off * 0.6 : off;
    }
    while (next_ <= double(now_)) { next_ += period_; ++beats_; }
    while (next_ > double(now_) + period_) { next_ -= period_; --beats_; }
    if (bar >= 0) { // the beats are numbered so that every fourth is the first of its bar
        const long long number = beats_ + (long long)std::llround((at - next_) / period_); // what the one at `at` is called now
        const int off = int((((bar - number) % 4) + 4) % 4);
        if (off) { beats_ += off; learnt_ += off * 4; fired_ += off * 4; std::rotate(usualK_.begin(), usualK_.end() - off * 4, usualK_.end()); std::rotate(usualS_.begin(), usualS_.end() - off * 4, usualS_.end()); heardK_ = heardS_ = {}; }
        barKnown_ = true;
    }
    ledFor_ = 1800; // nine seconds
}

// How fast, and where: the comb of beats that the strokes of the last seconds fit best.
void Beats::fit()
{
    const int have = int(std::min<long long>(now_, kPast - 2));
    if (have < 500) return;
    static thread_local std::vector<float> x; // the newest first
    static thread_local std::vector<double> sums;
    x.assign(size_t(have), 0.f);
    double mean = 0;
    for (int i = 0; i < have; ++i) { x[size_t(i)] = drums_[size_t((now_ - i) % kPast)]; mean += x[size_t(i)]; }
    if (mean / have < 1e-5) { sure_ *= 0.8f; return; }
    for (int i = have - 1; i > 1; --i) x[size_t(i)] = std::min(1.f, 0.25f * x[size_t(i)] + 0.5f * x[size_t(i - 1)] + 0.25f * x[size_t(i - 2)]); // a little wider than one hop
    mean = 0;
    for (float v : x) mean += v;
    mean /= have;
    double power = 0;
    for (float& v : x) { v -= float(mean); power += double(v) * v; }
    auto same = [&](double lag) { // how well the strokes fall on themselves, this much later
        const int a = int(lag), n = have - a - 2;
        const float f = float(lag - a);
        if (n < have / 5) return 0.0;
        double s = 0;
        for (int i = 0; i < n; ++i) s += x[size_t(i)] * ((1 - f) * x[size_t(i + a)] + f * x[size_t(i + a + 1)]);
        return s / n * have / std::max(1e-12, power);
    };
    auto score = [&](double p) {
        const double s = 0.9 * same(p) + same(2 * p) + 0.5 * same(3 * p) + same(4 * p) + 0.5 * same(8 * p), o = std::log2(p / (kHops * 0.43));
        return s * std::exp(-0.5 * o * o / 0.16);
    };
    double best = -1, pick = kHops * 0.43, held = -1;
    for (double p = kHops * 60 / 188; p < kHops * 60 / 84; p *= 1.006) if (const double s = score(p); s > best) { best = s; pick = p; }
    for (double w = 0.004; w > 0.0004; w /= 2) for (double p : {pick * (1 - w), pick * (1 + w)}) if (const double s = score(p); s > best) { best = s; pick = p; }
    if (period_ > 0) for (double p : {period_, period_ * 0.998, period_ * 1.002}) held = std::max(held, score(p));
    bool near = period_ > 0 && std::abs(pick / period_ - 1) < 0.03;
    if (period_ > 0 && !near && held > best * 0.8) { pick = period_; best = held; near = true; } // no jumping to and fro
    // where: each place of the beat, the newest counting most
    const int places = int(pick);
    sums.assign(size_t(places), 0);
    for (int q = 0; q < places; ++q) {
        double s = 0, w = 0;
        for (double a = q; a < have - 2; a += pick) {
            const double g = std::exp(-a / 700);
            const int i = int(a);
            const float f = float(a - i);
            s += g * ((1 - f) * x[size_t(i)] + f * x[size_t(i + 1)]);
            w += g;
        }
        sums[size_t(q)] = s / w;
    }
    int top = 0;
    double high = -1e9;
    const double usual = std::sqrt(power / have);
    for (int q = 0; q < places; ++q) {
        double s = sums[size_t(q)];
        if (near) { double off = double(now_ - q - kWait) + 1 - next_; off -= period_ * std::round(off / period_); s += sure_ * 0.35 * std::exp(-off * off / 72) * usual; }
        if (s > high) { high = s; top = q; }
    }
    const double beat = double(now_ - top - kWait) + 1; // the widening above moved everything by one
    if (!near) {
        period_ = pick;
        next_ = beat;
        sure_ *= 0.4f;
        usualK_ = usualS_ = heardK_ = heardS_ = {};
    } else {
        period_ += (pick - period_) * 0.5;
        double off = beat - next_;
        off -= period_ * std::round(off / period_);
        if (std::abs(off) < 12) { next_ += off * 0.4; away_ = 0; }
        else if (++away_ > 2) { next_ += off; away_ = 0; } // it stays elsewhere: the grid was wrong
    }
    while (next_ <= double(now_)) { next_ += period_; ++beats_; }
    while (next_ > double(now_) + period_) { next_ -= period_; --beats_; }
    sure_ += (unit(float((best - 0.45) / 1.1)) - sure_) * 0.35f;
}
