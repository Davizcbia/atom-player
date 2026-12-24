#pragma once
#include <QString>
#include <vector>

// What a song sounds like in the coarse: the strength of its bass, mids and highs, 100 a second, as Ear measures them.
// Enough to say where in the song the last seconds were, nothing to listen to.
class SongSound {
public:
    bool read(const QString& path); // tools/songbands.py
    // How far the song is from where the player says it is: the bass, mids and highs of the last seconds (live[band], oldest
    // first, 100 a second, the last one heard at position `at` by the player's clock) against the song's own, all bands
    // together. Seconds to add; *sure 0..1.
    double match(const float* const* live, int bands, int n, double at, double* sure) const;
    // For a player that does not say where it is: where in the whole song the last n hundredths were heard (the last one's
    // position, seconds). likely: where it should be (how long it has sounded); -1 not known. *sure 0..1.
    double locate(const float* const* live, int bands, int n, double likely, double* sure) const;
    double songLength() const { return band_[0].size() / 100.0; }
    bool ready() const { return !on_[0].empty(); }

protected:
    void listen(); // band_ is there: works out on_
    std::vector<float> band_[3]; // the song's bass, mids and highs, 100 a second (as Ear measures them); only bass in an old film.bin
    std::vector<double> on_[3]; // how much each rises from one to the next (log): the drums, the notes
    int bands_ = 1;
};
