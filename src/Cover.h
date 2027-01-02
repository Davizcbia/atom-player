#pragma once
#include "Signs.h"
#include <QImage>
#include <QString>
#include <QVector3D>
#include <memory>
#include <vector>

class Depth;
struct DomeDress; // Dome.h

constexpr float kCameraDistance = 4.6f; // from here the particles show the cover exactly
constexpr float kFovDegrees = 30.f;
constexpr int kField = 320;
constexpr int kLogo = 128;

// The artist's mark (a wordmark or an emblem) as kLogo x kLogo points, in no order, 4 numbers each:
// x, y (its width goes from -1 to 1, y up), 1 on its outline or 0 inside; and, as a picture of kLogo x kLogo places,
// how much of each place it covers (a tenth of room on every side, the first row at the bottom): what it shades.
struct Logo {
    std::vector<float> points;
    float tall = 0.3f; // its height against its width
    bool found = false;
    QString note;
    QImage picture; // the mark as it is, white where it is (and as bright as it is), nothing around it
};
// From a picture of the mark alone: transparent around it, or one colour around it.
Logo buildLogo(const QImage& picture);
Logo buildLogo(const std::vector<uchar>& shape, int w, int h); // 1 where it is
std::vector<QImage> partsOf(const QImage& mark); // an emblem with the name under or over it: both by themselves; else the picture as it is
QImage together(const std::vector<QImage>& marks); // of several artists, for the opening; as Logo::picture has them

// A cover turned into places for the particles: 8 numbers each (x y z kind, r g b code).
// code: what it is (0 dust, 1 a shape behind the subject, 2 the subject, 3 its back, 4 its outline,
// 5 the picture behind it, over the whole window, or the world built around it) * 1024 + which way its surface faces (32 x 32 steps).
struct CoverData {
    std::vector<float> homes;
    int front = 0;          // how many make the picture itself
    float area = 4;         // of the picture, in the scene's units
    QVector3D palette[3] = {{1, 1, 1}, {1, 1, 1}, {1, 1, 1}}; // its most telling colours (linear, full strength)
    float colourful = 1;    // how much colour there is in it at all: 0 a grey one (the palette makes strong colours even of a breath of one)
    bool mark = false;      // the program's own mark: a light wind goes on over its loose ends
    int world = 0;          // the first so many particles are code 5; kind 1.25: while no world is built, they are the rest of the cover, exactly as it is
    float plain = 1;        // how bright the subject is in the whole cover, against how it is lit when it stands alone
    // The subject as a solid thing to run into, kField x kField points over the cover, 4 numbers each:
    // how far from its outline (below 0 inside; half the cover's height is 1), its front, its back, unused.
    std::vector<float> body;
    float aspect = 1;
    QVector3D centre, reach; // of the subject: its middle; half its width, its top, its foot
    std::vector<Logo> logos; // put in by main.cpp: the artists' own, shown in turn, or the lettering on the cover (Letters.h)
    Signs signs;
    std::shared_ptr<DomeDress> dress; // for the places after the Sphere shows; put in by main.cpp
    std::shared_ptr<struct DomeTurns> turns; // and whose name, which mark comes after that, in turn
    QImage picture; // the cover itself, for the place where screens show it; put in by main.cpp
    bool realDepth = false, layered = false; // layered: somebody or something clearly stands in front
    QString note;
};

// count: a multiple of 256. dump: a folder for the depth and mask as pictures (to check), or empty.
CoverData buildCover(const QImage& image, Depth* depth, int count, quint32 seed, const QString& dump = {});

// Something to show before any cover is given.
QImage placeholderCover();
