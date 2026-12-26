#pragma once
#include <array>
#include <vector>

// How the phoenix's part begins: two who hold each other, one with a white wing and one with a dark one; ribbons of light wind round them until all is
// white; then somebody made of light stands in a ring of fire, which draws back and is the bird's eye. Here: the feathers of the two wings, and where
// everything is at a second. The bodies are made by Figures.h; the ribbons and the wings of light are drawn by dw_strand.vert alone.
class Dawn {
public:
    struct Plume { float at[4], dir[4], up[4], own[4]; }; // root, 0 white 1 dark | way, length | how far down the wing it reaches, -, -, half its width | chance, how far out on the wing, bend, row
    void make();
    const std::vector<Plume>& plumes() const { return plume_; }
    struct Now {
        std::array<double, 4> couple, light; // where in the picture seen (0..1, 0..0.5625 down), how tall, how much of it is there
        std::array<double, 5> ring;          // second, middle x and y, width from corner to corner, (free)
        double open, curl;                   // how far the wings of light are open; how much their long feathers still curl
    };
    static Now at(double t);                 // before second 0.6, in shares of the picture seen; the ring until 3.6
private:
    std::vector<Plume> plume_;
};
