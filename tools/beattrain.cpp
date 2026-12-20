// Composes songs at random, with every stroke known, and writes what Bands hears in them (numbers, no sound) for tools/beattrain.py.
// beattrain <file> <songs> [seed]
#include "../src/Bands.h"
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <random>
#include <thread>
#include <vector>
constexpr int R = 48000;
constexpr double T = 6.283185307179586, kLen = 24;
using Wave = std::vector<float>;

struct Maker {
    std::mt19937 dice;
    Wave drums, other, all;
    struct Stroke { double at; int what; float v; }; // 0 kick, 1 snare, 2 something between (not judged)
    std::vector<Stroke> strokes;
    std::vector<double> kicks, snares;
    explicit Maker(unsigned seed) : dice(seed), drums(size_t(kLen * R)), other(drums.size()), all(drums.size()) {}
    double u(double a = 0, double b = 1) { return std::uniform_real_distribution<double>(a, b)(dice); }
    bool chance(double p) { return u() < p; }
    int pick(int n) { return int(u(0, n - 1e-9)); }
    double even(double a, double b) { return a * std::pow(b / a, u()); } // evenly over the octaves
    float noise() { return float(dice() * 4.6566e-10 - 1); }

    struct Svf { float a = 0, b = 0; // low, band, high at once
        void step(float x, float f, float q, float& low, float& band, float& high) { for (int i = 0; i < 2; ++i) { a += f * b; const float h = x - a - q * b; b += f * h; high = h; } low = a; band = b; } };
    static float freq(double hz) { return float(std::min(0.9, 2 * std::sin(T / 4 * std::min(hz, 15000.0) / R))); }

    struct KickKind { double from, to, fall, hold, shape, click, clickLen, clickTone, drive; };
    void kick(Wave& w, double at, float v, const KickKind& k)
    {
        double ph = 0; float lp = 0, was = 0;
        for (size_t i = 0, o = size_t(std::max(0.0, at) * R); i < size_t(0.6 * R) && o + i < w.size(); ++i) {
            const double t = double(i) / R;
            ph += T * (k.to + (k.from - k.to) * std::exp(-t / k.fall)) / R;
            lp += float(k.clickTone) * (noise() - lp);
            const float hp = lp - was * 0.9f; was = lp;
            const double x = std::sin(ph) * std::min(1.0, t / 0.0008) * std::exp(-std::pow(t / k.hold, k.shape));
            w[o + i] += v * float((k.drive > 0 ? std::tanh(x * (1 + k.drive)) / std::tanh(1 + k.drive) : x) + k.click * hp * std::exp(-t / k.clickLen));
        }
    }
    struct SnareKind { double tone, bend, bodyLen, body, noise, len, hp; bool clap; double room; };
    void snare(Wave& w, double at, float v, const SnareKind& k)
    {
        double ph = 0, ph2 = 0; Svf f; float l, b, h;
        for (size_t i = 0, o = size_t(std::max(0.0, at) * R); i < size_t((k.len * 6 + 0.05 + k.room) * R) && o + i < w.size(); ++i) {
            const double t = double(i) / R;
            const double bend = 1 + k.bend * std::exp(-t / 0.012);
            ph += T * k.tone * bend / R; ph2 += T * k.tone * 1.78 * bend / R;
            f.step(noise(), freq(k.hp), 0.9f, l, b, h);
            double env = std::exp(-t / k.len);
            if (k.clap) { env = 0; for (double s : {0.0, 0.011, 0.023}) if (t >= s) env = std::max(env, std::exp(-(t - s) / 0.006)); if (t >= 0.03) env = std::max(env, 0.8 * std::exp(-(t - 0.03) / k.len)); }
            if (k.room > 0) env += 0.18 * std::exp(-t / k.room);
            w[o + i] += v * float((k.body * (std::sin(ph) + 0.5 * std::sin(ph2)) * std::exp(-t / k.bodyLen) + k.noise * (h * 0.8 + b * 0.7) * env) * std::min(1.0, t / 0.0006));
        }
    }
    void hat(Wave& w, double at, float v, double len, double hp, double attack = 0.0005)
    {
        Svf f; float l, b, h, l2, b2, h2; Svf g;
        for (size_t i = 0, o = size_t(std::max(0.0, at) * R); i < size_t((len * 5 + attack) * R) && o + i < w.size(); ++i) {
            const double t = double(i) / R;
            f.step(noise(), freq(hp), 0.8f, l, b, h); g.step(h, freq(hp), 0.8f, l2, b2, h2);
            w[o + i] += v * h2 * float(std::min(1.0, t / attack) * std::exp(-std::max(0.0, t - attack) / len));
        }
    }
    struct Tone { int wave, voices; double detune, attack, decay, sustain, release, cut, cutEnv, cutDecay, res, wob, drive, sub, glide; };
    // a synth, a bass, a guitar, keys: waves, a filter that opens and closes, perhaps too loud an amplifier
    void tone(Wave& w, double at, double len, double hz, float v, const Tone& k, double from = 0)
    {
        double ph[7], inc[7], sub = u(), vib = u(0, T); Svf f; float l, b, h;
        const int n = std::min(7, k.voices);
        for (int i = 0; i < n; ++i) { ph[i] = k.voices > 1 ? u() : 0; inc[i] = hz * std::exp2((n > 1 ? (2.0 * i / (n - 1) - 1) : 0) * k.detune / 1200) / R; }
        for (size_t i = 0, o = size_t(std::max(0.0, at) * R), e = size_t((len + k.release) * R); i < e && o + i < w.size(); ++i) {
            const double t = double(i) / R;
            const double slide = from > 0 ? std::exp2(std::log2(from / hz) * std::exp(-t / std::max(0.001, k.glide))) : 1;
            double x = 0;
            for (int j = 0; j < n; ++j) {
                const double d = inc[j] * slide;
                ph[j] += d; if (ph[j] >= 1) ph[j] -= 1;
                const double p = ph[j];
                auto blep = [&](double q) { if (q < d) { q /= d; return q + q - q * q - 1; } if (q > 1 - d) { q = (q - 1) / d; return q * q + q + q + 1; } return 0.0; };
                if (k.wave == 0) x += std::sin(T * p);
                else if (k.wave == 1) x += 2 * p - 1 - blep(p);
                else if (k.wave == 2) { const double q = p < .5 ? p + .5 : p - .5; x += (p < .5 ? 1 : -1) + blep(p) - blep(q); }
                else x += std::sin(T * p) + 0.5 * std::sin(2 * T * p) * std::exp(-t * 3) + 0.3 * std::sin(3 * T * p) * std::exp(-t * 5) + 0.15 * std::sin(5 * T * p) * std::exp(-t * 9);
            }
            x /= std::sqrt(double(n));
            double cut = k.cut + k.cutEnv * std::exp(-t / k.cutDecay);
            if (k.wob > 0) cut = k.cut * std::exp2(5 * (0.5 - 0.5 * std::cos(T * k.wob * t)));
            f.step(float(x), freq(std::max(60.0, cut)), float(k.res), l, b, h);
            x = k.wave == 0 ? x : l;
            if (k.sub > 0) { sub += hz * slide / R; x += k.sub * std::sin(T * sub); }
            if (k.drive > 0) x = std::tanh(x * (1 + k.drive)) * (1 / (1 + 0.3 * k.drive) + 0.35);
            const double env = std::min(1.0, t / k.attack) * (k.sustain + (1 - k.sustain) * std::exp(-t / k.decay)) * (t > len ? std::max(0.0, 1 - (t - len) / k.release) : 1);
            w[o + i] += v * float(x * env);
        }
        (void)vib;
    }
    void voice(Wave& w, double at, double len, double hz, float v)
    {
        double ph = 0; Svf f[3]; float l, b, h;
        const double form[3] = {u(350, 850), u(1000, 2200), u(2500, 3300)}, rate = u(4.5, 6.5), deep = u(0, 0.02), attack = u(0.008, 0.06);
        for (size_t i = 0, o = size_t(std::max(0.0, at) * R); i < size_t(len * R) && o + i < w.size(); ++i) {
            const double t = double(i) / R, d = hz * (1 + deep * std::sin(T * rate * t)) / R;
            ph += d; if (ph >= 1) ph -= 1;
            const float x = float(std::exp(-ph * 9) - 0.11) + 0.04f * noise();
            float s = 0;
            for (int k = 0; k < 3; ++k) { f[k].step(x, freq(form[k]), 0.22f, l, b, h); s += b * (k == 0 ? 1.f : k == 1 ? .6f : .4f); }
            w[o + i] += v * s * float(std::min(1.0, t / attack) * std::min(1.0, (len - t) / 0.05));
        }
        const float c = v * float(even(0.3, 2.2)); // how clearly it is spoken
        const int way = pick(6);
        if (way == 0 || way == 1) hat(w, at - u(0.05, 0.13), c, u(0.02, 0.06), u(3000, 6500), u(0.01, 0.05));         // s, sh
        else if (way == 2) { hat(w, at - 0.02, c, 0.008, u(1500, 4000)); hat(w, at - 0.015, c * 0.5f, 0.02, 2500); }     // t, k
        else if (way == 3) { tone(w, at - 0.02, 0.03, u(70, 160), c * 0.8f, Tone{0, 1, 0, 0.003, 0.02, 0, 0.02, 500, 0, 1, 1, 0, 0, 0, 0}); hat(w, at - 0.02, c * 0.4f, 0.01, 800); } // p, b
        else if (way == 4) hat(w, at - 0.25, c * 0.3f, 0.08, u(1500, 3500), 0.12);                                          // a breath
        if (chance(0.2)) hat(w, at + len, c * 0.8f, u(0.01, 0.05), u(2500, 6000), u(0.001, 0.02));                           // and at the end
    }
    void string(Wave& w, double at, double len, double hz, float v) // a plucked one, with its pick
    {
        std::vector<float> line(size_t(std::max(8.0, R / hz)));
        const float bright = float(u(0.2, 1)), keep = float(std::pow(0.001, 1 / (hz * even(0.6, 5)))); float lp = 0;
        for (float& x : line) { lp += bright * (noise() - lp); x = lp; }
        const float pickAt = float(even(0.05, 1));
        size_t p = 0;
        for (size_t i = 0, o = size_t(std::max(0.0, at) * R), e = size_t(len * R); i < e && o + i < w.size(); ++i) {
            const size_t q = p + 1 < line.size() ? p + 1 : 0;
            const float y = line[p];
            line[p] = keep * 0.5f * (line[p] + line[q]);
            p = q;
            const double t = double(i) / R;
            w[o + i] += v * (y + pickAt * noise() * float(std::exp(-t / 0.003))) * float(std::min(1.0, (len - t) / 0.02));
        }
    }
    void duck(Wave& w, const std::vector<double>& at, double back, double depth, double shape)
    {
        Wave g(w.size(), 1.f);
        for (double k : at) for (size_t i = 0, o = size_t(std::max(0.0, k - 0.004) * R), n = size_t(back * R); i < n && o + i < w.size(); ++i) g[o + i] = std::min(g[o + i], float(1 - depth * (1 - std::pow(double(i) / double(n), shape))));
        for (size_t i = 0; i < w.size(); ++i) w[i] *= g[i];
    }
    void room(Wave& w, double wet, double len) // a cheap one
    {
        const int d[4] = {1557, 1877, 2251, 2803};
        std::vector<float> line[4]; size_t p[4] = {}; float g[4], lp[4] = {};
        for (int k = 0; k < 4; ++k) { line[k].assign(size_t(d[k]), 0.f); g[k] = float(std::pow(10, -3.0 * d[k] / R / len)); }
        for (float& x : w) { float s = 0; for (int k = 0; k < 4; ++k) { const float y = line[k][p[k]]; s += y; lp[k] += 0.5f * (y - lp[k]); line[k][p[k]] = x + lp[k] * g[k]; if (++p[k] >= line[k].size()) p[k] = 0; } x += float(wet) * s * 0.35f; }
    }

    void make()
    {
        const double bpm = u(72, 182), b = 60 / bpm, human = chance(0.35) ? u(0.002, 0.012) : 0, swing = chance(0.2) ? u(0, 0.12) : 0;
        const int steps = int(kLen / b * 4);
        auto when = [&](double step) { const int s = int(step); return 0.05 + (step + (s % 2 ? swing * 2 : 0)) * b / 4; };
        auto off = [&] { return human > 0 ? human * (u() + u() - 1) : 0.0; };
        // the drums of this song
        KickKind kk{even(90, 420), u(40, 68), even(0.008, 0.045), even(0.05, 0.32), u(1, 2.4), chance(0.2) ? 0 : even(0.04, 0.8), even(0.0015, 0.009), u(0.15, 1), chance(0.4) ? u(0, 4) : 0};
        SnareKind sk{u(140, 290), u(0, 0.9), even(0.025, 0.12), chance(0.2) ? u(0, 0.15) : u(0.15, 0.9), u(0.25, 1), even(0.035, 0.2), even(700, 4500), chance(0.28), chance(0.35) ? u(0.1, 0.5) : 0};
        const double kv = even(0.28, 1), sv = even(0.18, 1), hv = even(0.04, 0.9), hatLen = even(0.01, 0.08), hatHp = u(2800, 9000), uneven = human > 0 ? u(0.1, 0.35) : u(0, 0.12);
        // which steps they fall on
        double kp[32] = {}, sp[32] = {};
        const int style = pick(7);
        auto set = [](double* p, std::initializer_list<int> l, double v = 1) { for (int i : l) p[i] = v; };
        switch (style) {
        case 0: set(kp, {0, 4, 8, 12, 16, 20, 24, 28}); if (chance(0.8)) set(sp, {4, 12, 20, 28}); break;                                            // four to the floor
        case 1: set(kp, {0, 16}); set(sp, {8, 24}); for (int i = 0; i < 3; ++i) kp[pick(16)] = 1; break;                                              // half time
        case 2: set(kp, {0, 10, 16, 26}); set(sp, {4, 12, 20, 28}); if (chance(0.5)) kp[18] = 1; break;                                               // broken beat
        case 3: set(sp, {4, 12, 20, 28}); for (int i = 0; i < 16; ++i) if (i % 8 != 4 && chance(i % 2 ? 0.1 : 0.4)) kp[i] = kp[i + 16] = 1; kp[0] = 1; break; // band
        case 4: set(sp, {8, 24}); for (int i = 0; i < 32; ++i) if (i % 16 != 8 && chance(0.22)) kp[i] = 1; kp[0] = 1; break;                          // trap
        case 5: for (int i = 0; i < 32; ++i) { if (chance(0.2)) kp[i] = 1; else if (chance(0.12)) sp[i] = 1; } break;                                  // anything
        default: set(kp, {0, 16}); if (chance(0.7)) set(sp, {8, 24}); break;                                                                          // little
        }
        const int hatEvery = chance(0.15) ? 0 : 1 << pick(3), openAt = chance(0.5) ? 2 : -1;
        const bool silent = chance(0.12);
        const int section = 32 << pick(2);
        const double outChance = chance(0.65) ? 0.35 : 0;
        std::vector<bool> on;
        for (int s = 0; s <= steps / section; ++s) on.push_back(!silent && !chance(outChance));
        const double fill = chance(0.4) ? 0.3 : 0;
        for (int s = 0; s < steps; ++s) {
            const bool here = on[size_t(s / section)];
            const int i = s % 32;
            const double at = when(s);
            if (here) {
                double p = kp[i], q = sp[i];
                if (i >= 28 && fill > 0 && chance(fill)) q = 1;
                if (p > 0 && !chance(0.04)) { const double t = at + off(); const float v = float(kv * (1 - uneven * u())); kick(drums, t, v, kk); kicks.push_back(t); strokes.push_back({t, 0, v}); }
                if (q > 0 && !chance(0.04)) { const double t = at + off(); const float v = float(sv * (1 - uneven * u())); snare(drums, t, v, sk); snares.push_back(t); strokes.push_back({t, 1, v}); }
                else if (human > 0 && chance(0.04)) { const double t = at + off(); snare(drums, t, float(sv * 0.18), sk); strokes.push_back({t, 2, 0}); }
            }
            if (hatEvery && (here || chance(0.1)) && s % hatEvery == 0) hat(drums, at + off(), float(hv * u(0.5, 1)), s % 4 == openAt ? hatLen * 4 : hatLen, hatHp);
            if (hatEvery && here && chance(0.03)) for (int r = 0; r < 4; ++r) hat(drums, at + r * b / 8 / 1.5, float(hv * 0.7), hatLen * .7, hatHp);
            if (here && s % section == 0 && chance(0.6)) hat(drums, at, float(hv * 1.3), u(0.3, 0.8), 4000);
            if (here && chance(0.008)) { KickKind tom{u(150, 260), u(80, 150), 0.03, u(0.1, 0.2), 1.5, 0.1, 0.004, 0.6, 0}; const double t = at + off(); kick(drums, t, float(kv * 0.6), tom); strokes.push_back({t, 2, 0}); }
        }
        // the bass
        const double root = even(36, 62);
        static const int chords[6][4] = {{0, 5, 7, 3}, {0, 8, 3, 10}, {0, 0, 5, 5}, {0, 7, 9, 5}, {0, 3, 5, 8}, {0, 0, 0, 0}};
        const int* ch = chords[pick(6)];
        const double bv = chance(0.06) ? 0 : even(0.12, 0.75);
        Tone bt{};
        const int kind = pick(7);
        bt.voices = 1; bt.release = 0.01; bt.res = 0.7; bt.attack = even(0.001, 0.012); bt.sustain = 1; bt.decay = 1; bt.cut = even(150, 2500); bt.cutDecay = 0.1; bt.glide = 0.05;
        switch (kind) {
        case 0: bt.wave = 0; bt.drive = chance(0.5) ? u(0, 3) : 0; break;                                                                  // sub
        case 1: bt.wave = 1; bt.decay = even(0.06, 0.4); bt.sustain = u(0, 0.5); bt.cutEnv = even(200, 3000); bt.cutDecay = even(0.02, 0.2); bt.sub = 0.5; break; // pluck
        case 2: bt.wave = 1; bt.voices = 5; bt.detune = u(10, 40); bt.sub = u(0, 1); bt.drive = u(0, 4); break;                             // two or more saws beating
        case 3: bt.wave = 1 + pick(2); bt.cut = even(70, 300); bt.wob = std::array<double, 5>{1, 1.5, 2, 3, 4}[size_t(pick(5))] / b / (chance(0.5) ? 2 : 1); bt.sub = u(0.3, 1); bt.drive = u(0, 5); break; // wobble
        case 4: bt.wave = 0; bt.decay = even(0.25, 1.2); bt.sustain = 0; bt.drive = u(0.3, 4); bt.attack = even(0.001, 0.006); break;        // 808
        case 5: bt.wave = 3; bt.decay = u(0.2, 0.8); bt.sustain = 0.2; bt.sub = 0.4; bt.attack = u(0.002, 0.008); break;                     // a bass guitar
        default: bt.wave = 2; bt.sub = 0.3; bt.cutEnv = even(100, 1500); bt.cutDecay = u(0.03, 0.3); break;
        }
        const int how = pick(5);
        double last = 0;
        for (int s = 0; s < steps && bv > 0;) {
            int len = 4; bool play = true;
            const int i = s % 32;
            if (how == 0) { len = 16; }                                             // long notes
            else if (how == 1) { len = 2; play = i % 4 == 2; }                      // between the beats
            else if (how == 2) { len = 2; }                                         // steady eighths
            else if (how == 3) { len = 1; while (len < 8 && !(kp[(i + len) % 32] > 0)) ++len; play = kp[i] > 0 || i == 0; } // with the kick
            else { len = 1 + pick(6); play = chance(0.8); }
            if (play) { const double hz = root * std::exp2((ch[s / 16 % 4] + (chance(0.15) ? 12 : 0)) / 12.0); tone(other, when(s) + off() * .7, len * b / 4 * u(0.6, 0.99), hz, float(bv), bt, kind == 4 && chance(0.3) ? last : 0); last = hz; }
            s += len;
        }
        // chords, keys, guitars, a lead
        for (int layer = pick(4); layer > 0; --layer) {
            Tone k{};
            k.wave = 1 + pick(3); k.voices = k.wave == 3 ? 1 : 1 + 2 * pick(4); k.detune = u(5, 30); k.release = u(0.01, 0.2); k.res = u(0.3, 1); k.cut = even(400, 14000); k.cutDecay = u(0.03, 0.5);
            const int play = pick(5); // pad, stabs, strummed eighths, runs, now and then
            k.attack = play == 0 ? even(0.01, 0.5) : even(0.001, 0.02); k.sustain = play == 0 ? 1 : u(0, 0.8); k.decay = even(0.05, 0.8); k.cutEnv = chance(0.5) ? even(200, 8000) : 0;
            if (chance(0.3)) k.drive = u(1, 8);
            if (play == 0 && chance(0.25)) { k.cut = even(100, 400); k.wob = 1 / b / (1 + pick(2)); }
            const double v = even(0.03, 0.28), oct = 4 * (1 + pick(2)); const int third = 3 + pick(2);
            for (int s = 0; s < steps;) {
                const int len = play == 0 ? 16 : play == 1 ? 3 + pick(3) : play == 2 ? 2 : play == 3 ? 1 : 2 + pick(10);
                if (play != 4 || chance(0.6)) {
                    const double hz = root * oct * std::exp2(ch[s / 16 % 4] / 12.0);
                    if (play == 3) tone(other, when(s), b / 4, hz * std::exp2(std::array<int, 4>{0, third, 7, 12}[size_t(s % 4)] / 12.0), float(v), k);
                    else for (int n : {0, third, 7}) tone(other, when(s) + off(), len * b / 4 * u(0.5, 1), hz * std::exp2(n / 12.0), float(v * 0.6), k);
                }
                s += len;
            }
        }
        if (chance(0.3)) { const double v = even(0.05, 0.4); const int every = 1 + pick(3); const int third = 3 + pick(2); // a guitar, a harp
            for (int s = 0; s < steps; s += every) if (chance(0.85)) string(other, when(s) + off(), b * u(0.5, 3), root * 4 * std::exp2((ch[s / 16 % 4] + std::array<int, 5>{0, third, 7, 12, 12 + third}[size_t(pick(5))]) / 12.0), float(v * u(0.6, 1))); }
        // now and then all of it is gone, and only the voice is left
        if (chance(0.5)) { const double every = section * b / 4; for (int s = 0; s <= steps / section; ++s) if (!on[size_t(s)] && chance(0.6)) { const float left = chance(0.5) ? 0.f : float(u(0, 0.3)); for (size_t i = size_t(s * every * R), e = std::min(other.size(), size_t((s + 1) * every * R)); i < e; ++i) other[i] *= left; } }
        if (chance(0.72)) { const double v = even(0.06, 0.95), hz = even(110, 420); for (double t = u(0, 2); t < kLen;) { const double len = even(0.12, 1.4); if (chance(0.85)) { const double tune = hz * std::exp2((pick(13) - 6) / 12.0); voice(other, t, len, tune, float(v)); if (chance(0.2)) voice(other, t + u(0, 0.02), len, tune * 1.004, float(v * 0.7)); } t += len + u(0.02, 0.4); } }
        if (chance(0.3)) { const float v = float(even(0.001, 0.02)); for (float& x : other) x += v * noise(); } // a room, a tape, a crowd
        if (chance(0.2)) { const double at = u(0, kLen - 5), len = u(2, 5); Svf f; float l, bd, h; const double v = even(0.03, 0.25); for (size_t i = 0, o = size_t(at * R); i < size_t(len * R) && o + i < other.size(); ++i) { const double t = double(i) / R / len; f.step(noise(), freq(400 * std::pow(25, t)), 0.5f, l, bd, h); other[o + i] += float(v * t) * bd; } } // a riser
        if (chance(0.3)) room(other, u(0.1, 0.8), u(0.3, 2));
        if (chance(0.25)) room(drums, u(0.05, 0.4), u(0.2, 1));
        if (chance(0.6)) duck(other, kicks, b * u(0.15, 1), u(0.3, 1), u(0.5, 2.5));
        if (chance(0.25)) duck(other, snares, b * u(0.15, 0.6), u(0.3, 0.9), 1);
        for (Stroke& s : strokes) if (s.what < 2) { // what nobody could hear is not asked for
            const size_t o = size_t(std::max(0.0, s.at) * R), n = R / 25;
            if (o < n || o + n >= other.size()) continue;
            double stroke = 0, rest = 0, above = 0, under = 0; // the whole of it, and without the deep end
            for (size_t i = o; i < o + n; ++i) { const float x = drums[i] - drums[i - 1] * 0.95f, y = other[i] - other[i - 1] * 0.95f; stroke += drums[i] * drums[i]; rest += other[i] * other[i]; above += x * x; under += y * y; }
            if (s.what == 0 ? stroke < 0.12 * rest && above < 0.5 * under : above < 0.35 * under) s.what = 2;
        }
        for (size_t i = 0; i < all.size(); ++i) all[i] = drums[i] + other[i];
        // the record: tone, loudness
        const float tilt = float(u(-0.6, 0.8)); float lp = 0; const float a = float(1 - std::exp(-T * even(300, 3000) / R));
        for (float& x : all) { lp += a * (x - lp); x = lp * (1 - std::max(0.f, tilt) * 0.5f) + (x - lp) * (1 + tilt); }
        if (chance(0.15)) { float hp = 0; const float c = float(1 - std::exp(-T * u(25, 60) / R)); for (float& x : all) { hp += c * (x - hp); x -= hp; } } // less deep end
        const float drive = float(even(0.8, 5)); float env = 0; const float up = float(even(0.003, 0.1)), down = float(even(0.00005, 0.0008));
        for (float& x : all) { const float y = x * drive, m = std::abs(y); env += (m - env) * (m > env ? up : down); x = std::tanh(y / std::max(1.f, env * 1.2f)); }
    }
};

int main(int argc, char** argv)
{
    if (argc < 3) return 1;
    const int songs = std::atoi(argv[2]);
    const unsigned seed = argc > 3 ? unsigned(std::atoi(argv[3])) : 1;
    FILE* f = nullptr;
    if (fopen_s(&f, argv[1], "wb") || !f) return 1;
    std::atomic<int> next{0};
    std::mutex one;
    std::vector<std::thread> crew;
    for (unsigned t = 0; t < std::max(1u, std::thread::hardware_concurrency() - 8); ++t) crew.emplace_back([&] {
        for (int n; (n = next++) < songs;) {
            Maker m(seed * 100003u + unsigned(n));
            m.make();
            Bands bands(R);
            const int frames = int(kLen * Bands::kHops);
            std::vector<float> seen; seen.reserve(size_t(frames * Bands::kCount));
            for (float x : m.all) if (bands.push(x)) seen.insert(seen.end(), bands.frame.begin(), bands.frame.end());
            std::vector<uint8_t> is(size_t(frames * 2), 0);
            for (const auto& s : m.strokes) {
                const int at = int(s.at * Bands::kHops);
                for (int d = -4; d <= 4; ++d) {
                    if (at + d < 0 || at + d >= frames) continue;
                    if (s.what == 2) { for (int k = 0; k < 2; ++k) if (!is[size_t((at + d) * 2 + k)]) is[size_t((at + d) * 2 + k)] = 9; continue; }
                    uint8_t& v = is[size_t((at + d) * 2 + s.what)];
                    const uint8_t want = d == 0 ? 1 : std::abs(d) == 1 ? 2 : 9; // here, next to it, not judged
                    if (want == 1 || v == 0 || (want == 2 && v == 9)) v = want;
                }
            }
            std::scoped_lock hold(one);
            fwrite(seen.data(), 4, seen.size(), f);
            fwrite(is.data(), 1, is.size(), f);
        }
    });
    for (auto& t : crew) t.join();
    fclose(f);
    printf("%d songs of %d frames\n", songs, int(kLen * Bands::kHops));
}
