#pragma once
#include <QByteArray>
#include <QImage>
#include <QString>
#include <QStringList>

// What Apple Music (or AM Player) says is playing, from Windows' media controls. Read only.
// After a change the name comes first and the picture a little later, so whoever asks must go on asking (Window::followSong).
struct Song {
    QString title, artist, genre;
    QByteArray picture;   // the file as it came; empty: none, or it could not be read this time
    bool playing = false;
    bool late = false;    // the player did not answer in time: what is here is not all of it
    QString key() const { return title + '\n' + artist; }
};
Song currentSong();
QImage coverOf(const Song& s);                     // null: none, or only the note Apple Music puts where there is none
QImage writtenCover(const QString& title, const QString& artist); // for a song that has none: its name
QImage writtenMark(const QStringList& lines);        // the same for an artist without a mark: white letters, nothing around them
