#pragma once
#include <QByteArray>
#include <QImage>
#include <QString>
#include <QStringList>

// What the music program says is playing (Players.h), from Windows' media controls; for one that says nothing there, from its
// window title (then without a picture). Read only.
// After a change the name comes first and the picture a little later, so whoever asks must go on asking (Window::followSong).
struct Song {
    QString title, artist, genre;
    QByteArray picture;   // the file as it came; empty: none, or it could not be read this time
    bool playing = false;
    bool late = false;    // the player did not answer in time: what is here is not all of it
    QString from;         // which program
    bool byTitle = false; // read from its window title: there will be no picture
    double position = -1; // how far into the song, seconds, as the player tells Windows (-1: it does not tell)
    double length = 0;
    QString key() const { return title + '\n' + artist; }
};
Song currentSong();
QImage coverOf(const Song& s);                     // null: none, or only the note Apple Music puts where there is none
QImage writtenCover(const QString& title, const QString& artist); // for a song that has none: its name
QImage writtenMark(const QStringList& lines);        // the same for an artist without a mark: white letters, nothing around them
