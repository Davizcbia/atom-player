#pragma once
#include "SongSound.h"
#include <QString>
#include <array>
#include <cstdint>

// A part of a song, as far as the picture cares.
struct Part {
    enum Kind { Quiet, Middle, Build, Loud };
    double from = 0, to = 0; // seconds of the song
    int kind = Middle;
    int alike = -1;          // loud parts that sound the same have the same number: they get the same place
    float strong = 0;        // 0 .. 1 against the song's loudest part
    bool last = false;       // the last great one
};

// What is kept of a song that was heard: the strength of its bass, mids and highs, a hundred a second, half a decibel fine. Numbers, no sound: nothing can be
// played from them. From these its parts are worked out, and by these one knows later where in it one is (Follow).
class Tune : public SongSound {
public:
    void begin(double length);
    void put(int band, int at, float v); // at: hundredths of the song
    void done(int from, int to);         // these hundredths are there
    double known() const;                // how much of the song, 0 .. 1
    double length() const { return length_; }
    bool load(const QString& file);
    bool save(const QString& file) const;
    void finish();                       // band_ is whole: ready for Follow
    std::vector<Part> parts() const;     // worked out anew
private:
    double length_ = 0;
    std::vector<uint8_t> q_[3], there_;  // there_: one for each hundredth
};

// The songs on this computer: one small file for each, in one folder; fifty megabytes at most, the one not heard for the longest goes first.
class Shelf {
public:
    static constexpr qint64 kMost = 50ll << 20;
    void setFolder(const QString& f) { folder_ = f; }
    QString fileOf(const QString& key) const;
    void tidy() const;
    void clear() const;
    struct Count { int songs = 0; qint64 bytes = 0; };
    Count count() const;
private:
    QString folder_;
};
