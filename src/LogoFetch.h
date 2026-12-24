#pragma once
#include <QByteArray>
#include <QString>
#include <QStringList>

// The artist's own marks, looked up on the net (the only other thing asked for is a missing cover, below) (the user agreed on
// 2026-12-18 and 2026-12-19; free places only, no account). All of these are asked, for an artist has often two marks, the
// name and an emblem: TheAudioDB, Wikipedia and its picture library, Monstercat's wiki, the artist's own site (its
// address comes from MusicBrainz; where that knows none, the usual ones are tried and must lead to the artist's known pages).
// They are sent the artist's name, nothing else; the artist's site is simply opened, as a browser would (no cookies).
// What is found is cut out, made small and kept as <name>.png, <name>~2.png ... in the logos folder; that everything was
// asked is kept 30 days as <name>.seen, or <name>.none if there was nothing.
// Fetched pictures carry a "Source" note inside. All of them together stay under 30 MB; the user's own are never removed.

QStringList artistsOf(const QString& artist); // "A & B feat. C": the whole, then each of them
QStringList peopleOf(const QString& artist, const QString& title); // each of them, whoever remixed it, the guests; four at most
QString plainName(const QString& artist);     // as a file name: letters and digits, lower case
QString logosFolder();
QStringList logosOf(const QString& who);      // the pictures that are there for one artist
bool logosAsked(const QString& who);          // nothing more to find out for now
// Blocks for some seconds; has its own event loop, so any thread may call it. quick: only where asking is cheap.
int fetchLogos(const QString& who, QString* note = nullptr, bool quick = false); // how many new ones
bool logoIsFetched(const QString& file); // by this program, not put there by the user
void logoWasUsed(const QString& file);   // keeps it from being the first to go when the folder is full

// The cover of a song whose program shows none (the user agreed on 2026-12-20): Apple's shop search, then Deezer's, both free
// and without an account. They are sent the song's name and artist, nothing else. Only a result with the same name and artist is
// taken. Kept in memory for this run, never on the disk. Blocks for some seconds; empty: none.
QByteArray fetchCover(const QString& title, const QString& artist, QString* note = nullptr);
