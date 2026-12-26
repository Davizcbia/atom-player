#pragma once
#include <array>
#include <cstdint>
#include <vector>

// The phoenix itself, built by code when the program starts: its feathers one by one, and the solid parts (beak, eyes, body, legs, claws).
// Only its shape at rest. How it moves is in shaders/ph_pose.glsl (wings, neck, tail, legs), how it is lit in ph_feather.frag and ph_skin.frag;
// nothing here knows about the show, so another scene can use the same bird.
// Half its span is 1. In its own axes: x to its right wing, y up, z forward; the shoulders are at z = .062.
class Bird {
public:
    // One feather. On a wing: a = side, where on the wing's bone, how far behind it, what; b = fanned out (radians), off the surface, curl, length;
    // c = which face, 0 by the body .. 1 outermost, share of the wing's fire, half its width.
    // Anywhere else: a = where, what; b = direction, length; c = up, half its width. d = seed, shade, heat, how pointed.
    struct Feather { float a[4], b[4], c[4], d[4]; };
    // The solid parts: where, which way it faces, uv (the head's: along from the beak's tip, up; both in head lengths), what, which bone.
    struct Skin { float p[3], n[3], uv[2], kind, bone; };
    enum What { Flight = 0, Covert = 1, Edge = 2, Alula = 3, Body = 10, Rump = 11, Stalk = 12, Fan = 13, Head = 14, Neck = 15, Leg = 16, Bristle = 17 };
    enum Part { Horn = 0, Cere = 1, Eyeball = 2, Hide = 3, Scaly = 4, Claw = 5 };

    void make();
    const std::vector<Feather>& feathers() const { return feather_; } // the long ones first
    int longOnes() const { return long_; }                            // these are drawn in more pieces
    const std::vector<Skin>& skin() const { return skin_; }
    const std::vector<uint32_t>& index() const { return index_; }
    static constexpr float kHeadLong = 0.090f;                        // from the beak's tip to the back of the head
    static std::array<float, 3> headAt(float along, float up, float aside); // a point of the head (head lengths) in the bird's axes
    static std::array<float, 3> eye(float side) { return headAt(.726f, .060f, side * .212f); }

private:
    void wings();
    void body();
    void head();
    void legs();
    std::vector<Feather> feather_;
    std::vector<Skin> skin_;
    std::vector<uint32_t> index_;
    int long_ = 0;
};
