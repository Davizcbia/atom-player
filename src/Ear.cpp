#include <vector>
#include "Ear.h"
#include "Players.h"
#include <windows.h>
#include <audioclient.h>
#include <audioclientactivationparams.h>
#include <audiopolicy.h>
#include <endpointvolume.h>
#include <mmdeviceapi.h>
#include <tlhelp32.h>
#include <wrl.h>
#include <algorithm>
#include <cmath>
using namespace Microsoft::WRL;

namespace {
constexpr int kRate = 48000;

std::wstring programName(DWORD pid)
{
    std::wstring name;
    if (HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) {
        wchar_t path[1024];
        DWORD n = 1024;
        if (QueryFullProcessImageNameW(h, 0, path, &n)) { name = path; name = name.substr(name.find_last_of(L'\\') + 1); }
        CloseHandle(h);
    }
    return name;
}

// AM Player plays some songs through Apple's web page: then what sounds is a helper of the browser that runs inside it.
bool ofAmPlayer(DWORD pid)
{
    const HANDLE h = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (h == INVALID_HANDLE_VALUE) return false;
    struct One { DWORD me, from; std::wstring name; };
    std::vector<One> all;
    PROCESSENTRY32W e{};
    e.dwSize = sizeof e;
    for (BOOL ok = Process32FirstW(h, &e); ok; ok = Process32NextW(h, &e)) all.push_back({e.th32ProcessID, e.th32ParentProcessID, e.szExeFile});
    CloseHandle(h);
    for (int up = 0; up < 6; ++up) {
        const auto me = std::find_if(all.begin(), all.end(), [&](const One& o) { return o.me == pid; });
        if (me == all.end()) return false;
        if (!_wcsicmp(me->name.c_str(), L"AMPlayer.exe")) return true;
        if (me->from == pid) return false;
        pid = me->from;
    }
    return false;
}

struct Done : RuntimeClass<RuntimeClassFlags<ClassicCom>, FtmBase, IActivateAudioInterfaceCompletionHandler> {
    HANDLE event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    ~Done() override { CloseHandle(event); }
    STDMETHOD(ActivateCompleted)(IActivateAudioInterfaceAsyncOperation*) override { SetEvent(event); return S_OK; }
};
}

std::vector<Sounding> soundingPrograms(bool musicOnly)
{
    std::vector<Sounding> out;
    static const std::wstring test = [] { wchar_t b[128] = L""; GetEnvironmentVariableW(L"ATOM_EAR", b, 128); return std::wstring(b); }();
    ComPtr<IMMDeviceEnumerator> all;
    ComPtr<IMMDevice> device;
    ComPtr<IAudioSessionManager2> manager;
    ComPtr<IAudioSessionEnumerator> list;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&all)))
        || FAILED(all->GetDefaultAudioEndpoint(eRender, eConsole, &device))
        || FAILED(device->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr, &manager)) || FAILED(manager->GetSessionEnumerator(&list)))
        return out;
    int n = 0;
    list->GetCount(&n);
    for (int i = 0; i < n; ++i) {
        ComPtr<IAudioSessionControl> c;
        ComPtr<IAudioSessionControl2> c2;
        ComPtr<ISimpleAudioVolume> v;
        if (FAILED(list->GetSession(i, &c)) || FAILED(c.As(&c2)) || FAILED(c.As(&v))) continue;
        Sounding s{};
        DWORD pid = 0;
        c2->GetProcessId(&pid);
        s.pid = pid;
        s.name = programName(pid);
        AudioSessionState state = AudioSessionStateInactive;
        c->GetState(&state);
        s.active = state == AudioSessionStateActive;
        v->GetMasterVolume(&s.volume);
        if (ComPtr<IAudioMeterInformation> loud; SUCCEEDED(c.As(&loud))) loud->GetPeakValue(&s.peak);
        std::wstring low = s.name;
        for (wchar_t& ch : low) ch = towlower(ch);
        const bool music = !test.empty() ? (L',' + test + L',').find(L',' + low + L',') != std::wstring::npos : playerOfExe(low) || (low == L"msedgewebview2.exe" && ofAmPlayer(pid)); // ATOM_EAR: only this program (or these, with commas between), for tests (the user may be listening to something)
        if (music || !musicOnly) out.push_back(s);
    }
    return out;
}

void Ear::start()
{
    if (thread_.joinable()) return;
    quit_ = false;
    thread_ = std::thread([this] { run(); });
}

void Ear::stop()
{
    quit_ = true;
    if (thread_.joinable()) thread_.join();
    say(QStringLiteral("off"));
}

void Ear::say(const QString& s) { std::scoped_lock hold(lock_); state_ = s; }
QString Ear::state() { std::scoped_lock hold(lock_); return state_; }

int Ear::lows(float* out, int n, double* lastAt, int band)
{
    std::scoped_lock hold(lock_);
    if (ringN_ < n) return ringN_;
    const float* ring = ring_[std::clamp(band, 0, 2)];
    for (int k = 0; k < n; ++k) out[k] = ring[(ringHead_ - n + k + kRing) % kRing];
    *lastAt = ringAt_;
    return n;
}

int Ear::heard(Heard& out, int n)
{
    std::scoped_lock hold(lock_);
    n = std::min({n, Heard::kMost, (fineN_ - 3) / 4});
    out.n = std::max(0, n);
    out.at = fineAt_;
    for (int p = 0; p < 4 && n > 0; ++p) for (int c = 0; c < 3; ++c) for (int k = 0; k < n; ++k) {
        float sum = 0;
        for (int q = 0; q < 4; ++q) sum += fine_[c][(fineHead_ - p - 4 * (n - k) + q + 2 * kFine) % kFine];
        out.v[p][c][k] = std::sqrt(sum / 4);
    }
    return out.n;
}

Features Ear::take()
{
    std::scoped_lock hold(lock_);
    const Features f = now_;
    now_.hit = now_.kick = now_.snare = now_.hat = 0;
    now_.onBeat = false;
    return f;
}

void Ear::run()
{
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    while (!quit_) {
        // Several can be open at once, and an open one need not give any sound: AM Player plays through its own web page or through Apple's service, song by
        // song, and always keeps one open itself to follow the beat. That one was taken, and kept, while the song came from the other (2026-12-28).
        // So: the loudest, but none that was just listened to for nothing.
        unsigned long pid = 0;
        float best = -1;
        for (const Sounding& s : soundingPrograms(true)) if (s.active) {
            const auto m = mute_.find(s.pid);
            const float good = s.peak - (m != mute_.end() && GetTickCount64() - m->second < 8000 ? 10.f : 0.f) - (_wcsicmp(s.name.c_str(), L"amplayer.exe") ? 0.f : 1.f); // AM Player's own is the one that only listens
            if (!pid || good > best) { pid = s.pid; best = good; }
        }
        if (pid) listen(pid);
        else say(QStringLiteral("no music program is sounding"));
        { std::scoped_lock hold(lock_); now_ = {}; now_.level = 0; }
        for (int i = 0; i < (pid ? 1 : 10) && !quit_; ++i) Sleep(50);
    }
    CoUninitialize();
}

bool Ear::listen(unsigned long pid)
{
    AUDIOCLIENT_ACTIVATION_PARAMS what{};
    what.ActivationType = AUDIOCLIENT_ACTIVATION_TYPE_PROCESS_LOOPBACK;
    what.ProcessLoopbackParams.ProcessLoopbackMode = PROCESS_LOOPBACK_MODE_INCLUDE_TARGET_PROCESS_TREE;
    what.ProcessLoopbackParams.TargetProcessId = pid;
    PROPVARIANT v{};
    v.vt = VT_BLOB;
    v.blob.cbSize = sizeof what;
    v.blob.pBlobData = reinterpret_cast<BYTE*>(&what);
    auto done = Make<Done>();
    ComPtr<IActivateAudioInterfaceAsyncOperation> op;
    HRESULT hr = ActivateAudioInterfaceAsync(VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK, __uuidof(IAudioClient), &v, done.Get(), &op);
    if (SUCCEEDED(hr) && WaitForSingleObject(done->event, 4000) != WAIT_OBJECT_0) hr = E_FAIL;
    ComPtr<IUnknown> got;
    HRESULT inner = E_FAIL;
    if (SUCCEEDED(hr)) hr = op->GetActivateResult(&inner, &got);
    ComPtr<IAudioClient> client;
    if (SUCCEEDED(hr)) hr = FAILED(inner) ? inner : got.As(&client);
    WAVEFORMATEX f{WAVE_FORMAT_IEEE_FLOAT, 2, kRate, kRate * 8, 8, 32, 0};
    if (SUCCEEDED(hr)) hr = client->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM, 2000000, 0, &f, nullptr);
    ComPtr<IAudioCaptureClient> taker;
    if (SUCCEEDED(hr)) hr = client->GetService(IID_PPV_ARGS(&taker));
    if (SUCCEEDED(hr)) hr = client->Start();
    if (FAILED(hr)) { say(QStringLiteral("refused %1").arg(quint32(hr), 8, 16)); return false; }
    say(QStringLiteral("listening to %1").arg(QString::fromStdWString(programName(pid))));
    l1_ = l2_ = m1_ = m2_ = h1_ = sL_ = sM_ = sH_ = sA_ = long_ = pL_ = pM_ = pH_ = pA_ = dL_ = dA_ = 0;
    filled_ = 0;
    { std::scoped_lock hold(lock_); ringN_ = 0; }
    beats_.reset(); grid_.reset(); heardAll_ = gridFrom_ = 0;
    std::vector<float> mono;
    int turns = 0;
    static const float nothing = GetEnvironmentVariableW(L"ATOM_EAR", nullptr, 0) ? 1e-7f : 1e-4f; // tests play all but silently
    ULONGLONG heardAt = GetTickCount64();
    while (!quit_) {
        Sleep(5);
        UINT32 next = 0;
        while (SUCCEEDED(hr = taker->GetNextPacketSize(&next)) && next) {
            BYTE* data = nullptr;
            UINT32 frames = 0;
            DWORD flags = 0;
            UINT64 where = 0, when = 0;
            if (FAILED(hr = taker->GetBuffer(&data, &frames, &flags, &where, &when))) break;
            mono.assign(frames, 0.f);
            if (!(flags & AUDCLNT_BUFFERFLAGS_SILENT) && data) {
                const float* s = reinterpret_cast<const float*>(data);
                float most = 0;
                for (UINT32 i = 0; i < frames; ++i) { mono[i] = (s[i * 2] + s[i * 2 + 1]) * 0.5f; most = std::max(most, std::abs(mono[i])); }
                if (most > nothing) { heardAt = GetTickCount64(); mute_.erase(pid); }
            }
            taker->ReleaseBuffer(frames);
            LARGE_INTEGER c, f;
            QueryPerformanceCounter(&c);
            QueryPerformanceFrequency(&f);
            const double now = double(c.QuadPart) / double(f.QuadPart);
            const double start = when && !(flags & AUDCLNT_BUFFERFLAGS_TIMESTAMP_ERROR) ? double(when) * 1e-7 : now - double(frames) / kRate; // as the counter, in 100 ns
            feed(mono.data(), int(frames), start); // the samples end here
        }
        if (FAILED(hr)) break;
        if (++turns % 60 == 0 && GetTickCount64() - heardAt > 700) { // nothing for a while (a pause, or the next song comes from elsewhere): does another one sound?
            bool here = false, other = false;
            for (const Sounding& s : soundingPrograms(true)) {
                if (s.pid == pid) { here |= s.active; continue; }
                const auto m = mute_.find(s.pid);
                other |= s.active && s.peak > nothing && (m == mute_.end() || GetTickCount64() - m->second > 8000);
            }
            if (other) { if (here) mute_[pid] = GetTickCount64(); break; }
        }
    }
    client->Stop();
    return true;
}

void Ear::feed(const float* mono, int frames, double start)
{
    static const float aL = 1 - std::exp(-6.2831853f * 150 / kRate), aM = 1 - std::exp(-6.2831853f * 2500 / kRate), aH = 1 - std::exp(-6.2831853f * 5000 / kRate);
    if (const bool p = pure.load(); p != purely_ || !gridAsked_) { purely_ = p; beats_.pure = p; gridAsked_ = true; if (!p && !gridModel.isEmpty()) grid_.open(gridModel.toStdWString()); grid_.reset(); gridFrom_ = heardAll_; }
    if (!purely_ && grid_.ready()) { grid_.feed(mono, frames); Grid::Say g; if (grid_.take(g)) beats_.lead(g.period * 200, (g.at + double(gridFrom_) / kRate) * 200, g.bar, g.sure); }
    heardAll_ += frames;
    beats_.feed(mono, frames);
    for (int i = 0; i < frames; ++i) {
        const float x = mono[i];
        l1_ += aL * (x - l1_); l2_ += aL * (l1_ - l2_);
        m1_ += aM * (x - m1_); m2_ += aM * (m1_ - m2_);
        h1_ += aH * (x - h1_);
        const float mid = m2_ - l2_, high = x - h1_;
        sL_ += l2_ * l2_; sM_ += mid * mid; sH_ += high * high; sA_ += x * x;
        ++filled_;
        if (filled_ % (kRate / 400) == 0) {
            std::scoped_lock hold(lock_);
            const float n = kRate / 400.f;
            fine_[0][fineHead_] = (sL_ - qL_) / n; fine_[1][fineHead_] = (sM_ - qM_) / n; fine_[2][fineHead_] = (sH_ - qH_) / n;
            qL_ = sL_; qM_ = sM_; qH_ = sH_;
            fineHead_ = (fineHead_ + 1) % kFine;
            fineN_ = std::min(fineN_ + 1, kFine);
            fineAt_ = start + double(i + 1) / kRate;
        }
        if (filled_ >= kRate / 100) {
            const float n = float(filled_);
            hop(std::sqrt(sL_ / n), std::sqrt(sM_ / n), std::sqrt(sH_ / n), std::sqrt(sA_ / n), start + double(i + 1) / kRate);
            sL_ = sM_ = sH_ = sA_ = qL_ = qM_ = qH_ = 0;
            filled_ = 0;
        }
    }
}

// A hundredth of a second. Everything is measured against the loudest of the last while, so the
// volume the music is played at makes no difference. The drums and the beat are found by Beats.
void Ear::hop(float low, float mid, float high, float all, double at)
{
    auto against = [](float v, float& peak) { peak = std::max({v, peak * 0.9996f, 1e-7f}); return std::min(1.f, v / peak); }; // about 25 s
    const float b = against(low, pL_), m = against(mid, pM_), h = against(high, pH_), a = against(long_ += (all - long_) * 0.09f, pA_); // loudness as felt, not the peaks of each stroke
    dL_ += (low * low - dL_) * 0.002f; // about 5 s
    dA_ += (all * all - dA_) * 0.002f;
    const Beats::Out o = beats_.take();
    std::scoped_lock hold(lock_);
    now_.deep = dA_ > 1e-12f ? std::min(1.f, std::sqrt(dL_ / dA_)) : 0.5f;
    auto follow = [](float& v, float to) { v += (to - v) * (to > v ? 0.5f : 0.1f); };
    follow(now_.bass, b); follow(now_.mid, m); follow(now_.high, h); follow(now_.loud, a);
    now_.hit = std::max(now_.hit, o.hit);
    now_.kick = std::max(now_.kick, o.kick);
    now_.snare = std::max(now_.snare, o.snare);
    now_.hat = std::max(now_.hat, o.hat);
    now_.onBeat |= o.onBeat;
    now_.bpm = o.bpm;
    now_.sure = o.sure;
    now_.four = o.four;
    now_.bar = o.bar;
    now_.level = long_;
    ring_[0][ringHead_] = low;
    ring_[1][ringHead_] = mid;
    ring_[2][ringHead_] = high;
    ringHead_ = (ringHead_ + 1) % kRing;
    ringN_ = std::min(ringN_ + 1, kRing);
    ringAt_ = at;
}
