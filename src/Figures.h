#pragma once
#include <cstdint>
#include <vector>

// The people of the beginning, as surfaces to draw (dw_body.vert): the two who hold each other - one in white, one in black leather - and the one who is
// made of light. Posed and dressed here from Body; what is finer than a finger's breadth - seams, folds, ribs, hair - is drawn by dw_body.frag from the place
// on the resting body that every corner remembers.
class Figures {
public:
    enum Stuff { Skin, DarkSkin, Eye, Hair, DarkHair, Top, Trousers, WhiteLeather, Leather, Sleeve, Metal, Glow, GlowHair, GlowEye }; // what it is made of
    struct Corner { float at[3], open, out[3], stuff, rest[3], own; }; // in its own heights, y up from its middle; how much of the sky it sees; decimetres of the resting body, how much of the light from the right reaches it. On the one of light: open - across the lines that run over it, own - along them
    struct Mesh { std::vector<Corner> corner, before; std::vector<uint32_t> index; }; // before: the same corners as she stood at first (light)
    static Mesh couple();
    static Mesh light();
};
