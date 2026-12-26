// Tells Windows it plays some songs, the way players really do it: the name first, the cover later, or a note, or none.
// For testing how Atom Player follows. No sound, nothing to see. AMPlayerFake.exe <folder with a.png b.png note.png>
// AMPlayerFake.exe <folder> song <wav> <from> <lie ms> <seconds> [title] [artist] [length s]: plays the wav (the easter egg's song, cut at `from` s), and tells
// Windows where in the song it is, `lie` ms off on purpose: for testing how the easter egg keeps to the music.
#include <QFile>
#include <QGuiApplication>
#include <QTimer>
#include <QWindow>
#include <windows.h>
#include <mmsystem.h>
#include <SystemMediaTransportControlsInterop.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.Storage.Streams.h>
#include <algorithm>
#include <vector>
#include <chrono>
#include <cstdio>
namespace M = winrt::Windows::Media;
using namespace winrt::Windows::Storage;

using namespace std::chrono;

int main(int n, char** v)
{
    QGuiApplication app(n, v);
    QWindow w; // never shown
    w.create();
    const auto factory = winrt::get_activation_factory<M::SystemMediaTransportControls, ISystemMediaTransportControlsInterop>();
    M::SystemMediaTransportControls c{nullptr};
    winrt::check_hresult(factory->GetForWindow(HWND(w.winId()), winrt::guid_of<M::SystemMediaTransportControls>(), winrt::put_abi(c)));
    c.IsEnabled(true); c.IsPlayEnabled(true); c.IsPauseEnabled(true);
    const QString dir = app.arguments().value(1);
    auto tell = [&](const wchar_t* title, const wchar_t* artist, const char* file, bool playing) {
        const auto u = c.DisplayUpdater();
        u.ClearAll();
        u.Type(M::MediaPlaybackType::Music);
        u.MusicProperties().Title(title);
        u.MusicProperties().Artist(artist);
        if (file) {
            QFile f(dir + '/' + QLatin1String(file));
            f.open(QIODevice::ReadOnly);
            const QByteArray b = f.readAll();
            Streams::InMemoryRandomAccessStream s;
            Streams::DataWriter out(s);
            out.WriteBytes(winrt::array_view<const uint8_t>(reinterpret_cast<const uint8_t*>(b.constData()), uint32_t(b.size())));
            out.StoreAsync();
            Sleep(50);
            out.DetachStream();
            u.Thumbnail(Streams::RandomAccessStreamReference::CreateFromStream(s));
        }
        c.PlaybackStatus(playing ? M::MediaPlaybackStatus::Playing : M::MediaPlaybackStatus::Paused);
        u.Update();
        std::printf("told: %ls, %s\n", title, file ? file : "no cover"); std::fflush(stdout);
    };
    auto at = [&](int ms, auto what) { QTimer::singleShot(ms, &app, what); };
    if (app.arguments().value(2) == QLatin1String("song")) {
        using namespace std::chrono;
        const QStringList a = app.arguments();
        static std::wstring wav = a.value(3).toStdWString();
        const double from = a.value(4).toDouble(), lie = a.value(5).toDouble() / 1000;
        const int length = a.value(6).toInt(), whole = a.size() > 9 ? a[9].toInt() : 222;
        static const std::wstring title = (a.size() > 7 ? a[7] : QStringLiteral("I'll Come Runnin")).toStdWString(), artist = (a.size() > 8 ? a[8] : QStringLiteral("ILLENIUM, MAKO & Zeds Dead")).toStdWString();
        static auto start = steady_clock::now();
        const bool silent = a.value(5) == QLatin1String("x"); // tells no position at all, as some players
        auto line = [&c, from, lie, silent, whole] {
            if (silent) return;
            const double pos = from + duration<double>(steady_clock::now() - start).count() + lie;
            M::SystemMediaTransportControlsTimelineProperties t;
            t.StartTime(seconds(0)); t.EndTime(seconds(whole)); t.MinSeekTime(seconds(0)); t.MaxSeekTime(seconds(whole));
            t.Position(duration_cast<winrt::Windows::Foundation::TimeSpan>(duration<double>(pos)));
            c.UpdateTimelineProperties(t);
            std::printf("position %.3f\n", pos); std::fflush(stdout);
        };
        at(0, [&, line] {
            tell(title.c_str(), artist.c_str(), "a.png", true);
            PlaySoundW(wav.c_str(), nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
            start = steady_clock::now();
            line();
        });
        QTimer every;
        QObject::connect(&every, &QTimer::timeout, line);
        every.start(2000); // players tell it only now and then
        at(length * 1000, [&] { PlaySoundW(nullptr, nullptr, 0); app.quit(); });
        return app.exec();
    }
    // AMPlayerFake.exe <folder> skip <song as 48 kHz mono float32> <told|untold|wrong> <volume> <title> <artist> <length s> <from:seconds,from:seconds...>:
    // plays those pieces one after another, as somebody who skips about; told: says where it is, wrong: 5 s off, untold: nothing. Writes when it skipped.
    if (app.arguments().value(2) == QLatin1String("skip")) {
        const QStringList a = app.arguments();
        static QByteArray song;
        QFile f(a.value(3)); f.open(QIODevice::ReadOnly); song = f.readAll();
        const QString how = a.value(4);
        const float loud = a.value(5).toFloat();
        const int whole = a.value(8).toInt();
        static std::wstring title, artist; title = a.value(6).toStdWString(); artist = a.value(7).toStdWString();
        tell(title.c_str(), artist.c_str(), "a.png", true);
        HWAVEOUT out; WAVEFORMATEX w{3 /* float: may be all but silent */, 1, 48000, 192000, 4, 32, 0};
        waveOutOpen(&out, WAVE_MAPPER, &w, 0, 0, CALLBACK_NULL);
        const auto now = [] { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); };
        for (const QString& piece : a.value(9).split(',')) {
            const double from = piece.section(':', 0, 0).toDouble(), lasts = piece.section(':', 1).toDouble();
            waveOutReset(out);
            std::vector<float> pcm(size_t(lasts * 48000));
            const float* x = reinterpret_cast<const float*>(song.constData()) + qint64(from * 48000);
            for (size_t k = 0; k < pcm.size(); ++k) pcm[k] = x[k] * loud;
            WAVEHDR h{}; h.lpData = LPSTR(pcm.data()); h.dwBufferLength = DWORD(pcm.size() * 4);
            waveOutPrepareHeader(out, &h, sizeof h); waveOutWrite(out, &h, sizeof h);
            const double start = now();
            std::printf("skip %.4f %.3f\n", start, from); std::fflush(stdout);
            while (now() - start < lasts) {
                if (how != QLatin1String("untold")) {
                    M::SystemMediaTransportControlsTimelineProperties t;
                    t.StartTime(seconds(0)); t.EndTime(seconds(whole)); t.MinSeekTime(seconds(0)); t.MaxSeekTime(seconds(whole));
                    t.Position(duration_cast<winrt::Windows::Foundation::TimeSpan>(duration<double>(from + now() - start + (how == QLatin1String("wrong") ? 5 : 0))));
                    c.UpdateTimelineProperties(t);
                }
                for (int k = 0; k < 20 && now() - start < lasts; ++k) { app.processEvents(); Sleep(50); }
            }
            waveOutReset(out); waveOutUnprepareHeader(out, &h, sizeof h);
        }
        return 0;
    }
    if (app.arguments().value(2) == QLatin1String("egg")) { // the easter egg's song, 30 s into it, with where it is; then another
        using namespace std::chrono;
        auto line = [&](double pos) {
            M::SystemMediaTransportControlsTimelineProperties t;
            t.StartTime(seconds(0)); t.EndTime(seconds(214)); t.MinSeekTime(seconds(0)); t.MaxSeekTime(seconds(214));
            t.Position(duration_cast<winrt::Windows::Foundation::TimeSpan>(duration<double>(pos)));
            c.UpdateTimelineProperties(t);
        };
        at(0, [&] { tell(L"I\u2019ll Come Running", L"ILLENIUM, Zeds Dead & Mako", "a.png", true); line(30); });
        at(10000, [&] { line(40); });
        at(20000, [&] { line(95); }); // and on, as if one had moved it
        at(30000, [&] { tell(L"Other Song", L"Tester B", "b.png", true); });
        at(40000, [&] { app.quit(); });
        return app.exec();
    }
    at(0, [&] { tell(L"Not Playing", L"", "note.png", false); });
    at(4000, [&] { tell(L"One", L"Tester A", "a.png", true); });
    at(12000, [&] { tell(L"Two", L"Tester B", "a.png", true); });      // still the cover of the last song ...
    at(16000, [&] { tell(L"Two", L"Tester B", "b.png", true); });      // ... and four seconds later its own
    at(22000, [&] { tell(L"Three", L"Tester C", "note.png", true); }); // a note first
    at(25000, [&] { tell(L"Three", L"Tester C", "a.png", true); });
    at(32000, [&] { tell(L"Nothing to See", L"Tester D", "note.png", true); }); // and one that has none
    at(44000, [&] { tell(L"Same Album", L"Tester D", "b.png", true); });
    at(50000, [&] { tell(L"Same Album Two", L"Tester D", "b.png", true); });
    at(57000, [&] { tell(L"Not Playing", L"", "note.png", false); });
    at(60000, [&] { tell(L"Last", L"Tester E", "a.png", true); });
    at(66000, [&] { app.quit(); });
    return app.exec();
}
