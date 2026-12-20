// Tells Windows it plays some songs, the way players really do it: the name first, the cover later, or a note, or none.
// For testing how Atom Player follows. No sound, nothing to see. AMPlayerFake.exe <folder with a.png b.png note.png>
#include <QFile>
#include <QGuiApplication>
#include <QTimer>
#include <QWindow>
#include <windows.h>
#include <SystemMediaTransportControlsInterop.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.Storage.Streams.h>
#include <cstdio>
namespace M = winrt::Windows::Media;
using namespace winrt::Windows::Storage;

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
