#pragma once
#include "Vec.h"
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

// A human body to dress and to sculpt from: a woman and a man standing with their arms out (egg/phoenix/body.bin, packed by tools/phoenixfit/body.py from
// MakeHuman's base mesh, CC0), with the bones that move them. What the show has - how they stand, hair, clothes, wings - is made from here by Sculpt and Dawn.
// x to the right, y up, z towards the one who looks; it faces us. L is its own left side: the right one in the picture.
class Body {
public:
    enum Kind : uint8_t { Skin, Eye, Suit };
    struct Mesh {
        std::vector<V> at, rest, out;       // where a corner is, where it was before the body moved (decimetres), which way it faces
        std::vector<uint8_t> kind, bone;    // the bone that moves it most
        std::vector<uint32_t> tri;
        void faces();                       // works `out` out again
        void add(const Mesh& other);
        void swell(const std::function<float(V rest, int bone)>& much, float scale); // outwards, in decimetres of the resting body
        void keep(const std::function<bool(V rest, int bone)>& those);                // only the faces whose corners are all wanted
        void close();                       // a lid over every hole
    };
    static bool load(const std::string& file); // once, before the others
    static const Body& get(bool man);
    static Body longer(bool man, float legs, float arms = 1); // the same with longer legs, as drawn heroes have them
    static float plain(float y, float legs);   // where a height of the longer one was before
    static int bone(const char* name);

    class Pose {
    public:
        Pose(bool man, V pelvis, float scale);              // the pelvis' place, and how long a decimetre is
        Pose(const Body& body, V pelvis, float scale);
        void turn(const char* bone, float pitch, float yaw, float roll); // degrees against the bone above it: bows towards us, looks to our right, leans to our left
        void spine(float pitch, float yaw, float roll);     // shared by its five parts
        void neck(float pitch, float yaw, float roll);      // by the neck and the head
        void arm(char side, V wrist, V elbow);              // the wrist's place; the elbow turns towards the other one
        void leg(char side, V ankle, V knee);
        void hand(char side, V along, V palm, float curl, float spread = 0, float thumb = 0); // where the fingers point, where the palm looks
        void foot(char side, V along, V sole, float toes = 0);
        V joint(const char* bone) const;
        V place(const char* bone, V rest) const;            // where something that goes with a bone is now
        Turn way(const char* bone) const;
        Mesh mesh(bool suit = false) const;                 // the body with its eyes, or the close suit over it
        const Body& body;
        float scale;
    private:
        void settle();
        std::vector<Turn> own_, all_;
        std::vector<V> at_;
        void face(int bone, Turn world);
        void limb(int upper, int upper2, int lower, int lower2, int end, V to, V pole, V front);
    };
    std::vector<V> head, tail;
private:
    std::vector<V> rest_;
};
