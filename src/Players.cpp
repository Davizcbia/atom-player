#include "Players.h"
#include <QRegularExpression>
#include <QStringList>
#include <cwchar>
#include <string>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace {
// Window titles are only a fallback for programs that tell Windows nothing (some versions of the Chinese ones).
const Player kAll[] = {
    {L"applemusic.exe", "Apple Music", "AppleMusic", -1},
    {L"amplibraryagent.exe", "Apple Music", "", -1},        // Apple's own service: where Apple Music's sound comes from
    {L"amplayer.exe", "AM Player", "AMPlayer", -1},
    {L"itunes.exe", "iTunes", "iTunes", -1},
    {L"spotify.exe", "Spotify", "Spotify", 1},
    {L"cloudmusic.exe", "网易云音乐", "cloudmusic", 0},
    {L"qqmusic.exe", "QQ音乐", "QQMusic", 0},
    {L"kugou.exe", "酷狗音乐", "KuGou", 1},
    {L"kwmusic.exe", "酷我音乐", "kwmusic", 0},
    {L"tidal.exe", "TIDAL", "TIDAL", -1},
    {L"amazon music.exe", "Amazon Music", "Amazon Music", -1},
    {L"deezer.exe", "Deezer", "Deezer", -1},
    {L"youtube music.exe", "YouTube Music", "youtube-music", -1},
    {L"microsoft.media.player.exe", "Media Player", "ZuneMusic", -1},
    {L"wmplayer.exe", "Windows Media Player", "MediaPlayer", 1},
    {L"foobar2000.exe", "foobar2000", "foobar2000", 1},
    {L"musicbee.exe", "MusicBee", "MusicBee", 1},
    {L"aimp.exe", "AIMP", "AIMP", 1},
    {L"winamp.exe", "Winamp", "Winamp", 1},
};
}

const Player* playerOfExe(const std::wstring& exe)
{
    for (const Player& p : kAll) if (!_wcsicmp(exe.c_str(), p.exe)) return &p;
    return nullptr;
}

const Player* playerOfApp(const QString& appId)
{
    for (const Player& p : kAll) if (*p.app && appId.contains(QLatin1String(p.app), Qt::CaseInsensitive)) return &p;
    return nullptr;
}

bool songFromTitle(const Player& p, QString t, QString* song, QString* artist)
{
    if (p.order < 0) return false;
    t = t.trimmed();
    // What the programs put around it: their own name, a number in the list, a state.
    static const QStringList tails = {QStringLiteral(" - 网易云音乐"), QStringLiteral(" - QQ音乐"), QStringLiteral(" - 酷狗音乐"), QStringLiteral(" - 酷我音乐"),
                                      QStringLiteral(" [foobar2000]"), QStringLiteral(" - foobar2000"), QStringLiteral(" - MusicBee"), QStringLiteral(" - Winamp"),
                                      QStringLiteral(" - AIMP"), QStringLiteral(" - Windows Media Player"), QStringLiteral(" - Spotify")};
    for (const QString& tail : tails) if (t.endsWith(tail, Qt::CaseInsensitive)) t.chop(tail.size());
    t.remove(QRegularExpression(QStringLiteral("^\\d+\\.\\s*")));                 // Winamp: "12. "
    t.remove(QRegularExpression(QStringLiteral("\\s*\\[(paused|stopped|暂停)\\]$"), QRegularExpression::CaseInsensitiveOption));
    const qsizetype at = t.indexOf(QLatin1String(" - "));
    if (at <= 0 || at + 3 >= t.size()) return false;                              // "Spotify Premium", "网易云音乐": nothing playing
    QString a = t.left(at).trimmed(), b = t.mid(at + 3).trimmed();
    if (p.order == 1) std::swap(a, b);
    if (a.isEmpty() || b.isEmpty()) return false;
    *song = a;
    *artist = b;
    return true;
}

// Traditional Chinese as simplified (the shops of Taiwan and Hong Kong write 陳奕迅 where the player says 陈奕迅).
QString simplifiedChinese(const QString& s)
{
    std::wstring in = s.toStdWString(), out(in.size() + 8, L'\0');
    const int n = LCMapStringEx(L"zh-CN", LCMAP_SIMPLIFIED_CHINESE, in.c_str(), int(in.size()), out.data(), int(out.size()), nullptr, nullptr, 0);
    return n > 0 ? QString::fromWCharArray(out.data(), n) : s;
}
