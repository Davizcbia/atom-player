#pragma once
#include "Signs.h"
#include <QQuaternion>
#include <QVector3D>
#include <vector>

// Screens that show the song (its cover, title, artist, mark), and rocks that float between them, after the
// "Fractures" part of ILLENIUM's Sphere show: one large screen drifts up through a dark room; a whole wall of screens
// rises; it breaks up into columns that slide past each other; and then every beat lights other screens.
// No two neighbours are of one size or show the same. This file only says where everything is; Solid.cpp draws it.
struct Screen {
    float angle, y, halfW, halfH;    // on a cylinder around the viewer
    float radius, roll, level, kind; // kind: see screen.frag
    float u, v, halfU, halfV;        // which part of the cover or of the sheet of signs
    float white, colors, seed, move; // white: a screen that flares up; move: how far a running line has run
    float u0, v0, u1, v1;            // a sign: where it ends on the sheet
};
struct Rock {
    float at[3], size;
    float turn[4];
    float shape[3], seed;
};
constexpr int kRockForms = 5;
constexpr int kMostScreens = 700;

class Wall {
public:
    void begin(bool withDrop); // the place has just come
    void drop();
    void setSigns(const std::vector<Sign>& signs);
    void setSubject(float u, float v, float half) { su_ = u; sv_ = v; sh_ = half; } // where on the cover it is
    // hit, bass, loud: 0 .. 1. cuts: hard changes with the beat, else soft ones. bright: 0 in the breath before a drop.
    void step(double dt, float hit, float bass, float loud, bool cuts, float bright);

    std::vector<Screen> screens;
    std::vector<Rock> rocks[kRockForms];
    float haze = 0, beam = 0, flare = 0; // light from below, a shaft of it in the middle, a flash of the whole room

private:
    enum Part { One, Rise, Full, Split };
    // Something a screen can show. aspect 0: fits any screen.
    struct Content { int sign = -1, view = 0, kind = 0, family = 0; float aspect = 0, weight = 1; };
    struct Item { float x, y, w, h; int id, content = -1, phase; float now = 99; }; // half sizes; now: where it was last seen
    struct Column { float at, half, tall, start; std::vector<Item> items; };
    void to(Part p) { part_ = p; since_ = 0; }
    void build();
    void pickFor(size_t column, size_t item);
    float chance();
    void show(const Content& c, int id, float angle, float y, float halfW, float halfH, float radius, float roll, float level, float white);
    std::vector<Sign> signs_;
    std::vector<Content> contents_;
    std::vector<int> used_;
    std::vector<Column> columns_;
    quint32 dice_ = 777;
    struct Stone { QVector3D at, way, axis; float turn, speed, size; QVector3D shape; float seed; int form; };
    std::vector<Stone> stones_;
    Part part_ = One;
    double t_ = 0, since_ = 0, sinceHit_ = 9, sinceFlare_ = 9;
    int beat_ = 0, beside_[2] = {-1, -1};
    bool cuts_ = true;
    float split_ = 0, slide_ = 0, rise_ = 0, oneUp_ = 0, push_ = 0, bass_ = 0, strong_ = 0;
    float su_ = 0.5f, sv_ = 0.45f, sh_ = 0.28f;
};
