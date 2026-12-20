#pragma once
#include <algorithm>
#include <array>
#include <cmath>

// Sound as eleven strengths, two hundred times a second: all that Beats (and the small network in it) ever gets to know.
// Used by the player and by tools/beattrain.cpp alike, so that the network hears just what it was taught with.
struct Bands {
    static constexpr int kCount = 11, kDeep = 3, kHops = 200;
    using Frame = std::array<float, kCount>;

    explicit Bands(int rate = 48000) : hop(rate / kHops)
    {
        static constexpr double at[kDeep] = {48, 80, 130}, wide[kDeep] = {62, 75, 100};
        static constexpr double edge[kCount - kDeep + 1] = {190, 350, 600, 1100, 2000, 3500, 6000, 10000, 16000};
        for (int k = 0; k < kDeep; ++k) {
            const double w = kTau * at[k] / rate;
            cos_[k] = std::cos(w); sin_[k] = std::sin(w);
            smooth_[k] = float(1 - std::exp(-kTau * wide[k] / rate));
        }
        for (int b = 0; b < kCount - kDeep; ++b) { pass_[b][0] = pair(edge[b] / rate, true); pass_[b][1] = pair(edge[b + 1] / rate, false); }
        clear();
    }
    void clear()
    {
        for (int k = 0; k < kDeep; ++k) { re_[k] = 1; im_[k] = 0; }
        low_ = {}; state_ = {}; sum_ = {}; peak_ = {}; filled_ = 0; loudPeak = loud = quick = 0;
    }
    // one sample; true when another frame is ready
    bool push(float x)
    {
        for (int k = 0; k < kDeep; ++k) { // the deep end is turned down to nothing and smoothed: its strength without ripple
            const double r = re_[k] * cos_[k] - im_[k] * sin_[k];
            im_[k] = re_[k] * sin_[k] + im_[k] * cos_[k];
            re_[k] = r;
            float a = x * float(re_[k]), b = x * float(im_[k]);
            for (auto& s : low_[k]) { s[0] += smooth_[k] * (a - s[0]); s[1] += smooth_[k] * (b - s[1]); a = s[0]; b = s[1]; }
        }
        for (int b = 0; b < kCount - kDeep; ++b) {
            float v = x;
            for (int s = 0; s < 2; ++s) {
                const Pair& p = pass_[b][s];
                auto& z = state_[b][s];
                const float y = p.b0 * v + z[0];
                z[0] = p.b1 * v - p.a1 * y + z[1];
                z[1] = p.b2 * v - p.a2 * y;
                v = y;
            }
            sum_[b] += v * v;
        }
        if (++filled_ < hop) return false;
        filled_ = 0;
        float all = 0;
        Frame e;
        for (int k = 0; k < kDeep; ++k) {
            const double m = re_[k] * re_[k] + im_[k] * im_[k]; // rounding would let the turning grow or shrink
            re_[k] /= std::sqrt(m); im_[k] /= std::sqrt(m);
            e[k] = 2 * std::hypot(low_[k][3][0], low_[k][3][1]);
        }
        for (int b = kDeep; b < kCount; ++b) { e[b] = std::sqrt(sum_[b - kDeep] / float(hop)); sum_[b - kDeep] = 0; }
        for (float v : e) all += v;
        loudPeak = std::max({all, loudPeak * 0.99988f, 1e-7f}); // halves in about 30 s
        loud += (all - loud) * 0.02f;
        quick += (all - quick) * 0.15f;
        // Every band against its own loudest, so the volume makes no difference; a band with next to nothing in it stays nothing.
        for (int b = 0; b < kCount; ++b) {
            peak_[b] = std::max({e[b], peak_[b] * 0.9998f, loudPeak * 0.02f});
            frame[b] = std::log1p(40 * std::min(1.f, e[b] / peak_[b])) * (1 / 3.7136f);
        }
        return true;
    }

    const int hop;
    Frame frame{};
    float loudPeak = 0, loud = 0, quick = 0; // everything together: the most of late, over a quarter of a second, over 35 ms

private:
    static constexpr double kTau = 6.283185307179586;
    struct Pair { float b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };
    static Pair pair(double f, bool high)
    {
        const double w = kTau * f, c = std::cos(w), alpha = std::sin(w) / (2 * 0.7071), a0 = 1 + alpha;
        Pair p;
        p.b1 = float((high ? -(1 + c) : 1 - c) / a0);
        p.b0 = p.b2 = float((high ? (1 + c) / 2 : (1 - c) / 2) / a0);
        p.a1 = float(-2 * c / a0);
        p.a2 = float((1 - alpha) / a0);
        return p;
    }
    double cos_[kDeep], sin_[kDeep], re_[kDeep], im_[kDeep];
    float smooth_[kDeep];
    std::array<std::array<std::array<float, 2>, 4>, kDeep> low_{};
    Pair pass_[kCount - kDeep][2];
    std::array<std::array<std::array<float, 2>, 2>, kCount - kDeep> state_{};
    std::array<float, kCount - kDeep> sum_{};
    Frame peak_{};
    int filled_ = 0;
};

// What the network looks at around a moment: every frame close to it, and the means of some stretches before.
struct Sight {
    static constexpr int kNear = 7, kFar = 4; // frames back to -6
    static constexpr int kFrom[kFar] = {-9, -13, -20, -40}, kTo[kFar] = {-7, -10, -14, -21};
    static constexpr int kBack = 40;          // frames needed before the moment
    static constexpr int size(int ahead) { return (kNear + ahead + kFar) * Bands::kCount; }
    template <class At> // at(k): the frame k after the moment
    static void fill(At&& at, int ahead, float* out)
    {
        for (int k = 1 - kNear; k <= ahead; ++k) { const Bands::Frame& f = at(k); for (float v : f) *out++ = v; }
        for (int r = 0; r < kFar; ++r) {
            Bands::Frame m{};
            for (int k = kFrom[r]; k <= kTo[r]; ++k) { const Bands::Frame& f = at(k); for (int b = 0; b < Bands::kCount; ++b) m[b] += f[b]; }
            for (float v : m) *out++ = v / float(kTo[r] - kFrom[r] + 1);
        }
    }
};
