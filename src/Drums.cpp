#include "Drums.h"
#include "DrumNet.h"
#include <algorithm>
#include <cmath>

template <class Net> void OneDrums::fill()
{
    int table = 0; constexpr int C = Net::kWide;
    auto next = [&] { std::vector<float> v(static_cast<size_t>(Net::kSize[table])); for (size_t i = 0; i < v.size(); ++i) v[i] = float(Net::kTable[table][i]) * Net::kPart[table]; ++table; return v; };
    auto turned = [](const std::vector<float>& w, int from, int to, int many) { std::vector<float> o(w.size()); for (int t = 0; t < to; ++t) for (int f = 0; f < from; ++f) for (int m = 0; m < many; ++m) o[size_t((m * from + f) * to + t)] = w[size_t((t * from + f) * many + m)]; return o; }; // so that one thing that came in goes to all outputs at once
    layer_.resize(1 + Net::kLayers);
    for (int k = 0; k <= Net::kLayers; ++k) {
        Layer& l = layer_[size_t(k)]; l.from = k ? C : Net::kBands; l.to = C; l.apart = k ? Net::kDilation[k - 1] : 1;
        l.w = turned(next(), l.from, l.to, 3); l.b = next();
        if (k) { l.w1 = turned(next(), C, C, 1); l.b1 = next(); }
    }
    lastW_ = turned(next(), C, Net::kOut, 1); lastB_ = next();
}
OneDrums::OneDrums(int which) { which ? fill<DrumNetB>() : fill<DrumNet>(); reset(); }
void OneDrums::reset() { for (Layer& l : layer_) { l.was.assign(size_t(2 * l.apart + 1) * size_t(l.from), 0.f); l.at = 0; } }

void OneDrums::look(Layer& l, const float* in, float* out)
{
    const int many = 2 * l.apart + 1, n = l.from, to = l.to;
    std::copy_n(in, n, &l.was[size_t(l.at * n)]);
    std::copy(l.b.begin(), l.b.end(), out);
    for (int m = 0; m < 3; ++m) { // the oldest first
        const float* x = &l.was[size_t((l.at + many - (2 - m) * l.apart) % many * n)], * w = &l.w[size_t(m * n * to)];
        for (int f = 0; f < n; ++f, w += to) { const float v = x[f]; for (int t = 0; t < to; ++t) out[t] += v * w[t]; }
    }
    l.at = (l.at + 1) % many;
    for (int t = 0; t < to; ++t) if (out[t] < 0) out[t] *= 0.01f;
}

std::array<float, 6> OneDrums::hear(const float* bands)
{
    constexpr int C = DrumNet::kWide; float x[C], y[C];
    look(layer_[0], bands, x);
    for (size_t k = 1; k < layer_.size(); ++k) {
        look(layer_[k], x, y);
        const float* w = layer_[k].w1.data();
        for (int t = 0; t < C; ++t) x[t] += layer_[k].b1[size_t(t)];
        for (int f = 0; f < C; ++f, w += C) { const float v = y[f]; for (int t = 0; t < C; ++t) x[t] += v * w[t]; }
    }
    std::array<float, 6> o; for (int t = 0; t < 6; ++t) { float s = lastB_[size_t(t)]; for (int f = 0; f < C; ++f) s += (x[f] < 0 ? 0.01f * x[f] : x[f]) * lastW_[size_t(f * 6 + t)]; o[size_t(t)] = s; }
    return o;
}

// Two, taught with other songs: where one errs the other seldom does.
std::array<float, 6> Drums::hear(const float* bands) { const auto a = one_.hear(bands), b = two_.hear(bands); std::array<float, 6> o; for (size_t k = 0; k < 6; ++k) o[k] = 1 / (1 + std::exp(-0.5f * (a[k] + b[k]))); return o; }
