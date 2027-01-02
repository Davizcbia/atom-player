#pragma once
#include <array>
#include <vector>

// The network of tools/drumnet.py, one frame of Bands at a time: nine dilated convolutions one behind the other, each looking at three moments. What a layer saw is kept, nothing is worked out twice.
class OneDrums {
public:
    explicit OneDrums(int which);
    void reset();
    // how likely (the number before it is pressed into 0 .. 1): a kick, a snare, a hat began 30 ms ago; the same, 10 ms ago and less sure
    std::array<float, 6> hear(const float* bands);
private:
    template <class Net> void fill();
    struct Layer { int from = 0, to = 0, apart = 1; std::vector<float> w, b, w1, b1, was; int at = 0; }; // w: [moment][from][to]; was: what came in, round and round
    static void look(Layer& l, const float* in, float* out);
    std::vector<Layer> layer_;
    std::vector<float> lastW_, lastB_;
};

class Drums {
public:
    void reset() { one_.reset(); two_.reset(); }
    std::array<float, 6> hear(const float* bands); // how likely, 0 .. 1
private:
    OneDrums one_{0}, two_{1};
};
