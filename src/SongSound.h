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
    // How well the last n hundredths fit each place of the song (-1..1), by where the last of them would be: out[k] for from + k hundredths.
    void fits(const float* const* live, int bands, int n, int from, int to, std::vector<float>& out) const;
    double fit(const float* const* live, int bands, int n, int end) const; // of one place, exactly
    double songLength() const { return band_[0].size() / 100.0; }
    bool ready() const { return !on_[0].empty(); }

protected:
    void listen(); // band_ is there: works out on_
    std::vector<float> band_[3]; // the song's bass, mids and highs, 100 a second (as Ear measures them); only bass in an old film.bin
    std::vector<double> on_[3]; // how much each rises from one to the next (log): the drums, the notes
    int bands_ = 1;
};

// The last n hundredths of a second (oldest first), the last one heard at the moment `at`: bass, mids, highs; [p] ends p quarters of a hundredth
// earlier, so that one of the four falls on the song's own hundredths, wherever it was put to.
struct Heard { static constexpr int kMost = 600; float v[4][3][kMost]; int n = 0; double at = 0; };

// Notices when the song was put forward or back, by its sound alone. The clock goes on as it was as long as nothing better is known: a quiet
// passage that fits badly is no reason to leave it. Only when the last seconds clearly belong somewhere else, twice in a row, is it moved.
// Any thread, one at a time.
class Follow {
public:
    struct Say { bool moved = false; double at = 0, here = -1, best = -1, second = -1; int n = 0; };
    // kept: where the clock has the song at live.at; < 0 not known. Say::at: where it is then.
    Say hear(const SongSound& song, const Heard& live, double kept);
    void reset() { agree_ = 0; }
private:
    double place_ = 0, wall_ = -1;
    int agree_ = 0;
};
