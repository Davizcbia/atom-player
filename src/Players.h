#pragma once
#include <QString>
#include <string>

// The music programs Atom Player follows (the user's wish of 2026-12-20: all the common ones, not only Apple Music). Only
// these: never a browser, never the whole computer. One at a time: the one that sounds.
struct Player {
    const wchar_t* exe;   // the program's file, small letters
    const char* name;     // as people call it
    const char* app;      // part of the id it gives Windows' media controls; empty: it gives none
    int order;            // what its window title says while it plays: 0 "song - artist", 1 "artist - song", -1 nothing useful
};
const Player* playerOfExe(const std::wstring& exe);  // null: not a music program
const Player* playerOfApp(const QString& appId);     // by the id in the media controls
// "song - artist" and the like, as the program writes it into its window title; false when it says nothing about a song.
bool songFromTitle(const Player& p, QString title, QString* song, QString* artist);
QString simplifiedChinese(const QString& s);           // 陳奕迅 -> 陈奕迅 (Windows does it), for comparing names
