// For tests of Players.h: a window titled like a music program's, and a sound session that plays silence, so Atom Player
// takes it for that program playing. Copy it under the program's name (cloudmusic.exe, ...). Off the screen, never takes focus.
//   titlefake "song - artist - 网易云音乐" [seconds]
#include <windows.h>
#include <mmsystem.h>
#include <cstdlib>
#include <vector>
int wmain(int n, wchar_t** v)
{
    const wchar_t* title = n > 1 ? v[1] : L"Song - Artist";
    const int seconds = n > 2 ? _wtoi(v[2]) : 30;
    WNDCLASSW c{}; c.lpfnWndProc = DefWindowProcW; c.hInstance = GetModuleHandleW(nullptr); c.lpszClassName = L"titlefake";
    RegisterClassW(&c);
    HWND w = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, c.lpszClassName, title, WS_POPUP, -32000, -32000, 200, 100, nullptr, nullptr, c.hInstance, nullptr);
    ShowWindow(w, SW_SHOWNOACTIVATE);
    WAVEFORMATEX f{WAVE_FORMAT_PCM, 2, 48000, 48000 * 4, 4, 16, 0};
    HWAVEOUT out{};
    if (waveOutOpen(&out, WAVE_MAPPER, &f, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) return 1;
    std::vector<char> quiet(48000 * 4, 0);  // one second of nothing
    WAVEHDR h[2]{};
    for (auto& x : h) { x.lpData = quiet.data(); x.dwBufferLength = DWORD(quiet.size()); waveOutPrepareHeader(out, &x, sizeof x); waveOutWrite(out, &x, sizeof x); }
    const DWORD end = GetTickCount() + seconds * 1000;
    while (GetTickCount() < end) {
        MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
        for (auto& x : h) if (x.dwFlags & WHDR_DONE) waveOutWrite(out, &x, sizeof x);
        Sleep(50);
    }
    waveOutReset(out);
    waveOutClose(out);
    return 0;
}
