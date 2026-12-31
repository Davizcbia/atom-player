#include "Pace.h"
#include <QDateTime>
#include <QSettings>
#include <QStringList>
#include <algorithm>
#include <cmath>
#include <d3d11.h>
#include <dxgi1_6.h>
#include <windows.h>

CardClock::~CardClock()
{
    for (One& o : ring_) for (ID3D11Query* q : {o.whole, o.from, o.to}) if (q) q->Release();
}
void CardClock::begin(void* device, void* context)
{
    context_ = static_cast<ID3D11DeviceContext*>(context);
    One& o = ring_[size_t(at_)];
    open_ = false;
    if (o.asked) return; // the card is far behind: this picture is not measured
    if (!o.whole) {
        auto* d = static_cast<ID3D11Device*>(device);
        D3D11_QUERY_DESC what{D3D11_QUERY_TIMESTAMP_DISJOINT, 0};
        if (FAILED(d->CreateQuery(&what, &o.whole))) { o.whole = nullptr; return; }
        what.Query = D3D11_QUERY_TIMESTAMP;
        if (FAILED(d->CreateQuery(&what, &o.from)) || FAILED(d->CreateQuery(&what, &o.to))) return;
    }
    if (!o.from || !o.to) return;
    context_->Begin(o.whole);
    context_->End(o.from);
    open_ = true;
}
void CardClock::end()
{
    if (!open_) return;
    One& o = ring_[size_t(at_)];
    context_->End(o.to);
    context_->End(o.whole);
    o.asked = true;
    open_ = false;
    at_ = (at_ + 1) % int(ring_.size());
}
double CardClock::take()
{
    One& o = ring_[size_t(read_)];
    if (!o.asked || !context_) return -1;
    D3D11_QUERY_DATA_TIMESTAMP_DISJOINT w{};
    UINT64 a = 0, b = 0;
    if (context_->GetData(o.whole, &w, sizeof w, D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK) return -1;
    const bool ok = context_->GetData(o.from, &a, sizeof a, D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK && context_->GetData(o.to, &b, sizeof b, D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK;
    o.asked = false;
    read_ = (read_ + 1) % int(ring_.size());
    if (!ok || w.Disjoint || !w.Frequency || b <= a) return -1;
    return double(b - a) * 1000 / double(w.Frequency);
}

bool onBattery()
{
    static const QByteArray trial = qgetenv("ATOM_BATTERY"); // tests: 1 as if on battery, 0 plugged in
    if (!trial.isEmpty()) return trial == "1";
    SYSTEM_POWER_STATUS s{};
    return GetSystemPowerStatus(&s) && s.ACLineStatus == 0;
}
bool hasBattery()
{
    if (qEnvironmentVariableIsSet("ATOM_BATTERY")) return true;
    SYSTEM_POWER_STATUS s{};
    return GetSystemPowerStatus(&s) && s.BatteryFlag != 128 && s.BatteryFlag != 255;
}
long long cardRoom(void* device)
{
    IDXGIDevice* card = nullptr;
    IDXGIAdapter* adapter = nullptr;
    IDXGIAdapter3* three = nullptr;
    long long out = -1;
    if (SUCCEEDED(static_cast<ID3D11Device*>(device)->QueryInterface(IID_PPV_ARGS(&card))) && SUCCEEDED(card->GetAdapter(&adapter)) && SUCCEEDED(adapter->QueryInterface(IID_PPV_ARGS(&three)))) {
        DXGI_QUERY_VIDEO_MEMORY_INFO m{};
        if (SUCCEEDED(three->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &m))) out = (long long)m.Budget - (long long)m.CurrentUsage;
    }
    if (three) three->Release();
    if (adapter) adapter->Release();
    if (card) card->Release();
    return out;
}

namespace {
constexpr double kAim = 0.70, kTight = 0.88, kLoose = 0.58;
constexpr int kSharps[] = {50, 60, 75, 85, 100, 125, 150};
int under(int sharp) { int o = kSharps[0]; for (int s : kSharps) if (s < sharp) o = s; return o; }
int over(int sharp) { for (int s : kSharps) if (s > sharp) return s; return sharp; }
}

#include "PaceMost.inc"

float Pace::most(int place)
{
    return place >= 0 && place < kPlaces ? kMost[place] : kPlain;
}

float Pace::dim(int place, float thousands)
{
    return thousands <= kPlain || place < 0 || place >= kScenes ? 1.f : std::pow(kPlain / thousands, kDims[place]);
}

void Pace::wish(const Wish& w)
{
    const bool other = w.where != wish_.where || !here_;
    const int smooth = wish_.smooth, sharp = wish_.sharp;
    wish_ = w;
    if (other) {
        here_ = &known_[w.where];
        here_->used = QDateTime::currentSecsSinceEpoch();
        smooth_ = here_->smooth ? std::min(here_->smooth, w.smooth) : w.smooth;
        sharp_ = here_->sharp ? std::min(here_->sharp, w.sharp) : w.sharp;
        held_ = 0;
        place(place_);
    } else {
        if (smooth != w.smooth) smooth_ = w.smooth;
        if (sharp != w.sharp) sharp_ = w.sharp;
    }
    smooth_ = std::min(smooth_, w.smooth);
    sharp_ = std::min(sharp_, w.sharp);
    grains_ = std::min(grains_, cap());
}

void Pace::place(int which)
{
    place_ = which;
    const float had = here_ ? here_->grains[size_t(place_)] : 0.f;
    // Not seen here before: as many as its look was made with, or as few as the scene before could have.
    grains_ = std::clamp(had > 0 ? had : std::min(kPlain, std::max(grains_, least())), least(), cap());
    less(true);
    seen_.clear(); next_ = 0; seenFor_ = 0;
    since_ = 0;
    short_ = 0;
}

// What is lowered after the particles, and raised again. now: another scene begins, nobody sees it change.
void Pace::less(bool now)
{
    if (!now || !here_) return;
    if (wants_) {
        wants_ = false;
        if (smooth_ > 2 && (place_ == int(Scene::Screens) || place_ == kPhoenix || place_ == kGoBack)) smooth_ = smooth_ / 2; // elsewhere it costs nothing
        else if (sharp_ > 50) sharp_ = under(sharp_);
        held_ = 120;
        spare_ = 0;
        dirty_ = true;
    } else if (spare_ > 4 && held_ <= 0) { // one step back up; if that was too much it stays down for two minutes
        spare_ = 0;
        if (sharp_ < wish_.sharp) sharp_ = std::min(over(sharp_), wish_.sharp);
        else if (smooth_ < wish_.smooth) smooth_ = std::min(std::max(2, smooth_ * 2), wish_.smooth);
        dirty_ = true;
    }
    here_->smooth = smooth_ < wish_.smooth ? smooth_ : 0;
    here_->sharp = sharp_ < wish_.sharp ? sharp_ : 0;
}

bool Pace::step(double dt, double ms, bool resting, float have)
{
    if (!here_) return false;
    held_ = std::max(0.0, held_ - dt);
    if (resting) { seen_.clear(); next_ = 0; seenFor_ = 0; since_ = 0; return false; }
    since_ += dt;
    if (wants_ && (wanted_ += dt) > 8) { // no other scene comes (this one is held): then now
        less(true);
        seen_.clear(); next_ = 0; seenFor_ = 0; since_ = 0;
        return true;
    }
    const double room = 1000 / std::max(20.0, wish_.rate);
    if (ms >= 0) { // the last second or so
        const size_t many = size_t(std::clamp(1000 / room, 30.0, 240.0));
        if (seen_.size() < many) seen_.push_back(float(ms)); else { seen_[next_ % many] = float(ms); next_ = (next_ + 1) % many; }
        seenFor_ += dt;
    }
    if (seen_.size() < 20 || seenFor_ < 0.5) return false;
    // Nine of ten pictures were done within this time. (Not the slowest: one other program that draws would halve everything.)
    std::vector<float> s = seen_;
    std::nth_element(s.begin(), s.begin() + int(s.size() * 9 / 10), s.end());
    busy_ = s[s.size() * 9 / 10];
    const double part = busy_ / room;
    if (part > kTight && since_ > 0.6) {
        if (grains_ > least() * 1.01f) {
            grains_ = std::max(least(), grains_ * float(std::clamp(kAim / part, 0.5, 0.94)));
        } else if ((short_ += since_) > 2.5) { // particles no longer help
            short_ = 0;
            if (!wants_) wanted_ = 0;
            wants_ = true;
            since_ = 0;
            if (place_ < kScenes) return false; // at the next scene
            less(true);                         // the eggs are one long scene that keeps nothing of the picture before: at once
        } else { since_ = 0; seen_.clear(); next_ = 0; seenFor_ = 0; return false; }
        here_->grains[size_t(place_)] = grains_;
        dirty_ = true;
        spare_ = 0;
        seen_.clear(); next_ = 0; seenFor_ = 0; since_ = 0;
        return true;
    }
    if (part < kLoose && since_ > 1.0) {
        short_ = 0; wants_ = false;
        const float most = std::min(cap(), have * 1.05f); // a little more than there are: then a larger set is made
        if (grains_ < most * 0.995f) {
            grains_ = std::min(most, grains_ * float(std::clamp(kAim / std::max(part, 0.05), 1.0, 1.12)));
        } else {
            spare_ += since_;
            if (place_ >= kScenes && lowered() && part < 0.40 && spare_ > 6 && held_ <= 0) { less(true); seen_.clear(); next_ = 0; seenFor_ = 0; since_ = 0; return true; }
            since_ = 0;
            return false;
        }
        here_->grains[size_t(place_)] = grains_;
        dirty_ = true;
        since_ = 0;
        return true;
    }
    return false;
}

float Pace::need() const
{
    float n = grains_;
    if (here_) for (int k = 0; k < kPlaces; ++k) n = std::max(n, std::min(here_->grains[size_t(k)], std::min(wish_.most, most(k))));
    return n;
}

QString Pace::note() const
{
    return QStringLiteral("%1 thousand, %2 samples, %3 per cent, %4 ms of %5").arg(int(grains_)).arg(smooth_).arg(sharp_).arg(busy_, 0, 'f', 2).arg(1000 / wish_.rate, 0, 'f', 2);
}

// [learned] in settings.ini: one line for each size, clarity, rate, screen and source of power; the eight used last.
void Pace::load(const QString& file)
{
    QSettings s(file, QSettings::IniFormat);
    const int n = s.beginReadArray("learned");
    for (int k = 0; k < std::min(n, 8); ++k) {
        s.setArrayIndex(k);
        const QString where = s.value("where").toString();
        QStringList g = s.value("grains").toString().split(' ');
        const bool before = g.size() == kPlaces - (kScenes - int(Scene::Gate)); // 0.2.1 and before: without the places after the Sphere shows, the others are the same
        if (before) for (int i = int(Scene::Gate); i < kScenes; ++i) g.insert(int(Scene::Gate), QStringLiteral("0"));
        if (where.isEmpty() || g.size() != kPlaces) continue; // of a version with other scenes: learned again
        Known one;
        for (int i = 0; i < kPlaces; ++i) { const float v = g[i].toFloat(); one.grains[size_t(i)] = v >= kLeast && v <= 4000 ? v : 0.f; }
        one.smooth = std::clamp(s.value("smooth", 0).toInt(), 0, 8);
        one.sharp = std::clamp(s.value("sharp", 0).toInt(), 0, 150);
        one.used = s.value("used").toLongLong();
        if (before) { one.grains[size_t(kPhoenix)] = 0; one.smooth = one.sharp = 0; } // the second egg costs less now, and it was the one that made it lower these
        known_[where] = one;
    }
    s.endArray();
    here_ = nullptr;
}
void Pace::save(const QString& file)
{
    if (!dirty_ || file.isEmpty()) return;
    dirty_ = false;
    std::vector<std::pair<QString, const Known*>> all;
    for (const auto& [where, one] : known_) // sizes the window only had on its way to another are not worth a line
        if (std::any_of(one.grains.begin(), one.grains.end(), [](float g) { return g > 0; })) all.push_back({where, &one});
    std::sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.second->used > b.second->used; });
    if (all.size() > 8) all.resize(8);
    QSettings s(file, QSettings::IniFormat);
    s.remove("learned");
    s.beginWriteArray("learned", int(all.size()));
    for (int k = 0; k < int(all.size()); ++k) {
        s.setArrayIndex(k);
        const Known& one = *all[size_t(k)].second;
        QStringList g;
        for (float v : one.grains) g << QString::number(int(v));
        s.setValue("where", all[size_t(k)].first);
        s.setValue("grains", g.join(' '));
        s.setValue("smooth", one.smooth);
        s.setValue("sharp", one.sharp);
        s.setValue("used", one.used);
    }
    s.endArray();
}
