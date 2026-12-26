#include "Desk.h"
#include "Words.h"
#include <QCoreApplication>
#include <shellapi.h>

namespace {
constexpr UINT kTrayMsg = WM_APP + 41;
HWND testHost() { return HWND(quintptr(qEnvironmentVariable("ATOM_DESKTOP").toULongLong())); }
}

bool Desk::test() const { return qEnvironmentVariableIsSet("ATOM_DESKTOP"); }

HWND Desk::find(HWND& after) const
{
    after = nullptr;
    if (test()) { const HWND h = testHost(); after = h ? FindWindowExW(h, nullptr, L"Static", nullptr) : nullptr; return IsWindow(h) ? h : nullptr; }
    const HWND progman = FindWindowW(L"Progman", nullptr);
    if (!progman) return nullptr;
    DWORD_PTR unused = 0;
    SendMessageTimeoutW(progman, 0x052C, 0xD, 0x1, SMTO_NORMAL, 1000, &unused); // asks Explorer for the WorkerW behind the icons
    if (FindWindowExW(progman, nullptr, L"WorkerW", nullptr)) { after = FindWindowExW(progman, nullptr, L"SHELLDLL_DefView", nullptr); return progman; }
    HWND found = nullptr;
    EnumWindows([](HWND w, LPARAM l) -> BOOL {
        wchar_t cls[32]{};
        GetClassNameW(w, cls, 32);
        if (wcscmp(cls, L"WorkerW") || FindWindowExW(w, nullptr, L"SHELLDLL_DefView", nullptr)) return TRUE;
        *reinterpret_cast<HWND*>(l) = w;
        return FALSE;
    }, LPARAM(&found));
    return found;
}

bool Desk::attach(HWND w, bool primary)
{
    if (on()) return true;
    HWND after = nullptr;
    const HWND host = find(after);
    if (!host) { note = QStringLiteral("no desktop window"); return false; }
    hwnd_ = w;
    primary_ = primary;
    screen_ = primary ? MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY) : MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST);
    style_ = GetWindowLongPtrW(w, GWL_STYLE);
    ex_ = GetWindowLongPtrW(w, GWL_EXSTYLE);
    GetWindowRect(w, &was_);
    SetWindowLongPtrW(w, GWL_STYLE, (style_ & ~(WS_POPUP | WS_CAPTION | WS_THICKFRAME | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX)) | WS_CHILD | WS_CLIPSIBLINGS);
    SetWindowLongPtrW(w, GWL_EXSTYLE, (ex_ & ~WS_EX_APPWINDOW) | WS_EX_NOACTIVATE);
    if (!SetParent(w, host)) {
        note = QStringLiteral("SetParent failed (%1)").arg(GetLastError());
        SetWindowLongPtrW(w, GWL_STYLE, style_);
        SetWindowLongPtrW(w, GWL_EXSTYLE, ex_);
        hwnd_ = nullptr;
        return false;
    }
    host_ = host;
    after_ = after;
    place_ = {};
    SetWindowPos(w, after ? after : HWND_TOP, 0, 0, 0, 0, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_FRAMECHANGED);
    look();
    ShowWindow(w, SW_SHOWNA);
    note.clear();
    return true;
}

void Desk::detach(bool show)
{
    if (!host_) return;
    const HWND host = host_;
    host_ = nullptr;
    if (IsWindow(hwnd_)) {
        ShowWindow(hwnd_, SW_HIDE);
        SetParent(hwnd_, nullptr);
        SetWindowLongPtrW(hwnd_, GWL_STYLE, style_);
        SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, ex_);
        SetWindowPos(hwnd_, HWND_TOP, was_.left, was_.top, was_.right - was_.left, was_.bottom - was_.top, SWP_FRAMECHANGED | SWP_NOACTIVATE);
        if (show) ShowWindow(hwnd_, SW_SHOWNA);
    }
    // Where the window was, the desktop draws its own picture again.
    if (IsWindow(host)) RedrawWindow(host, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

bool Desk::look()
{
    if (!host_ || !IsWindow(host_)) return false;
    RECT r{};
    MONITORINFO i{sizeof i};
    if (test()) GetWindowRect(host_, &r);
    else {
        if (primary_ || !GetMonitorInfoW(screen_, &i)) screen_ = MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY); // that screen went away
        if (!GetMonitorInfoW(screen_, &i)) return false;
        r = i.rcMonitor;
    }
    POINT at{r.left, r.top};
    ScreenToClient(host_, &at);
    const RECT place{at.x, at.y, at.x + r.right - r.left, at.y + r.bottom - r.top};
    if (!EqualRect(&place, &place_)) { place_ = place; SetWindowPos(hwnd_, nullptr, place.left, place.top, place.right - place.left, place.bottom - place.top, SWP_NOACTIVATE | SWP_NOZORDER); }
    if (test()) return false;
    const HWND front = GetForegroundWindow();
    wchar_t cls[32]{};
    if (!front || !IsWindowVisible(front) || IsIconic(front) || MonitorFromWindow(front, MONITOR_DEFAULTTONEAREST) != screen_ || !GetClassNameW(front, cls, 32)) return false;
    if (!wcscmp(cls, L"Progman") || !wcscmp(cls, L"WorkerW") || !wcscmp(cls, L"Shell_TrayWnd")) return false;
    RECT f{};
    GetWindowRect(front, &f);
    return IsZoomed(front) || (f.left <= i.rcMonitor.left && f.top <= i.rcMonitor.top && f.right >= i.rcMonitor.right && f.bottom >= i.rcMonitor.bottom);
}

LRESULT CALLBACK Desk::trayProc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    auto* self = reinterpret_cast<Desk*>(GetWindowLongPtrW(w, GWLP_USERDATA));
    if (m == kTrayMsg && self) {
        const UINT what = LOWORD(lp);
        if (what == WM_LBUTTONUP || what == NIN_SELECT || what == NIN_KEYSELECT) { if (self->picked) self->picked(1); return 0; }
        if (what == WM_CONTEXTMENU) {
            HMENU menu = CreatePopupMenu();
            AppendMenuW(menu, MF_STRING, 1, reinterpret_cast<const wchar_t*>(Words::of("退出壁纸，回到窗口").utf16()));
            AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
            AppendMenuW(menu, MF_STRING, 2, reinterpret_cast<const wchar_t*>(Words::of("关闭 Atom Player").utf16()));
            POINT p{};
            GetCursorPos(&p);
            SetForegroundWindow(w); // so a click elsewhere closes the menu
            const int got = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, p.x, p.y, 0, w, nullptr);
            DestroyMenu(menu);
            if (got && self->picked) self->picked(got);
            return 0;
        }
        return 0;
    }
    return DefWindowProcW(w, m, wp, lp);
}

void Desk::tray(bool show, const QString& tip)
{
    if (!show) {
        if (!trayWin_) return;
        NOTIFYICONDATAW n{sizeof n};
        n.hWnd = trayWin_;
        n.uID = 1;
        Shell_NotifyIconW(NIM_DELETE, &n);
        DestroyWindow(trayWin_);
        trayWin_ = nullptr;
        return;
    }
    if (trayWin_) return;
    WNDCLASSW c{};
    c.lpfnWndProc = trayProc;
    c.hInstance = GetModuleHandleW(nullptr);
    c.lpszClassName = L"AtomPlayerTray";
    RegisterClassW(&c);
    trayWin_ = CreateWindowExW(WS_EX_TOOLWINDOW, c.lpszClassName, L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, c.hInstance, nullptr);
    SetWindowLongPtrW(trayWin_, GWLP_USERDATA, LONG_PTR(this));
    NOTIFYICONDATAW n{sizeof n};
    n.hWnd = trayWin_;
    n.uID = 1;
    n.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    n.uCallbackMessage = kTrayMsg;
    const int s = GetSystemMetrics(SM_CXSMICON);
    DWORD light = 0, size = sizeof light; // the taskbar's colour: a white atom on a dark one
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"SystemUsesLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &size);
    n.hIcon = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), light ? L"IDI_ICON1" : L"IDI_ICON2", IMAGE_ICON, s, s, 0));
    tip.left(120).toWCharArray(n.szTip);
    Shell_NotifyIconW(NIM_ADD, &n);
    n.uVersion = NOTIFYICON_VERSION_4;
    Shell_NotifyIconW(NIM_SETVERSION, &n);
}
