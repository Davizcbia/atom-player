// Made-up songs of many kinds, every stroke of which is known, against what is heard in them. Nothing sounds; nothing is written.
// beattest            all songs, the old way and the new
// beattest <song> -v  the misses of one
#include "../src/Beats.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <random>
#include <string>
constexpr int R = 48000;
constexpr double T = 6.283185307179586;
using Wave = std::vector<float>;
using Marks = std::vector<Beats::Mark>;
static std::mt19937 dice(7);
static float rnd() { return std::uniform_real_distribution<float>(-1, 1)(dice); }
struct Truth { std::vector<double> kick, snare, beat; };
static std::vector<double> gHats; // where a hat was put

static void kick(Wave& w, double at, float v, double from = 190, double to = 48, double hold = 0.16, float click = 0.35f)
{
    double ph = 0; float lp = 0;
    for (int i = 0, o = int(at * R); i < int(0.45 * R) && o + i < int(w.size()); ++i) {
        const double t = double(i) / R;
        ph += T * (to + (from - to) * std::exp(-t / 0.022)) / R;
        lp += (rnd() - lp) * 0.5f;
        w[size_t(o + i)] += v * float(std::sin(ph) * std::min(1.0, t / 0.001) * std::exp(-std::pow(t / hold, 1.6)) + click * lp * std::exp(-t / 0.004));
    }
}
static void snare(Wave& w, double at, float v, double tone = 190, double len = 0.12, float noise = 0.6f)
{
    double ph = 0; float hp = 0, was = 0;
    for (int i = 0, o = int(at * R); i < int(len * 5 * R) && o + i < int(w.size()); ++i) {
        const double t = double(i) / R;
        ph += T * tone * (1 + 0.5 * std::exp(-t / 0.01)) / R;
        const float n = rnd(); hp = 0.75f * (hp + n - was); was = n;
        w[size_t(o + i)] += v * float((0.6 * std::sin(ph) * std::exp(-t / 0.06) + noise * hp * std::exp(-t / len)) * std::min(1.0, t / 0.001));
    }
}
static void hat(Wave& w, double at, float v, double len = 0.03)
{
    gHats.push_back(at);
    float h1 = 0, w1 = 0, h2 = 0, w2 = 0;
    for (int i = 0, o = int(at * R); i < int(len * 5 * R) && o + i < int(w.size()); ++i) {
        const float n = rnd(); h1 = 0.45f * (h1 + n - w1); w1 = n; h2 = 0.45f * (h2 + h1 - w2); w2 = h1;
        w[size_t(o + i)] += v * h2 * float(std::exp(-double(i) / R / len));
    }
}
// a note of so many partials, starting slowly or quickly, dying away or opened and closed by a wobble
static void note(Wave& w, double at, double len, double hz, float v, int partials, double attack = 0.005, double drop = 1e9, double wob = 0)
{
    const int o = int(at * R), n = int(len * R);
    for (int k = 1; k <= partials && hz * k < 16000; ++k) {
        double ph = k * k * 0.7;
        for (int i = 0; i < n && o + i < int(w.size()); ++i) {
            const double t = double(i) / R, open = wob > 0 ? 0.5 - 0.5 * std::cos(T * wob * t) : 1;
            ph += T * hz * k / R;
            w[size_t(o + i)] += v * float(std::sin(ph) / k * (k == 1 || wob <= 0 ? 1 : std::exp(-(k - 1) * (1 - open) * 0.6)) * std::min(1.0, t / attack) * std::min(1.0, (len - t) / 0.01) * (drop < 1e8 ? std::exp(-t / drop) : 1));
        }
    }
}
static void voice(Wave& w, double at, double len, double hz, float v)
{
    for (int k = 1; k < 20; ++k) {
        const double form = (1 + 2 * std::exp(-std::pow((hz * k - 700) / 250, 2)) + 1.5 * std::exp(-std::pow((hz * k - 2600) / 500, 2))) / k;
        double ph = 0;
        for (int i = 0, o = int(at * R), n = int(len * R); i < n && o + i < int(w.size()); ++i) {
            const double t = double(i) / R;
            ph += T * hz * k * (1 + 0.012 * std::sin(T * 5.5 * t)) / R;
            w[size_t(o + i)] += v * float(std::sin(ph) * form * std::min(1.0, t / 0.03) * std::min(1.0, (len - t) / 0.05));
        }
    }
    float h = 0, was = 0; // an s before it
    for (int i = 0, o = int((at - 0.09) * R), n = int(0.08 * R); i < n && o >= 0 && o + i < int(w.size()); ++i) { const float x = rnd(); h = 0.4f * (h + x - was); was = x; w[size_t(o + i)] += v * 0.8f * h * float(std::sin(T / 2 * i / n)); }
}
static void duck(Wave& w, const std::vector<double>& strokes, double back, float depth)
{
    for (double k : strokes) for (int i = 0, o = int(k * R), n = int(back * R); i < n && o + i < int(w.size()); ++i) w[size_t(o + i)] *= 1 - depth * (1 - float(i) / float(n));
}
static void press(Wave& w, float drive) // as loud records are
{
    float env = 0;
    for (float& x : w) { const float a = std::abs(x * drive); env += (a - env) * (a > env ? 0.02f : 0.0002f); x = std::tanh(x * drive / std::max(1.f, env * 1.2f)) * 0.9f; }
}
static void add(Wave& w, const Wave& o) { for (size_t i = 0; i < w.size(); ++i) w[i] += o[i]; }
static const double kRoot[4] = {43.65, 51.91, 38.89, 58.27};
static void pads(Wave& w, double beat, double len, float v, int partials) { for (int b = 0; b * beat * 4 < len; ++b) for (double m : {4.0, 4.76, 5.99, 8.0}) note(w, b * beat * 4, beat * 4, kRoot[b % 4] * m, v, partials, 0.02); }

struct Song { std::string name; double bpm; std::function<void(Wave&, Truth&, double)> make; };
static std::vector<Song> songs(double len)
{
    auto beats = [len](Truth& t, double b) { for (double x = 0; x < len; x += b) t.beat.push_back(x); };
    std::vector<Song> all;
    all.push_back({"house", 126, [=](Wave& w, Truth& t, double b) {
        beats(t, b); Wave o(w.size()), d(w.size());
        for (int i = 0; i * b < len; ++i) {
            kick(d, i * b, 0.9f); t.kick.push_back(i * b);
            if (i % 2) { snare(d, i * b, 0.4f, 240, 0.09); t.snare.push_back(i * b); }
            hat(d, (i + 0.5) * b, 0.35f, 0.05); note(o, (i + 0.5) * b, b * 0.45, kRoot[i / 4 % 4], 0.5f, 6);
        }
        pads(o, b, len, 0.05f, 14); duck(o, t.kick, b * 0.7, 0.85f); add(w, o); add(w, d); press(w, 1.6f); }});
    all.push_back({"future bass", 150, [=](Wave& w, Truth& t, double b) {
        beats(t, b); Wave o(w.size()), d(w.size());
        for (int i = 0; i * b * 4 < len; ++i) {
            const double s = i * b * 4;
            for (double k : {0.0, 1.5, 2.75}) { kick(d, s + k * b, 0.9f); t.kick.push_back(s + k * b); }
            snare(d, s + 2 * b, 0.8f, 200, 0.16); t.snare.push_back(s + 2 * b);
            for (int h = 0; h < 8; ++h) hat(d, s + h * b / 2, 0.2f);
            for (double m : {1.0, 4.0, 5.0, 6.0, 7.5}) note(o, s, b * 4, kRoot[i % 4] * m, m == 1 ? 0.45f : 0.16f, m == 1 ? 3 : 30, 0.01, 1e9, 1 / b);
            voice(o, s + b, b * 1.5, 440, 0.06f);
        }
        duck(o, t.kick, b * 0.6, 0.9f); add(w, o); add(w, d); press(w, 2.2f); }});
    all.push_back({"dubstep", 140, [=](Wave& w, Truth& t, double b) {
        beats(t, b); Wave o(w.size()), d(w.size());
        static const double rates[4] = {2, 3, 4, 6};
        for (int i = 0; i * b * 4 < len; ++i) {
            const double s = i * b * 4;
            for (double k : {0.0, 3.5}) if (k == 0 || i % 2) { kick(d, s + k * b, 0.9f, 220, 52, 0.12); t.kick.push_back(s + k * b); }
            snare(d, s + 2 * b, 0.95f, 190, 0.14); t.snare.push_back(s + 2 * b);
            for (int n = 0; n < 4; ++n) { note(o, s + n * b, b, kRoot[i % 4], 0.5f, 2, 0.004); note(o, s + n * b, b, kRoot[i % 4] * 2, 0.5f, 40, 0.004, 1e9, rates[(n + i) % 4] / b); }
            for (int h = 0; h < 8; ++h) hat(d, s + h * b / 2, 0.15f);
        }
        duck(o, t.kick, 0.12, 0.9f); duck(o, t.snare, 0.14, 0.8f); add(w, o); add(w, d); press(w, 3); }});
    all.push_back({"drum and bass", 174, [=](Wave& w, Truth& t, double b) {
        beats(t, b); Wave o(w.size()), d(w.size());
        for (int i = 0; i * b * 4 < len; ++i) {
            const double s = i * b * 4;
            for (double k : {0.0, 2.5}) { kick(d, s + k * b, 0.9f, 200, 55, 0.09); t.kick.push_back(s + k * b); }
            for (double k : {1.0, 3.0}) { snare(d, s + k * b, 0.85f, 210, 0.09); t.snare.push_back(s + k * b); }
            for (int h = 0; h < 8; ++h) hat(d, s + h * b / 2, h % 2 ? 0.3f : 0.2f, 0.04);
            note(o, s, b * 2.5, kRoot[i % 4], 0.55f, 30, 0.004, 1e9, 1.5 / b); note(o, s + b * 2.5, b * 1.5, kRoot[i % 4] * 1.19, 0.55f, 30, 0.004, 1e9, 3 / b);
        }
        duck(o, t.kick, 0.09, 0.8f); add(w, o); add(w, d); press(w, 2.4f); }});
    all.push_back({"trap 808", 142, [=](Wave& w, Truth& t, double b) {
        beats(t, b);
        for (int i = 0; i * b * 4 < len; ++i) {
            const double s = i * b * 4;
            for (double k : {0.0, 1.75, 2.5}) { kick(w, s + k * b, 0.8f, 160, 50, 0.1, 0.4f); note(w, s + k * b, b * 1.4, kRoot[i % 4], 0.55f, 4, 0.003, 0.5); t.kick.push_back(s + k * b); }
            snare(w, s + 2 * b, 0.6f, 230, 0.08, 0.8f); t.snare.push_back(s + 2 * b);
            for (int h = 0; h < 16; ++h) hat(w, s + h * b / 4, 0.22f, 0.02);
            for (int h = 0; h < 6; ++h) hat(w, s + 3 * b + h * b / 6, 0.2f, 0.015);
            voice(w, s + 0.5 * b, b, 220, 0.09f); voice(w, s + 2.5 * b, b, 262, 0.09f);
        }
        pads(w, b, len, 0.03f, 6); press(w, 1.8f); }});
    all.push_back({"rock band", 118, [=](Wave& w, Truth& t, double b) { // people: never quite even
        std::vector<double> at;
        for (double x = 0; x < len; x += b * (1 + 0.012 * rnd())) { at.push_back(x); t.beat.push_back(x); }
        for (size_t i = 0; i + 1 < at.size(); ++i) {
            const double s = at[i], d = at[i + 1] - s, r = kRoot[i / 4 % 4];
            if (i % 2 == 0) {
                kick(w, s, 0.6f + 0.1f * rnd(), 130, 62, 0.08, 0.5f); t.kick.push_back(s);
                if (i % 4 == 2) { kick(w, s + d / 2, 0.5f, 130, 62, 0.08, 0.5f); t.kick.push_back(s + d / 2); }
            } else { snare(w, s, 0.6f + 0.1f * rnd(), 200, 0.11, 0.8f); t.snare.push_back(s); }
            hat(w, s, 0.2f, 0.05); hat(w, s + d / 2, 0.15f, 0.05);
            for (int e = 0; e < 2; ++e) note(w, s + e * d / 2 + 0.005 * std::abs(rnd()), d / 2, r * (e ? 2 : 1), 0.28f, 10, 0.006, 0.4);
            for (double m : {2.0, 3.0, 4.0}) note(w, s, d * 0.98, r * m, 0.13f, 40, 0.003, 0.8);
            if (i % 4 == 0) voice(w, s, d * 3, 330, 0.07f);
        }
        press(w, 2.2f); }});
    all.push_back({"pop", 104, [=](Wave& w, Truth& t, double b) {
        beats(t, b);
        for (int i = 0; i * b * 4 < len; ++i) {
            const double s = i * b * 4;
            for (double k : {0.0, 2.0, 2.5}) { kick(w, s + k * b, 0.55f, 150, 55, 0.12); t.kick.push_back(s + k * b); }
            for (double k : {1.0, 3.0}) { snare(w, s + k * b, 0.4f, 220, 0.1); t.snare.push_back(s + k * b); }
            for (int h = 0; h < 8; ++h) hat(w, s + h * b / 2, 0.12f);
            for (double k : {0.0, 0.75, 1.5, 2.0, 2.75, 3.5}) note(w, s + k * b, b * 0.6, kRoot[i % 4], 0.4f, 5, 0.008, 0.5);
            for (int v = 0; v < 4; ++v) voice(w, s + v * b + 0.1 * b, b * 0.8, 294 * (v % 2 ? 1.12 : 1), 0.1f);
        }
        pads(w, b, len, 0.05f, 10); press(w, 1.8f); }});
    all.push_back({"soft ballad", 88, [=](Wave& w, Truth& t, double b) {
        beats(t, b);
        for (int i = 0; i * b * 4 < len; ++i) {
            const double s = i * b * 4;
            kick(w, s, 0.3f, 120, 55, 0.12, 0.15f); t.kick.push_back(s);
            snare(w, s + 2 * b, 0.14f, 200, 0.12); t.snare.push_back(s + 2 * b);
            for (int k = 0; k < 8; ++k) note(w, s + k * b / 2, b, kRoot[i % 4] * (4 + k % 3), 0.14f, 6, 0.004, 0.6);
            note(w, s, b * 4, kRoot[i % 4], 0.22f, 3, 0.03); voice(w, s + b * 0.5, b * 3, 350, 0.12f);
        } }});
    all.push_back({"breaks, stops", 128, [=](Wave& w, Truth& t, double b) { // eight bars with drums, four without
        beats(t, b); Wave o(w.size()), d(w.size());
        for (int i = 0; i * b < len; ++i) {
            const bool on = i / 16 % 3 != 2;
            if (on) { kick(d, i * b, 0.9f); t.kick.push_back(i * b); if (i % 2) { snare(d, i * b, 0.5f); t.snare.push_back(i * b); } hat(d, (i + 0.5) * b, 0.3f); }
            note(o, i * b, b, kRoot[i / 4 % 4], on ? 0.4f : 0.05f, 8, 0.01);
            if (i % 4 == 0) voice(o, (i + .3) * b, b * 3, 392, 0.12f);
        }
        pads(o, b, len, 0.06f, 20); duck(o, t.kick, b * 0.6, 0.8f); add(w, o); add(w, d); press(w, 1.6f); }});
    all.push_back({"no drums", 90, [=](Wave& w, Truth&, double b) {
        pads(w, b, len, 0.08f, 12);
        for (int i = 0; i * b * 4 < len; ++i) { note(w, i * b * 4, b * 4, kRoot[i % 4], 0.25f, 3, 0.15); voice(w, (i * 4 + 0.6) * b, b * 2.6, 330, 0.15f); } }});
    return all;
}

// the way up to now, as it was in Ear.cpp
static Marks oldWay(const Wave& w)
{
    const float aL = float(1 - std::exp(-T * 150 / R));
    float l1 = 0, l2 = 0, sL = 0, sA = 0, fL = 0, fA = 0, xL = 0, xA = 0, loud = 0, pA = 0, lng = 0;
    int n = 0, since = 100, h = 0;
    Marks out;
    for (float x : w) {
        l1 += aL * (x - l1); l2 += aL * (l1 - l2); sL += l2 * l2; sA += x * x;
        if (++n < R / 100) continue;
        const float low = std::sqrt(sL / float(n)), all = std::sqrt(sA / float(n)), wL = fL, wA = fA;
        sL = sA = 0; n = 0; ++h; ++since;
        fL += (low - fL) * .6f; fA += (all - fA) * .6f;
        const float uL = std::max(0.f, fL - wL), uA = std::max(0.f, fA - wA);
        loud += (all - loud) * .02f;
        float hit = 0;
        if (loud > pA * .02f && since >= 19) {
            const float nL = 2.4f * xL + .07f * loud, nA = 3 * xA + .12f * loud;
            if (uL > nL) hit = std::clamp(.45f + .22f * (uL / nL - 1), .45f, 1.f);
            else if (uA > nA) hit = std::clamp(.35f + .1f * (uA / nA - 1), .35f, .65f);
        }
        xL += (uL - xL) * .02f; xA += (uA - xA) * .02f;
        if (hit > 0) { since = 0; out.push_back({h * .01, hit}); }
        lng += (all - lng) * .09f; pA = std::max(pA * .9996f, lng);
    }
    return out;
}

struct Score { double found = 0, right = 0, late = 0, spread = 0; };
constexpr double kBefore = .035, kAfter = .07;
static bool fits(double got, double want) { return got - want >= -kBefore && got - want <= kAfter; }
static Score judge(const Marks& got, const std::vector<double>& want, double from)
{
    int found = 0, right = 0, n = 0, m = 0;
    std::vector<double> d;
    for (double t : want) { if (t < from) continue; ++n; double b = 9; for (auto& g : got) if (fits(g.at, t) && std::abs(g.at - t) < std::abs(b)) b = g.at - t; if (b < 9) { ++found; d.push_back(b); } }
    for (auto& g : got) { if (g.at < from) continue; ++m; for (double t : want) if (fits(g.at, t)) { ++right; break; } }
    Score s{n ? 100. * found / n : 100, m ? 100. * right / m : 100};
    if (!d.empty()) { std::sort(d.begin(), d.end()); s.late = 1000 * d[d.size() / 2]; s.spread = 500 * (d[d.size() * 9 / 10] - d[d.size() / 10]); }
    return s;
}

int main(int argc, char** argv)
{
    const double len = 60, from = 8;
    const std::string only = argc > 1 ? argv[1] : "";
    bool pure = false, more = false; for (int i = 2; i < argc; ++i) { pure |= std::string(argv[i]) == "pure"; more |= std::string(argv[i]) == "-v"; }
    printf("%-14s| old  found right | new  found right late | kick found right | snare found right | bpm want  got sure | beat found right late spread | extra hits on the grid\n", "");
    double sum[8] = {};
    int count = 0;
    for (auto& s : songs(len)) {
        if (!only.empty() && only != "all" && s.name.find(only) == std::string::npos) continue;
        Wave w(size_t(len * R)); Truth t; gHats.clear();
        s.make(w, t, 60 / s.bpm);
        for (float& x : w) x *= 0.001f; // as faint as in a test with a real player
        std::vector<double> any = t.kick;
        any.insert(any.end(), t.snare.begin(), t.snare.end());
        Beats b(R); b.pure = pure;
        Marks k, sn, h, g, ht; b.hats = &ht;
        b.kicks = &k; b.snares = &sn; b.hits = &h; b.grid = &g;
        for (size_t i = 0; i < w.size(); i += 480) b.feed(&w[i], int(std::min<size_t>(480, w.size() - i)));
        const auto end = b.take();
        const Marks old = oldWay(w);
        const Score o = judge(old, any, from), n = judge(h, any, from), ks = judge(k, t.kick, from), ss = judge(sn, t.snare, from), gr = judge(g, t.beat, from), hs = judge(ht, gHats, from);
        int extra = 0, onGrid = 0;
        for (auto& q : h) { if (q.at < from) continue; bool f = false, on = false; for (double x : any) f |= fits(q.at, x); for (double x : t.beat) on |= fits(q.at, x); if (!f) { ++extra; onGrid += on; } }
        printf("%-14s|      %5.1f %5.1f |      %5.1f %5.1f %4.0f |      %5.1f %5.1f |       %5.1f %5.1f | %5.0f %7.1f %.2f |      %5.1f %5.1f %4.0f %4.0f    | %d of %d", s.name.c_str(), o.found, o.right, n.found, n.right, n.late, ks.found, ks.right, ss.found, ss.right, s.bpm, end.bpm, end.sure, gr.found, gr.right, gr.late, gr.spread, onGrid, extra);
        if (t.kick.empty()) printf("   hits: old %d, new %d", int(old.size()), int(h.size()));
        printf(" | hat %5.1f %5.1f\n", hs.found, hs.right);
        if (!t.kick.empty()) { const double v[8] = {o.found, o.right, n.found, n.right, ks.found, ks.right, ss.found, ss.right}; for (int i = 0; i < 8; ++i) sum[i] += v[i]; ++count; }
        if (more) { // what went wrong where, as places in the bar
            auto list = [&](const char* what, const Marks& got, const std::vector<double>& want) {
                int c = 0;
                printf("%s missed:", what);
                for (double x : want) { bool f = x < from; for (auto& q : got) f |= fits(q.at, x); if (!f && ++c < 20) printf(" %.2f(%.2f)", x, std::fmod(x * s.bpm / 60, 4)); }
                printf("\n%s extra:", what); c = 0;
                for (auto& q : got) { bool f = q.at < from; for (double x : want) f |= fits(q.at, x); if (!f && ++c < 20) printf(" %.2f(%.2f)%.2f", q.at, std::fmod(q.at * s.bpm / 60, 4), q.strong); }
                printf("\n");
            };
            list("kick", k, t.kick); list("snare", sn, t.snare); list("hit", h, any);
        }
    }
    if (count) printf("%-14s|      %5.1f %5.1f |      %5.1f %5.1f      |      %5.1f %5.1f |       %5.1f %5.1f\n", "average", sum[0] / count, sum[1] / count, sum[2] / count, sum[3] / count, sum[4] / count, sum[5] / count, sum[6] / count, sum[7] / count);
}
