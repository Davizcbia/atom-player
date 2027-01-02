#include "Grid.h"
#include <onnxruntime_cxx_api.h>
#include <windows.h>
#undef near
#undef far
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>

namespace {
constexpr double kPi = 3.14159265358979323846, kRatio = 48000.0 / 22050.0;
constexpr int kSize = 1024, kHop = 441, kHalf = 40; // taps to each side
void fft(std::vector<std::complex<float>>& a)
{
    const size_t n = a.size();
    static thread_local std::vector<std::complex<float>> turn;
    if (turn.size() != n / 2) { turn.resize(n / 2); for (size_t k = 0; k < n / 2; ++k) turn[k] = std::polar(1.f, float(-2 * kPi * double(k) / double(n))); }
    for (size_t i = 1, j = 0; i < n; ++i) { size_t b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap(a[i], a[j]); }
    for (size_t len = 2; len <= n; len <<= 1) for (size_t i = 0; i < n; i += len) for (size_t k = 0; k < len / 2; ++k) { const auto u = a[i + k], v = a[i + k + len / 2] * turn[k * (n / len)]; a[i + k] = u + v; a[i + k + len / 2] = u - v; }
}
double melOf(double hz) { return hz < 1000 ? hz * 3 / 200 : 15 + std::log(hz / 1000) * 27 / std::log(6.4); }
double hzOf(double mel) { return mel < 15 ? mel * 200 / 3 : 1000 * std::exp((mel - 15) * std::log(6.4) / 27); }
}

struct Grid::Net {
    Ort::Env env{ORT_LOGGING_LEVEL_ERROR, "grid"};
    std::unique_ptr<Ort::Session> session;
};

Grid::Grid()
{
    window_.resize(kSize); for (int i = 0; i < kSize; ++i) window_[size_t(i)] = float(0.5 - 0.5 * std::cos(2 * kPi * i / kSize));
    filter_.assign(size_t(kBands) * (kSize / 2 + 1), 0.f);
    const double a = melOf(30), b = melOf(11000);
    for (int m = 0; m < kBands; ++m) { const double f0 = hzOf(a + (b - a) * m / (kBands + 1)), f1 = hzOf(a + (b - a) * (m + 1) / (kBands + 1)), f2 = hzOf(a + (b - a) * (m + 2) / (kBands + 1)); for (int k = 0; k <= kSize / 2; ++k) { const double f = k * 22050.0 / kSize; filter_[size_t(m) * (kSize / 2 + 1) + size_t(k)] = float(std::max(0.0, std::min((f - f0) / (f1 - f0), (f2 - f) / (f2 - f1)))); } }
    mel_.assign(size_t(kKeep) * kBands, 0.f);
    reset();
}
Grid::~Grid()
{
    { std::scoped_lock hold(lock_); quit_ = true; }
    wake_.notify_all();
    if (thread_.joinable()) thread_.join();
}
bool Grid::open(const std::wstring& model)
{
    if (net_) return true;
    try {
        auto n = std::make_unique<Net>();
        Ort::SessionOptions so;
        so.SetIntraOpNumThreads(1); so.SetInterOpNumThreads(1);
        so.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
        n->session = std::make_unique<Ort::Session>(n->env, model.c_str(), so);
        net_ = std::move(n);
    } catch (const std::exception&) { return false; }
    thread_ = std::thread([this] { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST); work(); });
    return true;
}
void Grid::reset()
{
    in_.assign(size_t(kHalf) * 2 + 2, 0.f); inAt_ = -(long long)in_.size();
    low_.assign(kSize / 2, 0.f); lowAt_ = -kSize / 2;
    frames_ = 0; ranAt_ = 0; turn_ = 0;
    std::scoped_lock hold(lock_);
    fresh_ = due_ = false;
}

void Grid::feed(const float* mono, int frames)
{
    in_.insert(in_.end(), mono, mono + frames);
    // to 22.05 kHz: a windowed sinc, its steps worked out once for every 64th of a sample
    constexpr int kFine = 64;
    if (taps_.empty()) { taps_.resize(size_t(kFine + 1) * 2 * kHalf); for (int p = 0; p <= kFine; ++p) for (int k = 0; k < 2 * kHalf; ++k) { const double x = k - kHalf + 1 - double(p) / kFine, c = 10600.0 / 24000, s = std::abs(x) < 1e-9 ? c : std::sin(kPi * x * c) / (kPi * x); taps_[size_t(p) * 2 * kHalf + size_t(k)] = float(s * (0.5 + 0.5 * std::cos(kPi * std::clamp(x / kHalf, -1.0, 1.0)))); } }
    for (;;) {
        const double at = double(lowAt_ + (long long)low_.size()) * kRatio; const long long i = (long long)std::floor(at);
        if (i + kHalf + 1 >= inAt_ + (long long)in_.size()) break;
        const double part = (at - double(i)) * kFine; const int p = int(part); const float t = float(part - p);
        const float* a = &taps_[size_t(p) * 2 * kHalf], * b = a + 2 * kHalf; const long long from = i - kHalf + 1 - inAt_;
        float s = 0; if (from >= 0) for (int k = 0; k < 2 * kHalf; ++k) s += in_[size_t(from + k)] * (a[k] + (b[k] - a[k]) * t);
        low_.push_back(s);
    }
    const long long need = (long long)(double(lowAt_ + (long long)low_.size()) * kRatio) - kHalf - 2; if (need - inAt_ > 48000) { in_.erase(in_.begin(), in_.begin() + (need - inAt_)); inAt_ = need; }
    while (frames_ * kHop + kSize / 2 <= lowAt_ + (long long)low_.size()) frame();
    if (const long long old = frames_ * kHop - kSize / 2 - lowAt_; old > 22050) { low_.erase(low_.begin(), low_.begin() + old); lowAt_ += old; }
    const int every = turn_ < 4 ? 75 : 110; // a second and a half at first, then a little over two
    if (net_ && frames_ >= 200 && frames_ - ranAt_ >= every) {
        std::scoped_lock hold(lock_);
        if (!due_) {
            ranAt_ = frames_; ++turn_;
            jobN_ = int(std::min<long long>(frames_, kKeep)); job_.resize(size_t(jobN_) * kBands);
            for (int k = 0; k < jobN_; ++k) std::copy_n(&mel_[size_t((frames_ - jobN_ + k) % kKeep) * kBands], kBands, &job_[size_t(k) * kBands]);
            jobAt_ = double(frames_ - 1) * 0.02; due_ = true; wake_.notify_one();
        }
    }
}
void Grid::frame() // one fiftieth of a second, its middle at frames_ * kHop
{
    static thread_local std::vector<std::complex<float>> x; x.assign(kSize, {});
    const long long from = frames_ * kHop - kSize / 2 - lowAt_;
    for (int i = 0; i < kSize; ++i) x[size_t(i)] = low_[size_t(from + i)] * window_[size_t(i)];
    fft(x);
    std::array<float, kSize / 2 + 1> mag; for (int k = 0; k <= kSize / 2; ++k) mag[size_t(k)] = std::abs(x[size_t(k)]) / 32.f; // as they were taught: by the root of the window's length
    float* out = &mel_[size_t(frames_ % kKeep) * kBands];
    for (int m = 0; m < kBands; ++m) { float s = 0; const float* f = &filter_[size_t(m) * mag.size()]; for (size_t k = 0; k < mag.size(); ++k) s += f[k] * mag[k]; out[m] = std::log1p(1000 * s); }
    ++frames_;
}
void Grid::work()
{
    for (;;) {
        std::vector<float> mel; int n; double at;
        { std::unique_lock hold(lock_); wake_.wait(hold, [&] { return quit_ || due_; }); if (quit_) return; mel.swap(job_); n = jobN_; at = jobAt_; }
        Say s; const bool ok = run(std::move(mel), n, at, s);
        std::scoped_lock hold(lock_);
        if (ok && due_) { say_ = s; fresh_ = true; }
        due_ = false;
    }
}
bool Grid::take(Say& out) { std::scoped_lock hold(lock_); if (!fresh_) return false; fresh_ = false; out = say_; return true; }
bool Grid::think(Say& out)
{
    const int n = int(std::min<long long>(frames_, kKeep)); std::vector<float> m(size_t(n) * kBands);
    for (int k = 0; k < n; ++k) std::copy_n(&mel_[size_t((frames_ - n + k) % kKeep) * kBands], kBands, &m[size_t(k) * kBands]);
    return n > 100 && run(std::move(m), n, double(frames_ - 1) * 0.02, out);
}
bool Grid::run(std::vector<float> mel, int n, double lastAt, Say& out)
{
    if (!net_) return false;
    // It was taught with music at full level; a player turned down, or measured through a quiet device, is brought up to that.
    float top = 0; for (float v : mel) top = std::max(top, v);
    if (top < 0.02f) return false;
    if (const float gain = std::min(3000.f, std::expm1(6.5f) / std::expm1(top)); gain > 1.5f || gain < 0.6f) for (float& v : mel) v = std::log1p(std::expm1(v) * gain);
    try {
        const int64_t shape[3] = {1, n, kBands};
        const auto mem = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
        Ort::Value in = Ort::Value::CreateTensor<float>(mem, mel.data(), mel.size(), shape, 3);
        const char* ins[] = {"mel"}; const char* outs[] = {"beats"};
        const auto got = net_->session->Run(Ort::RunOptions{nullptr}, ins, &in, 1, outs, 1);
        const float* v = got[0].GetTensorData<float>();
        std::vector<float> beat(static_cast<size_t>(n)), down(static_cast<size_t>(n));
        for (int k = 0; k < n; ++k) { beat[size_t(k)] = 1 / (1 + std::exp(-v[k * 2])); down[size_t(k)] = 1 / (1 + std::exp(-v[k * 2 + 1])); }
        out = read(beat, down, lastAt);
        return true;
    } catch (const std::exception&) { return false; }
}

// The comb of beats the likelihoods fit best, the newest counting most; then which of every four is the first of its bar.
Grid::Say Grid::read(const std::vector<float>& beat, const std::vector<float>& down, double lastAt)
{
    Say out; const int n = int(beat.size()); if (n < 150) return out;
    struct Peak { double at; float p, d; }; std::vector<Peak> peaks; // at: frames
    for (int i = 2; i < n - 2; ++i) if (beat[size_t(i)] > 0.4f && beat[size_t(i)] >= beat[size_t(i - 1)] && beat[size_t(i)] > beat[size_t(i + 1)] && beat[size_t(i)] >= beat[size_t(i - 2)] && beat[size_t(i)] > beat[size_t(i + 2)]) {
        const double a = beat[size_t(i - 1)], b = beat[size_t(i)], c = beat[size_t(i + 1)], m = a - 2 * b + c;
        peaks.push_back({i + (std::abs(m) > 1e-6 ? std::clamp(0.5 * (a - c) / m, -0.5, 0.5) : 0), beat[size_t(i)], std::max({down[size_t(i - 1)], down[size_t(i)], down[size_t(i + 1)]})});
    }
    if (peaks.size() < 5) return out;
    std::vector<double> gaps; for (size_t i = 1; i < peaks.size(); ++i) gaps.push_back(peaks[i].at - peaks[i - 1].at);
    std::vector<double> sorted = gaps; std::nth_element(sorted.begin(), sorted.begin() + std::ptrdiff_t(sorted.size() / 2), sorted.end());
    double T = sorted[sorted.size() / 2], a = peaks.back().at, best = -1;
    if (T < 12 || T > 90) return out;
    // where: from each of the last beats, the one most others agree with; then the line through those that do
    for (size_t k = peaks.size() > 8 ? peaks.size() - 8 : 0; k < peaks.size(); ++k) { double s = 0; for (const Peak& q : peaks) { const double x = (q.at - peaks[k].at) / T, off = (x - std::round(x)) * T; s += q.p * std::exp(-off * off / 6) * std::exp((q.at - n) / 250); } if (s > best) { best = s; a = peaks[k].at; } }
    for (int turn = 0; turn < 3; ++turn) {
        double w = 0, sx = 0, sy = 0, sxx = 0, sxy = 0;
        for (const Peak& q : peaks) { const double k = std::round((q.at - a) / T), off = q.at - a - k * T; if (std::abs(off) > 0.16 * T) continue; const double g = q.p * std::exp((q.at - n) / 300); w += g; sx += g * k; sy += g * q.at; sxx += g * k * k; sxy += g * k * q.at; }
        const double m = w * sxx - sx * sx; if (w <= 0 || m <= 1e-9) break;
        T = (w * sxy - sx * sy) / m; a = (sy - T * sx) / w;
    }
    double fit = 0, all = 0, lone = 0; double first[4] = {}; int seen = 0;
    const double last = a + std::floor((n - 1 - a) / T) * T; // the last beat there was
    for (double t = last; t > 0; t -= T, ++seen) { double near = 0; float d = 0; for (const Peak& q : peaks) if (std::abs(q.at - t) < 2.6) { near = std::max(near, double(q.p)); d = std::max(d, q.d); } const double g = std::exp((t - n) / 300); fit += g * near; all += g; first[seen % 4] += g * d; }
    for (const Peak& q : peaks) { const double x = (q.at - a) / T; if (std::abs(x - std::round(x)) * T > 3.5) lone += q.p * std::exp((q.at - n) / 300); }
    out.period = T * 0.02; out.at = lastAt - (n - 1 - last) * 0.02;
    out.sure = float(std::clamp((fit - 0.7 * lone) / std::max(0.5, all) * 1.15 - 0.1, 0.0, 1.0));
    int top = 0; double sum = 0; for (int k = 0; k < 4; ++k) { sum += first[k]; if (first[k] > first[top]) top = k; }
    if (sum > 0.25 * all * 0.25 && first[top] > 0.5 * sum) out.bar = top % 4; // the last beat is top beats after a first one
    return out;
}
