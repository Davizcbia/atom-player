// For quiet tests: the volume of one program in Windows' mixer (no other program, not the master).
//   hush                    lists the programs that have a sound session
//   hush AppleMusic.exe 0.001      hush AppleMusic.exe 1
#include <vector>
#include "../src/Ear.h"
#include <windows.h>
#include <audiopolicy.h>
#include <mmdeviceapi.h>
#include <wrl/client.h>
#include <cstdio>
#include <cwchar>
using Microsoft::WRL::ComPtr;
int wmain(int argc, wchar_t** argv)
{
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (argc >= 3) {
        const float want = float(_wtof(argv[2]));
        std::vector<unsigned long> pids;
        for (const auto& s : soundingPrograms(false)) if (!_wcsicmp(s.name.c_str(), argv[1])) pids.push_back(s.pid);
        ComPtr<IMMDeviceEnumerator> all; ComPtr<IMMDevice> d; ComPtr<IAudioSessionManager2> m; ComPtr<IAudioSessionEnumerator> l;
        CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&all));
        all->GetDefaultAudioEndpoint(eRender, eConsole, &d);
        d->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr, &m);
        m->GetSessionEnumerator(&l);
        int n = 0; l->GetCount(&n);
        for (int i = 0; i < n; ++i) {
            ComPtr<IAudioSessionControl> c; ComPtr<IAudioSessionControl2> c2; ComPtr<ISimpleAudioVolume> v; DWORD pid = 0;
            l->GetSession(i, &c); c.As(&c2); c.As(&v); c2->GetProcessId(&pid);
            for (auto p : pids) if (p == pid) v->SetMasterVolume(want, nullptr);
        }
    }
    for (const auto& s : soundingPrograms(false)) wprintf(L"%6lu  %-24s %-8s volume %.4f\n", s.pid, s.name.c_str(), s.active ? L"sounding" : L"idle", s.volume);
}
