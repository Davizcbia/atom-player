#pragma once
#include <condition_variable>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

// The steady beat and its bars, reckoned from the last twelve seconds by a network others have taught: "Beat This!" (Foscarin, Schlueter, Widmer, ISMIR 2024; MIT),
// the small one, in models/beat.onnx. It looks back; where the next beats fall follows from that. Only for "heard and reckoned" (Ear::pure is false); else it is not even loaded.
// The sound is turned into what the network knows (mel bands, fifty times a second) and thrown away.
class Grid {
public:
    struct Say { double period = 0, at = 0; int bar = -1; float sure = 0; }; // seconds from beat to beat; when one of them was (seconds of sound since reset); which of its bar that one is, 0 .. 3 (-1 not known)
    Grid();
    ~Grid();
    bool open(const std::wstring& model); // starts its thread; false: there is none
    bool ready() const { return bool(net_); }
    void reset();
    void feed(const float* mono, int frames); // 48 kHz
    bool take(Say& out);                      // something new was found
    static Say read(const std::vector<float>& beat, const std::vector<float>& down, double lastAt); // from likelihoods, fifty a second, the last one at lastAt
    bool think(Say& out);                     // at once, on this thread (the test)
private:
    struct Net;
    static constexpr int kBands = 128, kKeep = 600;
    void frame();
    void work();
    bool run(std::vector<float> mel, int n, double lastAt, Say& out);
    std::unique_ptr<Net> net_;
    std::vector<float> in_, low_, taps_, window_, filter_; // the last of the sound at 48 kHz; at 22.05 kHz; the filter between them; Hann; mel
    long long inAt_ = 0, lowAt_ = 0, frames_ = 0;          // the sample number of in_[0], of low_[0]; frames so far
    std::vector<float> mel_;                               // round and round, kKeep of them
    std::mutex lock_;
    std::condition_variable wake_;
    std::thread thread_;
    bool quit_ = false, due_ = false, fresh_ = false;
    long long ranAt_ = 0; int turn_ = 0;
    std::vector<float> job_; int jobN_ = 0; double jobAt_ = 0;
    Say say_;
};
