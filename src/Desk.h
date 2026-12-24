#pragma once
#include <QString>
#include <functional>
#include <windows.h>

// The window as the desktop's picture for a while: a child of
// the desktop between the wallpaper and the icons (Windows 11 24H2 and later: in Progman, under the icons' view; before that in
// the WorkerW behind the icons), over one screen. The person's wallpaper is not changed: when the window goes back, or the
// program ends, the desktop shows it again. A test brings a desktop of its own (ATOM_DESKTOP: its window, as a number) and
// never touches the person's.
class Desk {
public:
    ~Desk() { detach(); tray(false); }
    bool on() const { return host_ != nullptr; }
    bool test() const;
    // primary: on the main screen; otherwise on the one the window is on. False when there is no desktop to go into (note).
    bool attach(HWND w, bool primary);
    void detach(bool show = true); // show: the window comes back on the screen (not when the program ends)
    void again() { place_ = {}; look(); }
    // Four times a second while on: keeps the window over its screen. True while a full-screen or maximized window covers it.
    bool look();
    bool hostLost() const { return host_ && !IsWindow(host_); }
    QString note;
    // An icon by the clock while the window is behind the icons: a click brings it back, the menu also ends the program.
    void tray(bool show, const QString& tip = {});
    std::function<void(int)> picked; // 1 back, 2 quit
private:
    HWND find(HWND& after) const;
    HWND hwnd_ = nullptr, host_ = nullptr, after_ = nullptr, trayWin_ = nullptr;
    LONG_PTR style_ = 0, ex_ = 0;
    RECT was_{}, place_{};
    bool primary_ = false;
    HMONITOR screen_ = nullptr;
    static LRESULT CALLBACK trayProc(HWND, UINT, WPARAM, LPARAM);
};
