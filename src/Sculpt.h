#pragma once
#include <array>
#include <cstdint>
#include <vector>

// Sculptures made of cloud, worked out by code: how far every point of a block of space is from the surface, where light reaches it, how it frays.
// The phoenix flies past six of them (after the covers of ILLENIUM's albums, as the show has them). shaders/ph_cloud.frag walks through the block and draws it.
// Each stands about one unit high round the origin: x to the right, y up, z towards the one who looks.
struct Sculpt {
    enum Which { Tree, Gate, Angel, Hood, Relief, Pair, Walker, Sitter, Many }; // Walker looks up at the tree, Sitter watches the gate: both are much nearer than those (with())
    int n[3] = {};               // points across, up, deep
    float lo[3] = {}, hi[3] = {}; // the block's corners
    std::vector<uint16_t> away;  // half floats: how far from the surface, below 0 inside
    int m[3] = {};               // the light's own, coarser block
    std::vector<uint8_t> light;  // four numbers: the cool light, the warm light, how much it shines by itself, how much it frays
    struct Wisp { float a[4], b[4], c[4], d[4], e[4], f[4], g[4], h[4], i[4]; }; // a thread of cloud, see ph_wisp.vert
    std::vector<Wisp> wisp;      // the first `behind` of them are drawn before the cloud
    int behind = 0;
    static Sculpt make(int which, float points = 14e6f); // Body::load before

    static const char* name(int which);
    static int with(int which) { return which == Tree ? Walker : which == Gate ? Sitter : -1; } // who is seen together with it
    static const float* lights(int which); // which way the cool and the warm one stand, x y z each
};
