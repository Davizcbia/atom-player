#pragma once
// The program's icon: black where Windows is dark, white where it is light, and it changes with Windows while the program runs.
// The title bar goes by the colour of the apps, the taskbar by the colour of Windows itself: they can differ.
// (The file and a closed program on the taskbar always show the first icon in the resources, the black one.)
#include <string>
#include <windows.h>

class Icon {
public:
    std::wstring key = L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize"; // under HKEY_CURRENT_USER; tests give another
    void put(HWND w)
    {
        if (!w) return;
        set(w, ICON_SMALL, SM_CXSMICON, light(L"AppsUseLightTheme"), small_);
        set(w, ICON_BIG, SM_CXICON, light(L"SystemUsesLightTheme"), big_);
    }
    void message(const MSG* m)
    {
        if (m->message == WM_DPICHANGED || (m->message == WM_SETTINGCHANGE && m->lParam && !lstrcmpW(reinterpret_cast<const wchar_t*>(m->lParam), L"ImmersiveColorSet"))) put(m->hwnd);
    }
    ~Icon() { if (small_) DestroyIcon(small_); if (big_) DestroyIcon(big_); }

private:
    bool light(const wchar_t* name) const
    {
        DWORD v = 0, n = sizeof v;
        return RegGetValueW(HKEY_CURRENT_USER, key.c_str(), name, RRF_RT_REG_DWORD, nullptr, &v, &n) == ERROR_SUCCESS && v;
    }
    void set(HWND w, WPARAM which, int metric, bool white, HICON& has)
    {
        const int s = GetSystemMetricsForDpi(metric, GetDpiForWindow(w));
        const auto i = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), white ? L"IDI_ICON2" : L"IDI_ICON1", IMAGE_ICON, s, s, 0));
        if (!i) return;
        SendMessageW(w, WM_SETICON, which, reinterpret_cast<LPARAM>(i));
        if (has) DestroyIcon(has);
        has = i;
    }
    HICON small_ = nullptr, big_ = nullptr;
};
