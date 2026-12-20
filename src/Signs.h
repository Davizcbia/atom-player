#pragma once
#include <QByteArray>
#include <QImage>
#include <QString>
#include <vector>

// The title, the artist and the artist's mark, set in many ways, for the screens of Wall.h. All of them lie on one
// sheet: two bytes for each place, how much of the first and of the second colour there is.
constexpr int kSheet = 2560;
struct Sign {
    enum What { Title, Word, Artist, Card, Mark, Ticker };
    What what = Title;
    int way = 0;                  // another number for another way of setting the same thing
    float aspect = 1;             // width / height
    float u0 = 0, v0 = 0, u1 = 0, v1 = 0; // where on the sheet
    bool thin = false;            // only an outline
};
struct Signs {
    QByteArray sheet; // kSheet x kSheet x 2, or empty
    std::vector<Sign> list;
};
// artist: as the player names it ("artist — album" for Apple Music). marks: white where they are.
Signs makeSigns(const QString& title, const QString& artist, const std::vector<QImage>& marks);
