#pragma once
#include <QImage>
#include <QString>
#include <QStringList>
#include <vector>

// The lettering on a cover: the artist's name or the title as it is drawn there.
// Strokes are found in every colour channel (what keeps its shape over several thresholds), put into lines, and read by
// Windows' own text recognition (on this computer, nothing is sent). What is read is compared with the artist and the title:
// so a picture frame is no lettering, and a title half hidden by the figure is known to be incomplete: it is then set anew.
struct Lettering {
    std::vector<uchar> mask; // 1 where a letter is
    int w = 0, h = 0;
    QString text, note;      // what was read; how it was found
    bool found() const { return w > 0; }
};
Lettering readLettering(const QImage& cover, const QStringList& artists, const QStringList& titles, const QString& dump = {});
