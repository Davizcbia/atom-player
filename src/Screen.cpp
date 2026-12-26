#include "Screen.h"
#include <QStringList>
#include <algorithm>
#include <array>
#include <cmath>
#include <d3d11.h>
#include <vector>

namespace {
struct Pt { double x, y; };
double area(const std::vector<Pt>& p) { double a = 0; for (size_t k = 0; k < p.size(); ++k) { const Pt &u = p[k], &v = p[(k + 1) % p.size()]; a += u.x * v.y - v.x * u.y; } return a / 2; }
// How much of Display P3 lies inside this triangle.
float coversP3(std::vector<Pt> tri)
{
    for (const Pt& p : tri) if (!(p.x > 0.01 && p.y > 0.01 && p.x < 0.8 && p.y < 0.9)) return 0;
    if (area(tri) < 0) std::swap(tri[1], tri[2]);
    if (area(tri) < 0.03) return 0;
    const std::vector<Pt> p3 = {{0.680, 0.320}, {0.265, 0.690}, {0.150, 0.060}};
    std::vector<Pt> in = p3;
    for (int e = 0; e < 3 && !in.empty(); ++e) {
        const Pt a = tri[e], b = tri[(e + 1) % 3];
        auto side = [&](const Pt& p) { return (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x); };
        std::vector<Pt> out;
        for (size_t k = 0; k < in.size(); ++k) {
            const Pt u = in[k], v = in[(k + 1) % in.size()];
            const double su = side(u), sv = side(v);
            if (su >= 0) out.push_back(u);
            if ((su >= 0) != (sv >= 0)) { const double t = su / (su - sv); out.push_back({u.x + (v.x - u.x) * t, u.y + (v.y - u.y) * t}); }
        }
        in = out;
    }
    return in.size() < 3 ? 0.f : float(area(in) / area(p3));
}

// What only the display settings know: is the colour managed, how bright is white. Found by the name of the screen's place ("\\.\DISPLAY1").
void askSettings(const wchar_t* place, Display& d, bool& managed)
{
    UINT32 np = 0, nm = 0;
    std::vector<DISPLAYCONFIG_PATH_INFO> paths;
    std::vector<DISPLAYCONFIG_MODE_INFO> modes;
    LONG got = ERROR_INSUFFICIENT_BUFFER;
    for (int again = 0; again < 3 && got == ERROR_INSUFFICIENT_BUFFER; ++again) { // a screen may come in between
        if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &np, &nm) != ERROR_SUCCESS) return;
        paths.resize(np); modes.resize(nm);
        got = QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &np, paths.data(), &nm, modes.data(), nullptr);
    }
    if (got != ERROR_SUCCESS) return;
    for (UINT32 k = 0; k < np; ++k) {
        DISPLAYCONFIG_SOURCE_DEVICE_NAME source{};
        source.header = {DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME, sizeof source, paths[k].sourceInfo.adapterId, paths[k].sourceInfo.id};
        if (DisplayConfigGetDeviceInfo(&source.header) != ERROR_SUCCESS || wcscmp(source.viewGdiDeviceName, place) != 0) continue;
        const LUID card = paths[k].targetInfo.adapterId;
        const UINT32 id = paths[k].targetInfo.id;
        const DISPLAYCONFIG_RATIONAL r = paths[k].targetInfo.refreshRate;
        if (r.Denominator && r.Numerator / r.Denominator >= 20) d.hz = double(r.Numerator) / r.Denominator;
        DISPLAYCONFIG_TARGET_DEVICE_NAME name{};
        name.header = {DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME, sizeof name, card, id};
        if (DisplayConfigGetDeviceInfo(&name.header) == ERROR_SUCCESS) d.name = QString::fromWCharArray(name.monitorFriendlyDeviceName).trimmed();
        DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO_2 two{}; // Windows 11 24H2 and later
        two.header = {DISPLAYCONFIG_DEVICE_INFO_GET_ADVANCED_COLOR_INFO_2, sizeof two, card, id};
        if (DisplayConfigGetDeviceInfo(&two.header) == ERROR_SUCCESS) {
            managed = two.activeColorMode != DISPLAYCONFIG_ADVANCED_COLOR_MODE_SDR;
            d.canHdr = two.highDynamicRangeSupported;
        } else {
            DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO one{};
            one.header = {DISPLAYCONFIG_DEVICE_INFO_GET_ADVANCED_COLOR_INFO, sizeof one, card, id};
            if (DisplayConfigGetDeviceInfo(&one.header) == ERROR_SUCCESS) { managed = one.advancedColorEnabled; d.canHdr = one.advancedColorSupported && !one.wideColorEnforced; }
        }
        DISPLAYCONFIG_SDR_WHITE_LEVEL white{};
        white.header = {DISPLAYCONFIG_DEVICE_INFO_GET_SDR_WHITE_LEVEL, sizeof white, card, id};
        if (DisplayConfigGetDeviceInfo(&white.header) == ERROR_SUCCESS && white.SDRWhiteLevel > 0) d.white = white.SDRWhiteLevel * 80.f / 1000;
        return;
    }
}
}

QString Display::note() const
{
    return QStringLiteral("%1, %2, %3 bit, white %4, peak %5, full %6 nits, P3 %7 in 100%8, %9 Hz").arg(name.isEmpty() ? QStringLiteral("a screen") : name, QLatin1String(mode == Bright ? "HDR" : mode == Wide ? "managed colour" : "SDR")).arg(bits)
        .arg(white, 0, 'f', 0).arg(peak, 0, 'f', 0).arg(full, 0, 'f', 0).arg(p3 * 100, 0, 'f', 0).arg(QLatin1String(canHdr && mode != Bright ? ", HDR is off" : "")).arg(hz, 0, 'f', 2);
}

Display displayOf(void* window)
{
    Display d;
    const HMONITOR monitor = MonitorFromWindow(HWND(window), MONITOR_DEFAULTTONEAREST);
    d.monitor = monitor;
    MONITORINFOEXW info{};
    info.cbSize = sizeof info;
    if (!GetMonitorInfoW(monitor, &info)) return d;
    DEVMODEW mode{};
    mode.dmSize = sizeof mode;
    if (EnumDisplaySettingsExW(info.szDevice, ENUM_CURRENT_SETTINGS, &mode, 0) && mode.dmDisplayFrequency >= 20) d.hz = mode.dmDisplayFrequency;
    bool managed = false;
    askSettings(info.szDevice, d, managed);
    // A factory answers with what was true when it was made. All cards are asked: on a laptop the screen often hangs on the weaker one.
    thread_local IDXGIFactory1* factory = nullptr;
    if (factory && !factory->IsCurrent()) { factory->Release(); factory = nullptr; }
    if (!factory && FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) factory = nullptr;
    bool bright = false, found = false;
    IDXGIAdapter1* card = nullptr;
    for (UINT a = 0; factory && !found && factory->EnumAdapters1(a, &card) == S_OK; ++a) {
        IDXGIOutput* out = nullptr;
        for (UINT k = 0; !found && card->EnumOutputs(k, &out) == S_OK; ++k) {
            IDXGIOutput6* six = nullptr;
            DXGI_OUTPUT_DESC1 desc{};
            if (SUCCEEDED(out->QueryInterface(IID_PPV_ARGS(&six)))) {
                if (SUCCEEDED(six->GetDesc1(&desc)) && desc.Monitor == monitor) {
                    found = true;
                    bright = desc.ColorSpace == DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020;
                    d.bits = desc.BitsPerColor > 0 ? int(desc.BitsPerColor) : 8;
                    d.peak = desc.MaxLuminance;
                    d.full = desc.MaxFullFrameLuminance;
                    d.p3 = coversP3({{desc.RedPrimary[0], desc.RedPrimary[1]}, {desc.GreenPrimary[0], desc.GreenPrimary[1]}, {desc.BluePrimary[0], desc.BluePrimary[1]}});
                }
                six->Release();
            }
            out->Release();
        }
        card->Release();
    }
    d.mode = bright ? Display::Bright : managed && found ? Display::Wide : Display::Plain;
    if (bright) {
        d.canHdr = true;
        // Screens that say nothing, or nonsense.
        if (!(d.peak >= 100)) d.peak = 400;
        d.peak = std::min(d.peak, 10000.f);
        if (!(d.full >= 50)) d.full = std::min(d.peak, 250.f);
        d.full = std::min(d.full, d.peak);
        d.white = std::clamp(d.white, 80.f, 1000.f);
    } else d.white = d.peak = d.full = 80; // there white is as bright as the screen is set
    return d;
}

Display pretendDisplay(const QString& what)
{
    const QStringList w = what.split(':');
    auto n = [&](int k, float other) { return k < w.size() && !w[k].isEmpty() ? w[k].toFloat() : other; };
    Display d;
    d.name = what;
    d.hz = std::max(20.f, n(5, 60));
    if (w[0] == "hdr") { d.mode = Display::Bright; d.canHdr = true; d.bits = 10; d.peak = n(1, 1000); d.white = n(2, 200); d.full = n(3, 250); d.p3 = n(4, 0.98f); }
    else if (w[0] == "wcg") { d.mode = Display::Wide; d.bits = 10; d.p3 = n(1, 0.98f); }
    else { d.bits = w[0] == "10bit" ? 10 : 8; d.p3 = n(1, 0.74f); }
    return d;
}

Output outputFor(const Display& d, bool hdr, int highlights, bool wide)
{
    Output o;
    if (d.mode == Display::Plain) { // Windows hands the numbers on as they are: a wide screen shows them wider by itself
        o.format = d.bits >= 10 ? Output::Bits10 : Output::Bits8;
        return o;
    }
    o.format = Output::Linear;
    const float covers = d.p3 > 0 ? d.p3 : d.mode == Display::Bright ? 0.9f : 0.f; // sRGB is 0.74 of P3
    if (wide) o.wide = std::clamp((covers - 0.76f) / 0.18f, 0.f, 1.f);
    if (d.mode == Display::Wide) return o;
    // White is as bright as in other windows. But when that is set so high that nothing is left above it
    // (it can even be more than the screen has), this picture's white goes down to make room for the lights.
    const int how = std::clamp(highlights, 0, 2);
    const float room = hdr ? std::array{1.f, 1.35f, 1.8f}[how] : 1.f, share = std::array{0.3f, 0.6f, 1.f}[how];
    const float white = std::min(d.white, std::max(80.f, d.peak / room));
    o.white = white / 80;
    if (!hdr) return o;
    const float most = std::max(1.f, d.peak / white);
    o.head = std::min(most, std::max(room, 1 + (most - 1) * share));
    o.headFull = std::clamp(d.full / white, 1.f, o.head);
    return o;
}

Chain::Chain(QRhi* rhi, void* window) : rhi_(rhi), window_(window)
{
    // For the pipelines; any of the formats will do.
    std::unique_ptr<QRhiTexture> t(rhi->newTexture(QRhiTexture::BGRA8, QSize(1, 1), 1, QRhiTexture::RenderTarget));
    t->create();
    std::unique_ptr<QRhiTextureRenderTarget> r(rhi->newTextureRenderTarget(QRhiTextureRenderTargetDescription(QRhiColorAttachment(t.get()))));
    pass_.reset(r->newCompatibleRenderPassDescriptor());
}
Chain::~Chain()
{
    drop();
    if (room_) CloseHandle(room_);
    if (chain_) chain_->Release();
}
void Chain::drop()
{
    rt_.reset();
    tex_.reset();
    size_ = {};
    // The card lets go of the old pictures only now.
    auto* ctx = static_cast<ID3D11DeviceContext*>(static_cast<const QRhiD3D11NativeHandles*>(rhi_->nativeHandles())->context);
    ctx->OMSetRenderTargets(0, nullptr, nullptr);
    ctx->Flush();
}
bool Chain::set(const QSize& size, Output::Format format)
{
    if (size.isEmpty()) return false;
    if (size == size_ && format == asked_) return true;
    asked_ = format;
    if (make(size, format)) return true;
    const QString why = error;
    const bool plain = format != Output::Bits8 && make(size, Output::Bits8);
    if (plain) error = why;
    return plain;
}
bool Chain::make(const QSize& size, Output::Format format)
{
    const DXGI_FORMAT kind = format == Output::Linear ? DXGI_FORMAT_R16G16B16A16_FLOAT : format == Output::Bits10 ? DXGI_FORMAT_R10G10B10A2_UNORM : DXGI_FORMAT_B8G8R8A8_UNORM;
    constexpr UINT flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
    drop();
    HRESULT hr = S_OK;
    if (chain_) hr = chain_->ResizeBuffers(3, UINT(size.width()), UINT(size.height()), kind, flags);
    else {
        auto* dev = static_cast<ID3D11Device*>(static_cast<const QRhiD3D11NativeHandles*>(rhi_->nativeHandles())->dev);
        IDXGIDevice* card = nullptr;
        IDXGIAdapter* adapter = nullptr;
        IDXGIFactory2* factory = nullptr;
        IDXGISwapChain1* one = nullptr;
        hr = dev->QueryInterface(IID_PPV_ARGS(&card));
        if (SUCCEEDED(hr)) hr = card->GetAdapter(&adapter);
        if (SUCCEEDED(hr)) hr = adapter->GetParent(IID_PPV_ARGS(&factory));
        DXGI_SWAP_CHAIN_DESC1 d{};
        d.Width = UINT(size.width());
        d.Height = UINT(size.height());
        d.Format = kind;
        d.SampleDesc.Count = 1;
        d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT | DXGI_USAGE_SHADER_INPUT;
        d.BufferCount = 3;
        d.Scaling = DXGI_SCALING_STRETCH;
        d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        d.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
        d.Flags = flags;
        if (SUCCEEDED(hr)) hr = factory->CreateSwapChainForHwnd(dev, HWND(window_), &d, nullptr, nullptr, &one);
        if (SUCCEEDED(hr)) hr = one->QueryInterface(IID_PPV_ARGS(&chain_));
        if (SUCCEEDED(hr)) {
            factory->MakeWindowAssociation(HWND(window_), DXGI_MWA_NO_WINDOW_CHANGES | DXGI_MWA_NO_ALT_ENTER);
            chain_->SetMaximumFrameLatency(2);
            room_ = chain_->GetFrameLatencyWaitableObject();
        }
        if (one) one->Release();
        if (factory) factory->Release();
        if (adapter) adapter->Release();
        if (card) card->Release();
    }
    if (FAILED(hr)) { error = QStringLiteral("no pictures for the window: %1").arg(quint32(hr), 8, 16); return false; }
    const DXGI_COLOR_SPACE_TYPE space = format == Output::Linear ? DXGI_COLOR_SPACE_RGB_FULL_G10_NONE_P709 : DXGI_COLOR_SPACE_RGB_FULL_G22_NONE_P709;
    UINT ok = 0;
    if (FAILED(chain_->CheckColorSpaceSupport(space, &ok)) || !(ok & DXGI_SWAP_CHAIN_COLOR_SPACE_SUPPORT_FLAG_PRESENT) || FAILED(chain_->SetColorSpace1(space)))
        if (format != Output::Bits8) { error = QStringLiteral("this card cannot show that format"); return false; }
    ID3D11Texture2D* back = nullptr;
    if (FAILED(chain_->GetBuffer(0, IID_PPV_ARGS(&back)))) { error = QStringLiteral("no picture to draw in"); return false; }
    tex_.reset(rhi_->newTexture(format == Output::Linear ? QRhiTexture::RGBA16F : format == Output::Bits10 ? QRhiTexture::RGB10A2 : QRhiTexture::BGRA8, size, 1, QRhiTexture::RenderTarget));
    bool good = tex_->createFrom({quint64(back), 0});
    if (good) {
        rt_.reset(rhi_->newTextureRenderTarget(QRhiTextureRenderTargetDescription(QRhiColorAttachment(tex_.get()))));
        rt_->setRenderPassDescriptor(pass_.get());
        good = rt_->create();
    }
    back->Release(); // the window's chain keeps it
    if (!good) { drop(); error = QStringLiteral("cannot draw in the window's picture"); return false; }
    size_ = size;
    format_ = format;
    error.clear();
    return true;
}
void Chain::wait() { if (room_) WaitForSingleObjectEx(room_, 200, TRUE); }
void Chain::present(int every)
{
    if (!chain_) return;
    every = std::clamp(every, 1, 4);
    if (every != every_) { every_ = every; chain_->SetMaximumFrameLatency(every > 1 ? 1 : 2); } // two of those that stay long would be late to the music
    chain_->Present(UINT(every), 0);
}
