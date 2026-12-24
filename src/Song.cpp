#include "Song.h"
#include "Ear.h"
#include "Players.h"
#include <windows.h>
#include <algorithm>
#include <chrono>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Storage.Streams.h>
#include <QFontMetricsF>
#include <QPainter>
#include <algorithm>
#include <chrono>
using namespace winrt;
using namespace Windows::Media::Control;

namespace {
// Never waits for ever: a player that is just changing songs may not answer at all.
template <class Op> bool done(const Op& op, int ms)
{
    if (op.wait_for(std::chrono::milliseconds(ms)) == Windows::Foundation::AsyncStatus::Completed) return true;
    op.Cancel();
    return false;
}
}

// A music program that tells Windows' media controls nothing (some versions of QQ Music, NetEase Cloud Music and Kugou): what it
// writes into its window title while it sounds. Only programs of Players.h, and only while one of them sounds.
static Song fromWindowTitle()
{
    Song out;
    for (const Sounding& s : soundingPrograms(true)) {
        const Player* p = playerOfExe(s.name);
        if (!p || p->order < 0 || !s.active) continue;
        struct Look { DWORD pid; const Player* p; Song* out; std::wstring exe; } look{DWORD(s.pid), p, &out, s.name};
        EnumWindows([](HWND w, LPARAM l) -> BOOL {
            auto* k = reinterpret_cast<Look*>(l);
            if (!IsWindowVisible(w) && !IsIconic(w)) return TRUE;
            DWORD pid = 0;
            GetWindowThreadProcessId(w, &pid);
            wchar_t name[512] = L"";
            if (!GetWindowTextW(w, name, 512)) return TRUE;
            // The window may belong to another process of the same program (they often have several).
            bool same = pid == k->pid;
            if (!same) if (HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) {
                wchar_t path[1024]; DWORD n = 1024;
                if (QueryFullProcessImageNameW(h, 0, path, &n)) { const wchar_t* f = wcsrchr(path, L'\\'); same = !_wcsicmp(f ? f + 1 : path, k->exe.c_str()); }
                CloseHandle(h);
            }
            if (!same) return TRUE;
            QString song, artist;
            if (!songFromTitle(*k->p, QString::fromWCharArray(name), &song, &artist)) return TRUE;
            k->out->title = song; k->out->artist = artist; k->out->playing = true; k->out->byTitle = true; k->out->from = QString::fromUtf8(k->p->name);
            return FALSE;
        }, reinterpret_cast<LPARAM>(&look));
        if (!out.title.isEmpty()) break;
    }
    return out;
}

Song currentSong()
{
    Song out;
    try {
        const auto asked = GlobalSystemMediaTransportControlsSessionManager::RequestAsync();
        if (!done(asked, 3000)) { out.late = true; return out; }
        GlobalSystemMediaTransportControlsSession pick{nullptr};
        for (const auto& s : asked.GetResults().GetSessions()) {
            const QString id = QString::fromStdWString(std::wstring(s.SourceAppUserModelId()));
            static const QString only = qEnvironmentVariable("ATOM_SONG"); // tests: only this program, though others play
            if (!only.isEmpty() && !id.contains(only, Qt::CaseInsensitive)) continue;
            const Player* who = playerOfApp(id);
            if (!who) continue; // a browser, a video: not followed
            const auto info = s.GetPlaybackInfo();
            const bool on = info && info.PlaybackStatus() == GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing;
            // What plays comes first; when nothing does, the official program before the own player.
            const bool official = id.contains("AppleMusic", Qt::CaseInsensitive);
            if (!pick || (on && !out.playing) || (on == out.playing && official)) { pick = s; out.playing = on; out.from = QString::fromUtf8(who->name); }
        }
        if (!pick || !out.playing) { const Song t = fromWindowTitle(); if (!t.title.isEmpty() && (!pick || t.playing)) return t; }
        if (!pick) return out;
        const auto told = pick.TryGetMediaPropertiesAsync();
        if (!done(told, 3000)) { out.late = true; return out; }
        const auto p = told.GetResults();
        if (!p) return out;
        out.title = QString::fromStdWString(std::wstring(p.Title()));
        out.artist = QString::fromStdWString(std::wstring(p.Artist()));
        try { for (const auto& g : p.Genres()) out.genre += QString::fromStdWString(std::wstring(g)) + ' '; } catch (const hresult_error&) {} // most players leave it out
        try { // where it is: as of when the player last said so, and on from there while it plays
            const auto line = pick.GetTimelineProperties();
            const double end = std::chrono::duration<double>(line.EndTime() - line.StartTime()).count();
            if (end > 1) {
                double at = std::chrono::duration<double>(line.Position() - line.StartTime()).count();
                if (out.playing) at += std::chrono::duration<double>(winrt::clock::now() - line.LastUpdatedTime()).count();
                out.position = std::clamp(at, 0.0, end);
                out.length = end;
            }
        } catch (const hresult_error&) {}
        if (!p.Thumbnail()) return out;
        out.late = true; // until it is all here
        const auto opened = p.Thumbnail().OpenReadAsync();
        if (!done(opened, 4000)) return out;
        const auto stream = opened.GetResults();
        const uint32_t size = uint32_t(std::min<uint64_t>(stream.Size(), 32u << 20));
        if (!size) return out;
        Windows::Storage::Streams::Buffer buffer(size);
        const auto reading = stream.ReadAsync(buffer, size, Windows::Storage::Streams::InputStreamOptions::None);
        if (!done(reading, 4000)) return out;
        const auto got = reading.GetResults();
        out.picture = QByteArray(reinterpret_cast<const char*>(got.data()), qsizetype(got.Length()));
        out.late = false;
    } catch (const hresult_error&) { out.late = true; }
    return out;
}

// The note: small, see-through, without any colour, most of it empty. No cover is like that.
static bool isNote(const QImage& img)
{
    if (img.width() > 400 || !img.hasAlphaChannel()) return false;
    const QImage a = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    int light = 0, clear = 0;
    for (int y = 0; y < a.height(); ++y) for (int x = 0; x < a.width(); ++x) {
        const QRgb c = reinterpret_cast<const QRgb*>(a.constScanLine(y))[x];
        if (std::max({qRed(c), qGreen(c), qBlue(c)}) - std::min({qRed(c), qGreen(c), qBlue(c)}) > 10) return false;
        light += qGreen(c) > 128;
        clear += qAlpha(c) < 40;
    }
    const double n = double(a.width()) * a.height();
    return clear > n * 0.6 && light < n * 0.35;
}

QImage coverOf(const Song& s)
{
    const QImage img = QImage::fromData(s.picture);
    return img.isNull() || isNote(img) ? QImage() : img;
}

QImage writtenCover(const QString& title, const QString& artist)
{
    QImage img(1000, 1000, QImage::Format_RGB888);
    QPainter p(&img);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    const int hue = int(qHash(artist) % 360); // each artist a colour of their own, always the same
    QRadialGradient sky(500, 420, 760);
    sky.setColorAt(0, QColor::fromHsv(hue, 190, 70));
    sky.setColorAt(1, QColor::fromHsv(hue, 220, 10));
    p.fillRect(img.rect(), sky);
    // As large as it fits, in up to four lines.
    const QString name = title.section(QStringLiteral(" ("), 0, 0).section(QStringLiteral(" ["), 0, 0).trimmed();
    QFont font(QStringLiteral("Arial Black"));
    const QRectF room(90, 180, 820, 500);
    for (int px = 260; px >= 40; px -= 6) {
        font.setPixelSize(px);
        const QFontMetricsF fm(font);
        bool fits = true;
        for (const QString& word : name.split(' ')) fits = fits && fm.horizontalAdvance(word) < room.width();
        const QRectF r = fm.boundingRect(room, Qt::AlignCenter | Qt::TextWordWrap, name);
        if ((fits || px < 50) && r.height() <= room.height() && r.width() <= room.width() + 2) break;
    }
    p.setFont(font);
    p.setPen(QColor::fromHsv((hue + 30) % 360, 90, 255));
    p.drawText(room, Qt::AlignCenter | Qt::TextWordWrap, name);
    font.setPixelSize(46);
    p.setFont(font);
    p.setPen(QColor::fromHsv((hue + 200) % 360, 120, 230));
    p.drawText(QRectF(90, 740, 820, 130), Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, artist.section(QStringLiteral(" \u2014 "), 0, 0));
    return img;
}

QImage writtenMark(const QStringList& lines)
{
    // Every line as wide as the others, within reason: a name of two words makes a block, as on a poster.
    QFont font(QStringLiteral("Arial Black"));
    font.setPixelSize(200);
    const QFontMetricsF fm(font);
    double widest = 0, tall = 0;
    for (const QString& l : lines) widest = std::max(widest, fm.horizontalAdvance(l));
    if (widest < 1) return {};
    std::vector<double> scale;
    for (const QString& l : lines) { scale.push_back(std::min(widest / std::max(1.0, fm.horizontalAdvance(l)), 1.7)); tall += 190 * scale.back(); }
    const double fit = std::min(1.0, 1400 / widest);
    QImage img(int(widest * fit) + 40, int(tall * fit) + 60, QImage::Format_ARGB32);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    p.setPen(Qt::white);
    double y = 20;
    for (int k = 0; k < lines.size(); ++k) {
        const double h = 190 * scale[k] * fit;
        font.setPixelSize(std::max(8, int(200 * scale[k] * fit)));
        p.setFont(font);
        p.drawText(QRectF(0, y, img.width(), h), Qt::AlignCenter | Qt::TextDontClip, lines[k]);
        y += h;
    }
    return img;
}
