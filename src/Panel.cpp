#include "Panel.h"
#include <QFile>
#include <QImageReader>
#include <QPainter>
#include <QPainterPath>
#include <QFontMetricsF>
#include <QSettings>
#include <QStringList>
#include <cmath>

namespace {
// In the order of Scene.
const char* const kNames[kScenes] = {"封面成形", "封面漂浮", "爆裂", "拱门", "沙化", "细丝", "碗", "垂线", "圆环", "穹顶", "喷泉", "纸屑", "烟柱", "歌手 logo", "星流", "光球", "云团", "音箱",
    "光球尘雾", "旋涡之眼", "旷野", "舞台灯", "封面屏幕墙", "光速", "光环隧道", "黑洞", "双星系", "烟花球", "极光", "光环和羽毛", "光绳", "连线光球", "电流网", "粒子球", "流线场", "断弧",
    "石门", "天窗长廊", "立像柱廊", "名字闪电", "石柱", "光茧和光门", "光门", "陨石谷", "丝网星云", "灯廊", "星球", "霓虹柱廊", "线描教堂", "火", "圆门"};
const char* const kGroupNames[kGroups] = {"封面和名字", "走廊和门", "宇宙和天空", "光和粒子"};
constexpr double kPad = 28, kNameWide = 250, kCardWide = 520, kCardTall = 325; // the words' picture: the page, beside it the scenes' names, then what stands on the thrown picture
static_assert(kShown == 41); // panel.frag has as many beams
constexpr int kHead = 18, kNumbers = 4 * (kHead + kShown); // panel.frag's U
constexpr int kAcross = 8, kDown = (kShown + kAcross - 1) / kAcross, kCellWide = 320, kCellTall = 200; // the scenes' pictures in one
struct Set { const char* name; Choices::Perf perf; };
const Set kSets[3] = {{"省电", {1, 600, 0, 60, 600, 75, 0}}, {"均衡", {1, 600, 0, 120, 1200, 100, 0}}, {"最好", {1, 600, 0, 0, 2400, 100, 0}}};
const int kFps[4] = {60, 120, 240, 0}, kSharp[5] = {50, 75, 100, 125, 150}, kSmooth[5] = {0, 1, 2, 4, 8};
constexpr int kFewest = 100, kMostOfAll = 4000, kLeastCap = 600; // thousands
// The sliders go by how many times as many, in steps one can say.
int steps(double thousands) { const int by = thousands < 1000 ? 50 : 100; return int(std::lround(thousands / by)) * by; }
QString many(int thousands) { return !Words::english() ? QString::fromUtf8("%1 万").arg(thousands / 10) : thousands < 1000 ? QStringLiteral("%1k").arg(thousands) : QStringLiteral("%1M").arg(thousands / 1000.0, 0, 'g', 3); }
QFont font(double size, int weight = QFont::Normal)
{
    QFont f;
    if (Words::english()) f.setFamilies({QStringLiteral("Segoe UI"), QStringLiteral("Microsoft YaHei UI")});
    else f.setFamilies({QStringLiteral("Microsoft YaHei UI"), QStringLiteral("Segoe UI")});
    f.setPixelSize(int(size));
    f.setWeight(QFont::Weight(weight));
    f.setHintingPreference(QFont::PreferNoHinting);
    return f;
}
QString text(const char* s) { return Words::of(s); }
}

// The rates that go into the screen's: every picture of the screen, every second one ...
std::vector<int> Panel::rates(double hz)
{
    std::vector<int> out{0};
    for (int k = 2; k <= 4; ++k) if (hz / k > 29.4) out.push_back(int(std::lround(hz / k)));
    if (hz / 4 > 45) out.push_back(int(std::lround(hz / std::max(5.0, std::round(hz / 30)))));
    return out;
}

Choices::Perf Choices::thrifty(Perf p)
{
    p.mode = 1; p.rate = 60; p.most = 600;
    p.sharp = std::min(p.sharp, 75);
    p.smooth = p.smooth == 0 ? 2 : std::min(p.smooth, 2);
    return p;
}

void Choices::load(const QString& file)
{
    const QSettings s(file, QSettings::IniFormat);
    const QStringList off = s.value("off").toStringList();
    for (int k = 0; k < kScenes; ++k) on[k] = !off.contains(QLatin1String(sceneName(Scene(k)))); // what is new is on
    order = std::clamp(s.value("order", 0).toInt(), 0, 2);
    // Not chosen yet: Chinese where the settings are older than the English words, else as Windows has it.
    const QString words = s.value("language").toString();
    english = !words.isEmpty() ? words == QLatin1String("en") : s.contains("order") ? false : !Words::systemIsChinese();
    Words::useEnglish(english);
    perf.fps = s.value("fps", 0).toInt();
    perf.fps = perf.fps <= 0 ? 0 : std::clamp(perf.fps, 30, 500);
    const int part = std::clamp(s.value("particles", 100).toInt(), 10, 100), sharpness = std::clamp(s.value("sharpness", 100).toInt(), 25, 100);
    if (s.contains("mode")) {
        perf.mode = s.value("mode", 1).toInt() != 0;
        perf.many = std::clamp(s.value("thousands", 600).toInt(), kFewest, kMostOfAll);
        perf.rate = s.value("rate", 0).toInt();
        perf.rate = perf.rate <= 0 ? 0 : std::clamp(perf.rate, 24, 500);
        perf.most = std::clamp(s.value("thousandsMost", 2400).toInt(), kLeastCap, kMostOfAll);
        perf.sharp = std::clamp(s.value("clarity", 100).toInt(), 50, 150);
        perf.smooth = s.value("smooth", 0).toInt();
        if (std::find(std::begin(kSmooth), std::end(kSmooth), perf.smooth) == std::end(kSmooth)) perf.smooth = 0;
        hint = s.value("hint", 0).toInt();
    } else if (part != 100 || sharpness != 100 || perf.fps != 0) { // of a version before the two ways, and changed by hand: stays as it was
        perf.mode = 0;
        perf.many = std::max(kFewest, 6 * part);
        perf.sharp = std::max(50, sharpness);
        hint = 1;
    }
    thrift = s.value("saveOnBattery", 1).toInt() != 0;
    hdr = s.value("hdr", 1).toInt() != 0;
    high = std::clamp(s.value("highlights", 1).toInt(), 0, 2);
    wide = s.value("wide", 1).toInt() != 0;
    sand = s.value("startSand", 1).toInt() != 0;
    guess = s.value("guessBeat", 0).toInt() != 0;
    remember = s.value("rememberSongs", 1).toInt() != 0;
    calm = s.value("fewerFlashes", 0).toInt() != 0;
    warned = s.value("warned", 0).toInt();
    shownHow = s.value("panelSeen", 0).toInt() != 0;
    flicker = s.value("strobe", 0).toInt() != 0; // (until round 136 "flicker", on by itself: too much)
    for (int k = 0; k < 2; ++k) {
        const QString at = QLatin1String(k ? "next" : "desk");
        keys[k].mods = s.value(at + "KeyMods", keys[k].mods).toInt() & 15;
        keys[k].vk = std::clamp(s.value(at + "Key", keys[k].vk).toInt(), 0, 254);
        keys[k].name = s.value(at + "KeyName", keys[k].name).toString();
    }
    deskScreen = std::clamp(s.value("deskScreen", 0).toInt(), 0, 1);
    deskRest = s.value("deskRest", 1).toInt() != 0;
    deskStart = s.value("deskStart", 0).toInt() != 0;
    updates = std::clamp(s.value("updates", int(Update::Tell)).toInt(), 0, 3);
    updateSkip = s.value("updateSkip").toString();
    updateLast = s.value("updateLast", 0).toLongLong();
}
void Choices::save(const QString& file) const
{
    QSettings s(file, QSettings::IniFormat);
    QStringList off;
    for (int k = 0; k < kScenes; ++k) if (!on[k] && !shelved(Scene(k))) off << QLatin1String(sceneName(Scene(k)));
    s.setValue("off", off);
    s.setValue("order", order);
    s.setValue("language", english ? "en" : "zh");
    s.setValue("fps", perf.fps);
    // Versions before the two ways read these.
    s.setValue("particles", perf.mode ? 100 : std::clamp(perf.many / 6, 10, 100));
    s.setValue("sharpness", std::min(perf.sharp, 100));
    s.setValue("mode", perf.mode);
    s.setValue("thousands", perf.many);
    s.setValue("rate", perf.rate);
    s.setValue("thousandsMost", perf.most);
    s.setValue("clarity", perf.sharp);
    s.setValue("smooth", perf.smooth);
    s.setValue("saveOnBattery", thrift);
    s.setValue("hint", hint);
    s.setValue("hdr", hdr);
    s.setValue("highlights", high);
    s.setValue("wide", wide);
    s.setValue("startSand", sand);
    s.setValue("guessBeat", guess);
    s.setValue("rememberSongs", remember);
    s.setValue("fewerFlashes", calm);
    s.setValue("warned", warned);
    s.setValue("panelSeen", shownHow);
    s.setValue("strobe", flicker);
    for (int k = 0; k < 2; ++k) {
        const QString at = QLatin1String(k ? "next" : "desk");
        s.setValue(at + "KeyMods", keys[k].mods);
        s.setValue(at + "Key", keys[k].vk);
        s.setValue(at + "KeyName", keys[k].name);
    }
    s.setValue("deskScreen", deskScreen);
    s.setValue("deskRest", deskRest);
    s.setValue("deskStart", deskStart);
    s.setValue("updates", updates);
    s.setValue("updateSkip", updateSkip);
    s.setValue("updateLast", updateLast);
}

void Panel::setNow(const Now& n)
{
    const bool same = n.scene == now_ && n.forced == forced_ && (tab_ != 1 || (n.fps == state_.fps && n.thousands / 10 == state_.thousands / 10 && n.smooth == state_.smooth && n.sharp == state_.sharp && n.slow == state_.slow))
                   && n.hz == state_.hz && n.battery == state_.battery && n.saving == state_.saving && n.onIt == state_.onIt && n.lowered == state_.lowered;
    if (!same) dirty_ = true;
    now_ = n.scene; forced_ = n.forced; state_ = n;
}

void Panel::step(double dt, const QSizeF& window, double ratio)
{
    notice.step(dt, window, ratio, mouse_, QVector3D(float(accent_.redF()), float(accent_.greenF()), float(accent_.blueF())));
    { static double since = 0; since += dt; counted_ += dt; for (double& a : lampAt_) a += dt; if (open_ && tab_ == 5 && since > 1 / 61.0) { since = 0; dirty_ = true; } }
    if (window != window_ || ratio != ratio_) { window_ = window; ratio_ = ratio; dirty_ = true; }
    auto glide = [&](double& v, double to, double seconds) { if (v == to) return false; v += (to - v) * (1 - std::exp(-dt / seconds)); if (std::abs(v - to) < 0.002) v = to; return true; };
    glide(slide_, open_ ? 1 : 0, open_ ? 0.15 : 0.075);
    seen_ += dt;
    glide(button_, !open_ && seen_ < 2.5 ? 1 : 0, 0.10);
    fetchAtlas();
    time_ += dt;
    { // the loops go by the song's beat; where it stands still, on by themselves
        const double by = state_.beat - beatWas_;
        beatWas_ = state_.beat;
        loopAt_ = std::fmod(loopAt_ + (by > 0 && by < 0.5 ? by : dt * 1.8), 4.0);
        if (by > 0 && by < 0.5) { double off = std::fmod(state_.beat - loopAt_ + 400.0, 4.0); if (off > 2) off -= 4; loopAt_ = std::fmod(loopAt_ + off * (1 - std::exp(-dt / 0.2)) + 4.0, 4.0); }
    }
    burstAt_ += dt;
    openAt_ += dt;
    closeAt_ += dt;
    dropAt_ += dt;
    if (dropsWas_ >= 0 && state_.drops > dropsWas_ && open_ && tab_ == 0) dropAt_ = 0;
    dropsWas_ = state_.drops;
    if (burstAt_ > 1.3) burst_ = -1;
    // The cover's first colour, bright enough to be read.
    {
        QVector3D c = state_.palette[0];
        const float most = std::max({c.x(), c.y(), c.z(), 0.02f});
        c = c / most * 0.80f + QVector3D(0.20f, 0.20f, 0.20f);
        const QColor to = QColor::fromRgbF(c.x(), c.y(), c.z());
        if (std::abs(to.red() - accent_.red()) + std::abs(to.green() - accent_.green()) + std::abs(to.blue() - accent_.blue()) > 9) { accent_ = to; dirty_ = true; }
    }
    if (state_.kick > 0.25f && kickAge_ > 0.12) { kickAge_ = 0; kickWas_ = state_.kick; } else kickAge_ += dt;
    kick_ = std::max(kick_ * std::exp(-dt / 0.16), double(state_.kick));
    if (!open_ && slide_ <= 0) { seenCard_ = 0; shown_ = pointed_ = -1; page_ = tab_ == 0; if (closeAt_ > 0.7) { long_.fill(0); name_.fill(0); } return; }
    scrollTo_ = std::clamp(scrollTo_, 0.0, most_);
    if (std::abs(scroll_ - scrollTo_) > 0.3) { glide(scroll_, scrollTo_, 0.06); dirty_ = true; } else if (scroll_ != scrollTo_) { scroll_ = scrollTo_; dirty_ = true; }
    for (int k = 0; k < kScenes; ++k) { double v = knob_[k]; if (glide(v, choices.on[k] ? 1 : 0, 0.07)) knob_[k] = float(v); }
    glide(page_, tab_ == 0 ? 1 : 0, 0.07);
    // Which one is thrown. It stays while the mouse is on its picture.
    const bool held = byHand_ < 0 && tab_ == 0 && open_ && seenCard_ > 0.3 && card().contains(mouse_);
    if (!held) pointed_ = tab_ != 0 || !open_ ? -1 : byHand_ >= 0 ? byHand_ : placeUnder(mouse_);
    if (burstAt_ < 1.0) pointed_ = -1; // the picture is on its way over the window
    if (pointed_ >= 0 && pointed_ != shown_) { before_ = seenCard_ > 0.05 ? shown_ : -1; if (before_ < 0) cardY_ = -1; shown_ = pointed_; mix_ = before_ < 0 ? 1 : 0; dirty_ = true; }
    fetchFilm();
    glide(seenCard_, pointed_ >= 0 ? 1 : 0, pointed_ >= 0 ? 0.07 : 0.11);
    if (seenCard_ <= 0) { shown_ = before_ = -1; cardY_ = -1; }
    if (mix_ < 1) mix_ = std::min(1.0, mix_ + dt / 0.20);
    { // it hangs a little turned towards the one who looks, and follows the mouse
        const QRectF c = card();
        const bool on = shown_ >= 0 && c.contains(mouse_);
        const double x = on ? (mouse_.x() - c.center().x()) / c.width() : 0.14 * std::sin(time_ * 0.55), y = on ? (mouse_.y() - c.center().y()) / c.height() : 0.16 * std::sin(time_ * 0.43 + 1);
        glide(yaw_, 0.20 - 0.42 * x, 0.12);
        glide(pitch_, 0.34 * y, 0.12);
    }
    if (shown_ >= 0) {
        const double tall = card().height(), to = std::clamp(rowAt(shown_) - tall * 0.5, 24.0, std::max(24.0, full() - tall - 24));
        if (cardY_ < 0) cardY_ = to; else if (!held) glide(cardY_, to, 0.06);
    }
    // How long each beam is: the bass below, the high sounds above, each with a will of its own; a drum runs through all of them upwards.
    const int now = now_ < 0 ? -1 : placeOf(Scene(now_));
    const double rest = tab_ == 0 && open_ && placeUnder(mouse_) >= 0 ? 0.35 : 1; // calmer while one chooses
    const Rows w = rows();
    for (int k = 0; k < kShown; ++k) {
        const double u = (k + 0.5) / kShown, h = std::fmod(std::sin(k * 12.9898 + 4.1) * 43758.5453, 1.0);
        auto near_to = [&](double at, double wide) { const double d = (u - at) / wide; return std::exp(-d * d); };
        const double sound = 1.15 * state_.high * near_to(0.10, 0.24) + 1.0 * state_.mid * near_to(0.48, 0.24) + 1.0 * state_.bass * near_to(0.90, 0.24);
        const double will = 0.60 + 0.40 * std::sin(time_ * (1.7 + 1.9 * std::abs(h)) + k * 2.399);
        const double run = kickWas_ * std::exp(-std::pow((u - (1.02 - kickAge_ * 2.6)) / 0.07, 2)) * std::exp(-kickAge_ * 1.5);
        // (Until the evening of 2027-01-01 they went 165 with the sound and 70 with a drum, and the names with them: nobody could read those.)
        double stands = 92 + 78 * std::abs(h), bright = 0.66 + 0.24 * sound * will + 0.20 * run;
        const double moves = rest * (13 * std::min(1.1, sound) * will + 6 * run);
        if (pointed_ >= 0) { const double d = (k - pointed_) * w.pitch / 34; stands += 30 * std::exp(-d * d); bright *= 0.72 + 0.5 * std::exp(-d * d); }
        if (k == now) { stands = std::max(stands, 150.0) + 40; bright = 1.15 + 0.15 * kick_; }
        const double on = knob_[int(kList[k])];
        stands = 26 + (stands - 26) * (k == now ? 1 : on);
        bright *= k == now ? 1 : 0.16 + 0.84 * on;
        if (k == pointed_) { stands = std::max(stands, 176.0); bright = 1.25; }
        double to = stands + moves * (k == now ? 1 : on);
        if (dropAt_ < 2) { // the drop: a light goes through all of them, from the middle outwards
            const double a = dropAt_ - 0.0035 * std::abs(k - kShown / 2), s = a > 0 ? std::exp(-std::pow(a / 0.62, 2.0)) : 0;
            to += 16 * s;
            bright += 0.55 * s * (0.3 + 0.7 * on);
        }
        { const double at = stands + 20; if (name_[k] <= 0) name_[k] = float(at); name_[k] += float((at - name_[k]) * (1 - std::exp(-dt / 0.10))); }
        const double v = long_[k], slow = to > v ? 0.05 : 0.16;
        long_[k] = float(v + (to - v) * (1 - std::exp(-dt / slow)));
        light_[k] = float(light_[k] + (bright - light_[k]) * (1 - std::exp(-dt / 0.06)));
    }
    if (dirty_) paint();
}

Panel::Rows Panel::rows() const
{
    const double top = 92, room = std::max(60.0, full() - top - 128), gap = room > 420 ? 24 : room > 250 ? 8 : 4, pitch = (room - (kGroups - 1) * gap) / kShown;
    return {top + (room > 420 ? 16 : 0), room > 420 ? pitch - 16.0 / kShown : pitch, gap, std::min(pitch * 0.62, pitch - 1.5)};
}
int Panel::placeUnder(const QPointF& at) const
{
    const Rows w = rows();
    if (at.x() < 0 || at.x() > kWide) return -1;
    for (int g = 0; g < kGroups; ++g) {
        const double y = at.y() - w.top - g * w.gap;
        const int k = int(std::floor(y / w.pitch));
        if (k >= kGroupFrom[g] && k < kGroupFrom[g + 1]) return k;
    }
    return -1;
}
QRectF Panel::card() const
{
    const double wide = std::clamp(window_.width() - kWide - 30, 160.0, kCardWide), tall = wide * kCardTall / kCardWide;
    return QRectF(kWide + 4, cardY_, wide, tall);
}

int Panel::pointed(const QPointF& in) const
{
    for (size_t k = 0; k < hits_.size(); ++k) if (hits_[k].at.contains(in)) return int(k);
    return -1;
}
bool Panel::move(const QPointF& at)
{
    seen_ = 0;
    if (at != mouse_) byHand_ = -1;
    const bool was = over(mouse_);
    mouse_ = at;
    if (drag_ >= 0) { drag(at.x()); return true; }
    const bool is = over(at);
    const int on = is ? pointed(at) : -1; // drawn again only when something else is under the mouse
    if (was != is || on != under_) dirty_ = true;
    under_ = on;
    return is;
}
bool Panel::wheel(const QPointF& at, double by)
{
    if (notice.warning()) return true;
    if (!over(at)) return false;
    if (tab_ == 0) { turned_ += by; while (std::abs(turned_) >= 120) { key(turned_ > 0 ? -1 : 1); turned_ -= turned_ > 0 ? 120 : -120; } return true; }
    scrollTo_ = std::clamp(scrollTo_ - by * 0.9, 0.0, most_);
    return true;
}
bool Panel::press(const QPointF& at)
{
    mouse_ = at;
    if (notice.warning()) { notice.press(at); return true; }
    if (!open_) {
        const QPointF d = at - QPointF(34, 34);
        if (d.x() * d.x() + d.y() * d.y() > 24 * 24) return false;
        setOpen(true);
        return true;
    }
    if (!over(at)) return false;
    if (tab_ == 0) {
        if (shown_ >= 0 && seenCard_ > 0.3 && card().contains(at)) { // on the picture: its lower right corner says whether it comes by itself
            const QPointF in = at - card().bottomRight();
            if (in.x() > -130 && in.y() > -44) act({{}, Switch, int(kList[shown_])}); else launch(shown_);
            return true;
        }
        if (const int k = placeUnder(at); k >= 0) { launch(k); return true; }
    }
    const QPointF in = at;
    for (const Hit& h : std::vector<Hit>(hits_)) if (h.at.contains(in)) { act(h); break; }
    return true;
}
void Panel::launch(int place)
{
    const bool there = now_ >= 0 && place == placeOf(Scene(now_));
    if (!there) { // (the one that is on has nothing to come from)
        burst_ = place;
        burstAt_ = 0;
        burstFrom_ = place == shown_ && seenCard_ > 0.1 ? card() : QRectF(0, rowAt(place) - rows().thick / 2, 200, rows().thick);
    }
    act({{}, Play, int(kList[place])});
}
bool Panel::key(int step)
{
    if (!open_ || tab_ != 0) return false;
    const int from = byHand_ >= 0 ? byHand_ : pointed_ >= 0 ? pointed_ : now_ >= 0 ? placeOf(Scene(now_)) - (step > 0 ? 1 : -1) : -1;
    byHand_ = ((from + step) % kShown + kShown) % kShown;
    dirty_ = true;
    return true;
}
bool Panel::enter()
{
    if (!open_ || tab_ != 0 || shown_ < 0) return false;
    launch(shown_);
    return true;
}
bool Panel::pressRight(const QPointF& at)
{
    if (notice.warning()) return true;
    if (!over(at)) return false;
    mouse_ = at;
    const int k = tab_ != 0 ? -1 : shown_ >= 0 && seenCard_ > 0.3 && card().contains(at) ? shown_ : placeUnder(at);
    if (k >= 0) act({{}, Switch, int(kList[k])});
    return true;
}
void Panel::drums(float kick, float snare, float hat)
{
    const float v[3] = {kick, snare, hat};
    for (int k = 0; k < 3; ++k) if (v[k] > 0) { lamp_[k] = std::max(0.45f, std::min(1.f, v[k])); lampAt_[k] = 0; }
}

// Along a slider: what it stands at is shown at once and taken when it is let go.
void Panel::drag(double x)
{
    const int least = drag_ == Most ? kLeastCap : kFewest;
    const double v = std::clamp((x - track_.left()) / std::max(1.0, track_.width()), 0.0, 1.0);
    const int to = std::clamp(steps(least * std::pow(double(kMostOfAll) / least, v)), least, kMostOfAll);
    if (to != slidTo_) { slidTo_ = to; dirty_ = true; }
}
Choices::Perf& Panel::mine()
{
    if (!state_.onIt) return choices.perf;
    if (!choices.awayByHand) { choices.away = Choices::thrifty(choices.perf); choices.awayByHand = true; state_.saving = false; }
    return choices.away;
}
void Panel::release()
{
    if (drag_ < 0) return;
    const bool most = drag_ == Most;
    const int was = most ? shown().most : shown().many;
    drag_ = -1;
    dirty_ = true;
    if (was == slidTo_) return;
    (most ? mine().most : mine().many) = slidTo_;
    choices.hint = 0;
    if (changed) changed();
}
void Panel::act(const Hit& h)
{
    dirty_ = true;
    if (h.what >= Preset && h.what <= Smooth) choices.hint = 0;
    switch (h.what) {
    case Close: setOpen(false); return;
    case Tab: if (tab_ == h.which) return; tab_ = h.which; scroll_ = scrollTo_ = 0; recording_ = -1; forgetting_ = strongly_ = 0; counted_ = 9; return;
    case Play: if (play) play(h.which); return;
    case Auto: if (play) play(-1); return;
    case Order_: choices.order = h.which; break;
    case All: choices.on.fill(true); break;
    case None: choices.on.fill(false); break;
    case Switch: choices.on[h.which] = !choices.on[h.which]; break;
    case Preset: { Choices::Perf& to = mine(); const Choices::Perf was = to; to = kSets[h.which].perf; to.many = was.many; to.fps = was.fps; break; }
    case Mode: mine().mode = h.which; break;
    case Fps: mine().fps = h.which; break;
    case Rate: mine().rate = h.which; break;
    case Many: case Most: drag_ = h.what; track_ = h.at; slidTo_ = h.what == Most ? shown().most : shown().many; drag(mouse_.x()); return;
    case Sharp: mine().sharp = h.which; break;
    case Smooth: mine().smooth = h.which; break;
    case Thrift: choices.thrift = h.which; break;
    case Hdr: choices.hdr = h.which; break;
    case High: choices.high = h.which; break;
    case Wide: choices.wide = h.which; break;
    case Sand: choices.sand = h.which; break;
    case Guess: choices.guess = h.which; break;
    case Remember: choices.remember = h.which; forgetting_ = 0; break;
    case Forget: if (!forgetting_) { forgetting_ = 1; return; } forgetting_ = 0; counted_ = 9; if (forget) forget(); return;
    case Flicker: // 0 fewer flashes, 1 as it is, 2 as hard as in the shows: that one is asked for twice
        if (h.which == 2 && !choices.flicker && !strongly_) { strongly_ = 1; return; }
        strongly_ = 0; choices.calm = h.which == 0; choices.flicker = h.which == 2; break;
    case DeskNow: recording_ = -1; if (desk) desk(); return;
    case KeyRecord: recording_ = recording_ == h.which ? -1 : h.which; keyNote_[h.which].clear(); return;
    case KeyOff: recording_ = -1; choices.keys[h.which] = {}; keyNote_[h.which].clear(); if (keyChanged) keyChanged(); break;
    case DeskScreen: choices.deskScreen = h.which; break;
    case DeskRest: choices.deskRest = h.which; break;
    case DeskStart: choices.deskStart = h.which; break;
    case Updates: choices.updates = h.which; break;
    case Language: choices.english = h.which != 0; Words::useEnglish(choices.english); if (keyChanged) keyChanged(); break; // (what stands beside the keys is written anew)
    case Wished: if (wish) wish(h.which); return;
    }
    if (changed) changed();
}

// The scenes' pictures, read on another thread and put into one; for each where its brightest strip is.
void Panel::fetchAtlas()
{
    if (coming_.valid() && coming_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) { auto got = coming_.get(); atlas_ = std::move(got.first); dirty_ = true; }
    if (coming2_.valid() && coming2_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) stripes_ = coming2_.get();
    if (asked_) return;
    asked_ = true;
    coming2_ = std::async(std::launch::async, [] { return QImage(QStringLiteral(":/thumbs/loops/strips.jpg")).convertToFormat(QImage::Format_RGB32); });
    coming_ = std::async(std::launch::async, [] {
        std::pair<QImage, std::array<float, kShown>> out;
        out.second.fill(0.5f);
        { // the letters' files are read here, not when the side bar opens (a quarter of a second)
            QImage a(64, 64, QImage::Format_ARGB32_Premultiplied);
            QPainter p(&a);
            for (int weight : {int(QFont::Normal), int(QFont::DemiBold)}) { p.setFont(font(13, weight)); p.drawText(QRectF(0, 0, 64, 64), 0, QString::fromUtf8("效果 Ab")); }
        }
        out.first = QImage(kAcross * kCellWide, kDown * kCellTall, QImage::Format_ARGB32_Premultiplied);
        out.first.fill(Qt::black);
        QPainter p(&out.first);
        for (int k = 0; k < kShown; ++k) {
            const QImage one = QImage(QStringLiteral(":/thumbs/%1.jpg").arg(QLatin1String(sceneName(kList[k])))).convertToFormat(QImage::Format_RGB32);
            out.second[size_t(k)] = 0.5f;
            if (one.isNull()) continue;
            p.drawImage(QRect(k % kAcross * kCellWide, k / kAcross * kCellTall, kCellWide, kCellTall), one);
        }
        return out;
    });
}

// The loop of the one that is thrown, read on another thread. What the one before had goes on meanwhile.
void Panel::fetchFilm()
{
    if (shown_ >= 0 && filmOf_[0] != shown_ && filmOf_[0] >= 0 && filmOf_[0] == before_ && filmOf_[1] != before_) { // it becomes the one before
        std::swap(film_[0], film_[1]);
        std::swap(loops_[0], loops_[1]);
        std::swap(filmOf_[0], filmOf_[1]);
        std::swap(filmThere_[0], filmThere_[1]);
        filmOf_[0] = -1;
        made_ = -1;
    }
    if (film_coming_.valid() && film_coming_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        auto got = film_coming_.get();
        if (got.first == shown_) { loops_[0] = std::move(got.second); filmOf_[0] = got.first; filmThere_[0] = 1; }
    }
    if (shown_ >= 0 && filmOf_[0] != shown_) {
        filmThere_[0] = 0;
        if (!film_coming_.valid()) film_coming_ = std::async(std::launch::async, [k = shown_] { return std::pair(k, QImage(QStringLiteral(":/thumbs/loops/%1.jpg").arg(QLatin1String(sceneName(kList[k])))).convertToFormat(QImage::Format_RGB32)); });
    }
}

void Panel::paint()
{
    dirty_ = false;
    fresh_ = true;
    hits_.clear();
    const QSizeF size(kWide, full());
    const QSize want(qRound((kWide + kNameWide + kCardWide) * ratio_), qRound(std::max(full(), kCardTall) * ratio_));
    if (want.isEmpty()) return;
    if (image_.size() != want) image_ = QImage(want, QImage::Format_ARGB32_Premultiplied);
    image_.fill(Qt::transparent);
    QPainter p(&image_);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    p.scale(ratio_, ratio_);
    const QPointF mouse = over(mouse_) ? mouse_ : QPointF(-99, -99);
    const QColor strong(242, 244, 247), weak(235, 238, 242, 150), light = accent_;
    auto thin = [&](double a) { QColor c = light; c.setAlphaF(float(a)); return c; };
    const double left = kPad, right = size.width() - kPad, wide = right - left;
    auto say = [&](const QRectF& r, int flags, const QString& t, const QFont& f, const QColor& c) { p.setFont(f); p.setPen(c); p.drawText(r, flags, t); };
    auto hot = [&](const QRectF& r) { return r.contains(mouse); };
    // The one shape here: light that comes from the left and dies away, with a hard bright head where it begins.
    auto beam = [&](const QRectF& r, double much) {
        QLinearGradient to(r.left(), 0, r.right(), 0);
        to.setColorAt(0, thin(much)); to.setColorAt(0.55, thin(much * 0.36)); to.setColorAt(1, thin(0));
        p.fillRect(r, to);
        p.fillRect(QRectF(r.left(), r.top(), 2, r.height()), QColor(255, 255, 255, int(255 * std::min(1.0, much + 0.35))));
    };
    auto under = [&](double x, double y, double w) { // below the chosen word
        QLinearGradient glow(0, y - 7, 0, y + 1);
        glow.setColorAt(0, thin(0)); glow.setColorAt(1, thin(0.30));
        p.fillRect(QRectF(x, y - 7, w, 8), glow);
        p.fillRect(QRectF(x, y, w, 2), thin(1));
    };
    QRectF area(0, 0, size.width(), size.height());
    auto reach = [&](const QRectF& a, What what, int which) { if (const QRectF b = a.intersected(area); !b.isEmpty()) hits_.push_back({b, what, which}); };
    // One of several: plain words in a line, a stroke of light under the chosen one. They come closer and get smaller where they do not fit.
    auto row = [&](double y, const QStringList& names, int which, What what, const std::vector<int>& values, double most = 14, double x0 = -1, double room = -1) {
        if (x0 < 0) { x0 = left; room = wide; }
        double points = most, between = 22, sum = 0;
        auto need = [&](const QString& n) { return QFontMetricsF(font(points, QFont::DemiBold)).horizontalAdvance(n); };
        for (;;) {
            sum = 0;
            for (const QString& n : names) sum += need(n);
            if (sum + between * (names.size() - 1) <= room) break;
            if (between > 12) between -= 2; else if (points > 10) points -= 1; else break;
        }
        for (int k = 0; k < names.size(); ++k) {
            const double w = need(names[k]);
            const QRectF r(x0, y, w, 26), all = r.adjusted(-between / 2, -2, between / 2, 6);
            const bool is = k == which;
            say(r.adjusted(0, 0, 8, 0), Qt::AlignLeft | Qt::AlignVCenter, names[k], font(points, is ? QFont::DemiBold : QFont::Normal), is ? strong : hot(all) ? QColor(242, 244, 247, 225) : weak);
            if (is) under(x0, y + 27, w);
            reach(all, what, values[size_t(k)]);
            x0 += w + between;
        }
    };
    auto button = [&](const QRectF& r, const QString& t, What what, int which, double much = 0.16) {
        beam(r, hot(r) ? much + 0.22 : much);
        say(r.adjusted(14, 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft, t, font(13, much > 0.3 ? QFont::DemiBold : QFont::Normal), strong);
        reach(r, what, which);
    };

    row(34, {text("效果"), text("听歌"), text("性能"), text("显示"), text("壁纸"), text("更新")}, tab_ == 0 ? 0 : tab_ == 5 ? 1 : tab_ + 1, Tab, {0, 5, 1, 2, 3, 4}, 15, left, wide - 30);
    if (update && update->news()) { p.setPen(Qt::NoPen); p.setBrush(QColor(80, 235, 128)); p.drawEllipse(QPointF(right - 34, 36), 3, 3); }
    {
        const QRectF close(right - 14, 30, 34, 34);
        p.setPen(QPen(hot(close) ? strong : weak, 1.6, Qt::SolidLine, Qt::FlatCap));
        const QPointF c = close.center();
        p.drawLine(c + QPointF(-5, -5), c + QPointF(5, 5));
        p.drawLine(c + QPointF(-5, 5), c + QPointF(5, -5));
        hits_.push_back({close, Close, 0});
    }

    area = QRectF(0, 76, size.width(), size.height() - 76);
    if (tab_ != 0) p.setClipRect(area);
    if (tab_ == 0) {
        most_ = 0;
        const Rows w = rows();
        const int now = now_ < 0 ? -1 : placeOf(Scene(now_));
        int many = 0;
        for (Scene s : kList) many += choices.on[size_t(s)];
        // The groups' names stand in the gaps, the scenes' beside the page: the shader lays each of them at the end of its beam.
        if (w.gap > 20) for (int g = 0; g < kGroups; ++g) say(QRectF(left, rowAt(kGroupFrom[g]) - w.pitch / 2 - 20, wide, 18), Qt::AlignVCenter, text(kGroupNames[g]), font(11), QColor(235, 238, 242, 120));
        const double letters = std::clamp(std::floor(w.pitch * 0.74), 9.0, 15.0);
        for (int k = 0; k < kShown; ++k) {
            const bool on = choices.on[size_t(kList[k])], is = k == now;
            if (w.pitch < 11) break; // no room for words: the mouse brings them
            say(QRectF(kWide + 2, rowAt(k) - 12, kNameWide - 4, 24), Qt::AlignVCenter | Qt::AlignLeft, text(kNames[int(kList[k])]), font(is ? std::max(13.0, letters + 1) : letters, is ? QFont::DemiBold : QFont::Normal), is ? strong : QColor(235, 238, 242, on ? 190 : 80));
        }
        const double y = size.height() - 108;
        if (forced_ >= 0) { // a scene was asked for: it stays until one says otherwise
            const QRectF r(0, y, kWide - 40, 30);
            beam(r, hot(r) ? 0.62 : 0.42);
            const QFont f = font(13), g = font(13, QFont::DemiBold);
            const QString back = text("恢复自动");
            const double need = QFontMetricsF(g).horizontalAdvance(back);
            say(QRectF(left, r.top(), need + 4, 30), Qt::AlignVCenter | Qt::AlignLeft, back, g, strong);
            say(QRectF(left + need + 14, r.top(), wide - need - 14, 30), Qt::AlignVCenter | Qt::AlignLeft, QFontMetricsF(f).elidedText(text("停在「%1」").arg(text(kNames[int(goesWith(Scene(forced_)))])), Qt::ElideRight, wide - need - 14), f, weak);
            reach(r, Auto, 0);
        } else say(QRectF(left, y, wide, 30), Qt::AlignVCenter, text("自动切换时"), font(12), weak);
        row(y + 34, {text("跟着曲风"), text("随机"), text("按顺序")}, choices.order, Order_, {0, 1, 2}, 13);
        {
            const QFont f = font(12);
            const double b = QFontMetricsF(f).horizontalAdvance(text("全取消")), a = QFontMetricsF(f).horizontalAdvance(text("全选"));
            const QRectF none(right - b, y + 72, b, 24), all(none.left() - 18 - a, y + 72, a, 24);
            say(QRectF(left, y + 72, wide, 24), Qt::AlignVCenter, many ? text("已开 %1 / %2").arg(many).arg(kShown) : text("只显示封面"), f, weak);
            say(all.adjusted(-2, 0, 4, 0), Qt::AlignVCenter, text("全选"), f, hot(all) ? strong : weak);
            say(none.adjusted(-2, 0, 4, 0), Qt::AlignVCenter, text("全取消"), f, hot(none) ? strong : weak);
            reach(all.adjusted(-8, -4, 8, 6), All, 0);
            reach(none.adjusted(-8, -4, 8, 6), None, 0);
        }
        if (shown_ >= 0) { // on the thrown picture
            const double x = kWide + kNameWide, cw = kCardWide, ch = kCardTall;
            const int k = int(kList[shown_]);
            const bool on = choices.on[size_t(k)], is = shown_ == now;
            say(QRectF(x + 20, ch - 92, cw - 40, 54), Qt::AlignLeft | Qt::AlignVCenter, text(kNames[k]), font(40, QFont::Bold), QColor(255, 255, 255));
            say(QRectF(x + 21, ch - 37, cw - 160, 20), Qt::AlignLeft | Qt::AlignVCenter, is ? (forced_ >= 0 ? text("停在这里") : text("正在放")) : text("点一下就放"), font(13), QColor(255, 255, 255, 190));
            const QPointF at = (mouse_ - card().topLeft()) * (cw / std::max(1.0, card().width()));
            const bool near_it = card().contains(mouse_) && at.x() > cw - 130 && at.y() > ch - 44;
            cornered_ = near_it;
            const QFont f = font(13, QFont::DemiBold);
            const QString t = on ? text("会自动出现") : text("不自动出现");
            const double need = QFontMetricsF(f).horizontalAdvance(t);
            say(QRectF(x + cw - 20 - need, ch - 37, need + 2, 20), Qt::AlignLeft | Qt::AlignVCenter, t, f, QColor(255, 255, 255, near_it ? 255 : on ? 215 : 140));
            if (on || near_it) p.fillRect(QRectF(x + cw - 20 - need, ch - 15, need, 2), on ? thin(1) : QColor(255, 255, 255, 90));
        }
        } else if (tab_ == 4) {
        double y = 100 - scroll_;
        auto title = [&](const char* t) { say(QRectF(left, y, wide, 22), Qt::AlignVCenter, text(t), font(12), weak); y += 24; };
        auto words = [&](const QString& t, const QColor& c, double size = 12, int weight = QFont::Normal) {
            const QFont f = font(size, weight);
            const double tall = QFontMetricsF(f).boundingRect(QRectF(0, 0, wide - 4, 900), Qt::TextWordWrap, t).height();
            say(QRectF(left, y, wide - 4, tall + 2), Qt::AlignLeft | Qt::TextWordWrap, t, f, c);
            y += tall + 8;
        };
        auto press = [&](const QRectF& r, const QString& t, Wish w, bool main) {
            beam(r, (main ? 0.42 : 0.16) + (hot(r) ? 0.2 : 0));
            say(r.adjusted(14, 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft, t, font(13, main ? QFont::DemiBold : QFont::Normal), strong);
            reach(r, Wished, w);
        };
        const QColor soft = thin(1), bad(255, 170, 150);
        const Update::State state = update ? update->state() : Update::Idle;
        const bool own = !update || update->own();
        words(text("现在是 %1 版%2").arg(Update::version(), own ? text("，自己编译的") : QString()), strong, 14, QFont::DemiBold);
        if (update && !update->came().isEmpty()) words(text("已经从 %1 更新到这一版。").arg(update->came()), soft);
        y += 4;
        const bool offered = update && (state == Update::Found || state == Update::Fetching || state == Update::Ready || (state == Update::Failed && !update->offer().version.isEmpty()));
        if (offered) {
            const Update::Offer& o = update->offer();
            const bool unwanted = o.version == choices.updateSkip;
            words(text("有新版本 %1%2").arg(o.version, o.date.isEmpty() ? QString() : text("（%1）").arg(o.date)), strong, 14, QFont::DemiBold);
            for (const QString& one : Words::english() && !o.en.isEmpty() ? o.en : o.zh) words(text("· ") + one, weak);
            y += 2;
            if (state == Update::Fetching) {
                p.fillRect(QRectF(left, y + 6, wide, 2), QColor(255, 255, 255, 46));
                p.fillRect(QRectF(left, y + 6, std::max(6.0, wide * update->part() / 100), 2), thin(1));
                y += 18;
                words(text("正在下载，%1%").arg(update->part()), weak);
            } else {
                if (own) words(text("这个程序是自己编译的，更新不会动它。想要新版，到下载页拿。"), weak);
                else if (!o.whole) words(text("这次要重新下载整个程序，到下载页拿。"), weak);
                const double half = (wide - 8) / 2;
                if (own || !o.whole) press(QRectF(left, y, wide, 36), text("打开下载页"), Page, true);
                else if (state == Update::Ready) press(QRectF(left, y, wide, 36), text("安装并重新打开"), Put, true);
                else press(QRectF(left, y, wide, 36), o.size > 0 ? text("下载（%1 MB）").arg(std::max(1, qRound(o.size / 1048576.0))) : text("下载"), Get, true);
                y += 44;
                if (unwanted) { press(QRectF(left, y, wide, 32), text("不再跳过这一版"), Again, false); }
                else if (own || !o.whole) press(QRectF(left, y, wide, 32), text("跳过这一版"), Leave, false);
                else { press(QRectF(left, y, half, 32), text("跳过这一版"), Leave, false); press(QRectF(left + half + 8, y, half, 32), text("打开下载页"), Page, false); }
                y += 42;
                if (state == Update::Ready && choices.updates == Update::Install) words(text("已经下载好，关掉程序时会自动装上。"), weak);
            }
        } else if (state == Update::Installed) words(text("已经装好，重新打开就是新版本。"), soft, 13);
        else {
            press(QRectF(left, y, wide, 36), state == Update::Asking ? text("正在检查…") : text("立即检查"), Ask, false);
            y += 44;
            if (state == Update::Newest) words(text("已经是最新版本。"), soft);
        }
        if (state == Update::Failed) words(Words::of(update->error()), bad);
        y += 4;
        title("有新版本时");
        const std::vector<int> can = own ? std::vector<int>{0, 1} : std::vector<int>{0, 1, 2, 3};
        QStringList names;
        for (int k : can) names << text(k == 0 ? "不检查" : k == 1 ? "只提醒" : k == 2 ? "先下载好" : "退出时装");
        row(y, names, std::min(choices.updates, int(can.size()) - 1), Updates, can);
        y += 42;
        words(choices.updates == 0 ? text("不联网，也不提醒。上面的“立即检查”还能用。") : choices.updates == 1 || own ? text("每天最多看一次有没有新版本。有的话，左上角的按钮上会有一个绿点。")
              : choices.updates == 2 ? text("有新版本就在后台下载，装不装由你点。") : text("在后台下载，你关掉程序时装上。Windows 关机时不装。"), weak);
        if (update && update->canGoBack()) {
            y += 6;
            title("不喜欢这一版？");
            press(QRectF(left, y, wide, 32), text("回到 %1 版").arg(update->previous()), Back, false);
            y += 40;
            words(text("会重新打开程序，并且不再提醒现在这一版。你的设置和 logo 不变。"), weak);
        }
        need_ = y + scroll_ + 8;
        most_ = std::max(0.0, need_ - full());
    } else if (tab_ == 5) { // how it listens
        double y = 100 - scroll_;
        auto title = [&](const char* t) { say(QRectF(left, y, wide, 22), Qt::AlignVCenter, text(t), font(12), weak); y += 24; };
        auto words = [&](const QString& t, const QColor& c) {
            const QFont f = font(12);
            const double tall = QFontMetricsF(f).boundingRect(QRectF(0, 0, wide - 2, 500), Qt::TextWordWrap, t).height();
            say(QRectF(left, y, wide - 2, tall + 2), Qt::AlignLeft | Qt::TextWordWrap, t, f, c);
            y += tall + 8;
        };
        title("听到的鼓");
        static const char* kDrums[3] = {"底鼓", "军鼓", "踩镲"};
        for (int k = 0; k < 3; ++k) { // a bar of light for each, long in the moment it is heard
            const double on = lamp_[k] * std::exp(-lampAt_[k] / 0.11);
            say(QRectF(left, y, 50, 24), Qt::AlignVCenter, text(kDrums[k]), font(13), on > 0.25 ? strong : weak);
            beam(QRectF(0, y + 24, kWide * 0.10 + (kWide - 40) * 0.90 * on, 3), 0.10 + 0.85 * on);
            y += 34;
        }
        y += 8;
        title("鼓点怎么来（按 L 也能切换）");
        row(y, {text("只听"), text("听＋猜")}, choices.guess, Guess, {0, 1});
        y += 40;
        words(choices.guess ? text("听到的鼓之外，还会算出拍子：歌里听不清的鼓按拍子补上，换场景对齐小节。") : text("听到鼓才动，听不到就不动，一下都不补。"), weak);
        y += 10;
        title("记住听过的歌");
        row(y, {text("开"), text("关")}, choices.remember ? 0 : 1, Remember, {1, 0});
        y += 40;
        words(text("第二次放同一首歌时，会提前知道哪里蓄力、哪里爆发，场景跟着整首歌排。只在这台电脑上记低中高音的强弱数字，不存声音，最多 50 MB。"), weak);
        if (choices.remember && !song_.isEmpty()) words(song_, strong);
        if (counted_ > 2 && shelf) { counted_ = 0; count_ = shelf(); }
        say(QRectF(left, y, wide, 24), Qt::AlignVCenter, text("已记 %1 首，%2 MB").arg(count_.songs).arg(double(count_.bytes) / 1048576, 0, 'f', 1), font(12), weak);
        if (count_.songs) {
            const QString t = forgetting_ ? text("再点一次，全部清空") : text("清空"); const QFont f = font(12, forgetting_ ? QFont::DemiBold : QFont::Normal);
            const double w = QFontMetricsF(f).horizontalAdvance(t) + 2; const QRectF r(right - w, y, w, 24);
            say(r.adjusted(-2, 0, 4, 0), Qt::AlignVCenter, t, f, hot(r) || forgetting_ ? strong : weak); reach(r, Forget, 0);
        }
        y += 34;
        need_ = y + scroll_ + 8;
        most_ = std::max(0.0, need_ - full());
    } else if (tab_ == 3) {
        double y = 100 - scroll_;
        auto title = [&](const char* t) { say(QRectF(left, y, wide, 22), Qt::AlignVCenter, text(t), font(12), weak); y += 24; };
        auto words = [&](const QString& t, const QColor& c) {
            const QFont f = font(12);
            const double tall = QFontMetricsF(f).boundingRect(QRectF(0, 0, wide - 2, 500), Qt::TextWordWrap, t).height();
            say(QRectF(left, y, wide - 2, tall + 2), Qt::AlignLeft | Qt::TextWordWrap, t, f, c);
            y += tall + 8;
        };
        const QRectF go(left, y, wide, 40);
        beam(go, hot(go) ? 0.66 : 0.46);
        say(go.adjusted(16, 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft, text("设为壁纸"), font(14, QFont::DemiBold), strong);
        reach(go, DeskNow, 0);
        y += 50;
        words(text("画面会铺满一个屏幕，放在桌面图标后面。你的壁纸不会被改，退出后桌面照旧。按快捷键或点任务栏右下角的图标回到窗口。"), weak);
        // The keys work anywhere in Windows, also while it is the wallpaper.
        for (int which = 0; which < 2; ++which) {
            title(which ? "下一个效果的快捷键（在哪儿都能按）" : "壁纸的快捷键（在哪儿都能按，开或关）");
            const Choices::Hot& hk = choices.keys[which];
            const bool now = recording_ == which;
            const QRectF shown(left, y, wide - 132, 34), change(right - 126, y + 2, 64, 30), off(right - 58, y + 2, 58, 30);
            beam(shown, now ? 0.5 : 0.14);
            say(shown.adjusted(14, 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft, now ? text("按下新的组合…") : hk.vk ? hk.name : text("没有"), font(14, QFont::DemiBold), now || hk.vk ? strong : weak);
            reach(shown, KeyRecord, which);
            say(change, Qt::AlignCenter, now ? text("取消") : text("更改"), font(13), hot(change) ? strong : weak); reach(change, KeyRecord, which);
            say(off, Qt::AlignCenter, text("不用"), font(13), hot(off) ? strong : weak); reach(off, KeyOff, which);
            y += 42;
            if (now) words(text("要带 Ctrl、Alt 或 Win。Esc 取消。"), weak);
            if (!keyNote_[which].isEmpty()) words(keyNote_[which], QColor(255, 170, 150));
            y += 4;
        }
        title("放在哪个屏幕");
        row(y, {text("窗口所在的"), text("主屏幕")}, choices.deskScreen, DeskScreen, {0, 1});
        y += 46;
        title("被全屏或最大化的窗口挡住时");
        row(y, {text("暂停省电"), text("照常")}, choices.deskRest ? 0 : 1, DeskRest, {1, 0});
        y += 46;
        title("打开 Atom Player 时直接设为壁纸");
        row(y, {text("否"), text("是")}, choices.deskStart, DeskStart, {0, 1});
        y += 46;
        need_ = y + scroll_ + 8;
        most_ = std::max(0.0, need_ - full());
    } else if (tab_ == 2) {
        double y = 100 - scroll_;
        auto title = [&](const char* t) { say(QRectF(left, y, wide, 22), Qt::AlignVCenter, text(t), font(12), weak); y += 24; };
        say(QRectF(left, y, wide, 22), Qt::AlignVCenter, QString::fromUtf8("语言 / Language"), font(12), weak); // in both: whoever cannot read the one finds the other
        y += 24;
        row(y, {QString::fromUtf8("中文"), QStringLiteral("English")}, choices.english, Language, {0, 1});
        y += 46;
        title("HDR");
        row(y, {text("自动"), text("关闭")}, choices.hdr ? 0 : 1, Hdr, {1, 0});
        y += 46;
        title("高光亮度（只在 HDR 里有用）");
        row(y, {text("柔和"), text("标准"), text("最亮")}, choices.high, High, {0, 1, 2});
        y += 46;
        title("广色域");
        row(y, {text("自动"), text("关闭")}, choices.wide ? 0 : 1, Wide, {1, 0});
        y += 46;
        title("启动动画（风吹散沙子）");
        row(y, {text("开"), text("关")}, choices.sand ? 0 : 1, Sand, {1, 0});
        y += 46;
        title("闪光");
        row(y, {text("减少"), text("正常"), text("强")}, choices.flicker ? 2 : choices.calm ? 0 : 1, Flicker, {0, 1, 2});
        y += 38;
        {
            const QString t = strongly_ ? text("“强”会像现场那样快速频闪，光敏的人不要打开。再点一次“强”确认。") : choices.flicker ? text("会像现场那样快速频闪。光敏的人请选“减少”。") : choices.calm ? text("所有场景、彩蛋和侧边栏都压住快闪。能降低风险，但不能保证完全安全。") : text("光敏的人请选“减少”。");
            const QFont f = font(12); const double tall = QFontMetricsF(f).boundingRect(QRectF(0, 0, wide - 2, 500), Qt::TextWordWrap, t).height();
            say(QRectF(left, y, wide - 2, tall + 2), Qt::AlignLeft | Qt::TextWordWrap, t, f, strongly_ ? QColor(255, 190, 150) : weak); y += tall + 16;
        }
        for (int k = 0; k < told_.size(); ++k) { // the first line stands out
            const QFont f = font(k ? 12 : 13);
            const double tall = QFontMetricsF(f).boundingRect(QRectF(0, 0, wide - 2, 500), Qt::TextWordWrap, told_[k]).height();
            say(QRectF(left, y, wide - 2, tall + 2), Qt::AlignLeft | Qt::TextWordWrap, told_[k], f, k ? weak : strong);
            y += tall + 6;
        }
        need_ = y + scroll_ + 8;
        most_ = std::max(0.0, need_ - full());
    } else {
        const Choices::Perf shown = this->shown();
        double y = 100 - scroll_;
        auto title = [&](const char* t) { say(QRectF(left, y, wide, 22), Qt::AlignVCenter, text(t), font(12), weak); y += 24; };
        auto words = [&](const QString& t, const QColor& c, double size = 12) {
            const QFont f = font(size);
            const double tall = QFontMetricsF(f).boundingRect(QRectF(0, 0, wide - 4, 500), Qt::TextWordWrap, t).height();
            say(QRectF(left, y, wide - 4, tall + 2), Qt::AlignLeft | Qt::TextWordWrap, t, f, c);
            y += tall + 8;
        };
        auto at = [](auto&& list, int v) { int k = 0; for (int one : list) { if (one == v) return k; ++k; } return -1; };
        // Its number stands to the right of its name.
        auto slider = [&](const char* name, What what, int value) {
            const int least = what == Most ? kLeastCap : kFewest, now = drag_ == what ? slidTo_ : value;
            say(QRectF(left, y, wide, 22), Qt::AlignVCenter, text(name), font(12), weak);
            say(QRectF(left, y, wide - 4, 22), Qt::AlignVCenter | Qt::AlignRight, many(now), font(13, QFont::DemiBold), strong);
            y += 24;
            const QRectF all(left, y, wide, 34), track = all;
            const double v = std::clamp(std::log(double(now) / least) / std::log(double(kMostOfAll) / least), 0.0, 1.0), x = track.left() + track.width() * v;
            p.fillRect(QRectF(left, all.center().y() - 1, wide, 2), QColor(255, 255, 255, 46));
            {
                QLinearGradient to(left, 0, x, 0);
                to.setColorAt(0, thin(0.25)); to.setColorAt(1, thin(1));
                p.fillRect(QRectF(left, all.center().y() - 1, x - left, 2), to);
            }
            const bool held = drag_ == what || (drag_ < 0 && QRectF(x - 14, all.top(), 28, 34).contains(mouse));
            const double tall = held ? 24 : 18;
            QLinearGradient glow(x - 26, 0, x, 0);
            glow.setColorAt(0, thin(0)); glow.setColorAt(1, thin(0.45));
            p.fillRect(QRectF(x - 26, all.center().y() - tall / 2, 26, tall), glow);
            p.fillRect(QRectF(x - 1.5, all.center().y() - tall / 2, 3, tall), QColor(255, 255, 255));
            reach(all, what, 0);
            y += 40;
        };
        title("一键设置");
        int set = -1;
        QStringList names;
        for (int k = 0; k < 3; ++k) {
            names << text(kSets[k].name);
            Choices::Perf same = kSets[k].perf;
            same.many = shown.many; same.fps = shown.fps;
            if (same == shown) set = k;
        }
        row(y, names, set, Preset, {0, 1, 2});
        y += 46;
        title("方式");
        row(y, {text("画面优先"), text("流畅优先")}, shown.mode, Mode, {0, 1});
        y += 40;
        words(shown.mode ? text("帧率固定，粒子随显卡的余力自动增减。") : text("粒子数量固定，帧率看显卡有多快。"), weak);
        y += 2;
        if (choices.hint && !state_.saving) { words(text("这是你以前的设置，照旧保留。想让程序自己调，选“流畅优先”。"), thin(1)); y += 2; }
        if (shown.mode) {
            title("每秒几帧");
            const std::vector<int> all = rates(state_.hz);
            QStringList said{text("跟随屏幕")};
            for (size_t k = 1; k < all.size(); ++k) said << QString::number(all[k]);
            const int every = shown.rate <= 0 ? 1 : std::max(1, int(std::lround(state_.hz / shown.rate)));
            int nearest = 0;
            for (size_t k = 1; k < all.size(); ++k) if (std::abs(state_.hz / every - all[k]) < std::abs(state_.hz / every - (nearest ? all[size_t(nearest)] : state_.hz))) nearest = int(k);
            row(y, said, nearest, Rate, all);
            y += 46;
            slider("粒子最多加到", Most, shown.most);
        } else {
            slider("粒子数量", Many, shown.many);
            title("帧率上限");
            row(y, {"60", "120", "240", text("跟随屏幕")}, at(kFps, shown.fps), Fps, {60, 120, 240, 0});
            y += 46;
        }
        title("清晰度");
        row(y, {"50%", "75%", "100%", "125%", "150%"}, at(kSharp, shown.sharp), Sharp, {50, 75, 100, 125, 150});
        y += 46;
        title("抗锯齿（屏幕墙和凤凰用得到）");
        QStringList smooth{text("自动"), text("关")};
        std::vector<int> smoothTo{0, 1};
        for (int n : smooths_) if (n > 1) { smooth << text("%1 倍").arg(n); smoothTo.push_back(n); }
        row(y, smooth, at(smoothTo, shown.smooth), Smooth, smoothTo);
        y += 46;
        if (state_.battery) {
            title("用电池时自动省电");
            row(y, {text("开"), text("关")}, choices.thrift ? 0 : 1, Thrift, {1, 0});
            y += 46;
        }
        y += 4;
        words(text("现在每秒 %1 帧，%2粒子").arg(state_.fps).arg(many(state_.thousands)), strong, 13);
        if (state_.onIt) words(state_.saving ? text("正在用电池，暂时换成省电的设置。插上电源后恢复；现在也可以改，只在用电池时算数。") : text("正在用电池，按你刚才改的来。插上电源后恢复原来的设置。"), thin(1));
        if (state_.slow && !shown.mode) words(text("显卡跟不上这么多粒子，没到设定的帧率。想更流畅，把粒子调少，或者选“流畅优先”。"), QColor(255, 190, 150));
        if (state_.lowered && shown.mode) {
            QStringList what;
            if (state_.sharp < shown.sharp) what << text("清晰度降到 %1%").arg(state_.sharp);
            if (state_.solid) what << (state_.smooth > 1 ? text("抗锯齿降到 %1 倍").arg(state_.smooth) : text("抗锯齿关掉了"));
            if (!what.isEmpty()) words(text("为了保住帧率，") + what.join(text("，")) + text("。"), weak);
        }
        words(text("帧率越高越耗电。没有音乐时最多 60 帧。"), weak);
        need_ = y + scroll_ + 8;
        most_ = std::max(0.0, need_ - full());
    }
}

bool Panel::init(QRhi* rhi, QRhiRenderPassDescriptor* pass)
{
    rhi_ = rhi;
    pass_ = pass;
    for (int k = 0; k < kScenes; ++k) knob_[k] = choices.on[k] ? 1.f : 0.f;
    numbers_.reset(rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, kNumbers * 4));
    return numbers_->create() && notice.init(rhi, pass);
}

void Panel::upload(QRhiResourceUpdateBatch* u, const Stage& stage, const QSize& pixels)
{
    pixels_ = pixels;
    notice.upload(u, pixels, stage.output().format == Output::Linear, stage.output().white);
    if (!numbers_ || (slide_ <= 0 && button_ <= 0 && closeAt_ >= 0.7)) return;
    QRhiTexture* const live = state_.live == 2 && stage.dome.picture() ? stage.dome.picture() : stage.blurred(0);
    const QSize size = image_.isNull() ? QSize(1, 1) : image_.size();
    bool again = !srb_ || made_ != stage.made() || live != source_;
    source_ = live;
    if (!pictures_ || !atlas_.isNull()) {
        QImage a = atlas_;
        if (a.isNull()) { a = QImage(1, 1, QImage::Format_ARGB32_Premultiplied); a.fill(Qt::black); }
        pictures_.reset(rhi_->newTexture(QRhiTexture::BGRA8, a.size()));
        pictures_->create();
        u->uploadTexture(pictures_.get(), a);
        atlas_ = {};
        again = true;
    }
    auto bring = [&](Own<QRhiTexture>& to, QImage& from) {
        if (to && from.isNull()) return;
        QImage a = std::move(from);
        from = {};
        if (a.isNull()) { a = QImage(1, 1, QImage::Format_RGB32); a.fill(Qt::black); }
        if (!to || to->pixelSize() != a.size()) { to.reset(rhi_->newTexture(QRhiTexture::BGRA8, a.size())); to->create(); again = true; }
        u->uploadTexture(to.get(), a);
    };
    bring(strips_, stripes_);
    for (int k = 0; k < 2; ++k) bring(film_[k], loops_[size_t(k)]);
    if (!words_ || words_->pixelSize() != size) {
        words_.reset(rhi_->newTexture(QRhiTexture::BGRA8, size));
        words_->create();
        again = true;
        fresh_ = true;
    }
    if (fresh_) {
        fresh_ = false;
        if (image_.isNull()) { QImage none(1, 1, QImage::Format_ARGB32_Premultiplied); none.fill(Qt::transparent); u->uploadTexture(words_.get(), none); }
        else u->uploadTexture(words_.get(), image_);
    }
    if (again) {
        made_ = stage.made();
        using B = QRhiShaderResourceBinding;
        srb_.reset(rhi_->newShaderResourceBindings());
        srb_->setBindings({B::uniformBuffer(0, B::FragmentStage, numbers_.get()), B::sampledTexture(1, B::FragmentStage, live, stage.sampler()), B::sampledTexture(3, B::FragmentStage, pictures_.get(), stage.sampler()), B::sampledTexture(4, B::FragmentStage, strips_.get(), stage.sampler()), B::sampledTexture(5, B::FragmentStage, film_[0].get(), stage.sampler()), B::sampledTexture(6, B::FragmentStage, film_[1].get(), stage.sampler()), B::sampledTexture(2, B::FragmentStage, words_.get(), stage.sampler())});
        srb_->create();
    }
    if (!pipe_) {
        auto load = [](const char* name) { QFile f(QStringLiteral(":/shaders/%1.qsb").arg(QLatin1String(name))); return f.open(QIODevice::ReadOnly) ? QShader::fromSerialized(f.readAll()) : QShader(); };
        pipe_.reset(rhi_->newGraphicsPipeline());
        QRhiGraphicsPipeline::TargetBlend over;
        over.enable = true;
        over.srcColor = over.srcAlpha = QRhiGraphicsPipeline::One;
        over.dstColor = over.dstAlpha = QRhiGraphicsPipeline::OneMinusSrcAlpha;
        pipe_->setTargetBlends({over});
        pipe_->setFlags(QRhiGraphicsPipeline::UsesScissor);
        pipe_->setShaderStages({{QRhiShaderStage::Vertex, load("full.vert")}, {QRhiShaderStage::Fragment, load("panel.frag")}});
        pipe_->setShaderResourceBindings(srb_.get());
        pipe_->setRenderPassDescriptor(pass_);
        if (!pipe_->create()) { pipe_.reset(); return; }
    }
    const double r = ratio_;
    const QPointF d = mouse_ - QPointF(34, 34);
    const Rows w = rows();
    const QRectF c = card();
    const int now = now_ < 0 ? -1 : placeOf(Scene(now_));
    auto clean = [](QVector3D v) { const float most = std::max({v.x(), v.y(), v.z(), 0.02f}); return v / most; };
    const QVector3D p0 = clean(state_.palette[0]), p1 = clean(state_.palette[1]);
    float n[kNumbers] = {float(pixels.width()), float(pixels.height()), stage.output().format == Output::Linear ? 1.f : 0.f, stage.output().white,
                         float(slide_), float(button_), float(r), float(std::fmod(time_, 3600.0)),
                         34.f, 34.f, d.x() * d.x() + d.y() * d.y() < 24 * 24 ? 1.f : 0.f, update && update->news() ? 1.f : 0.f,
                         float(w.top), float(w.pitch), float(w.gap), float(w.thick),
                         float(kGroupFrom[1]), float(kGroupFrom[2]), float(kGroupFrom[3]), float(page_),
                         float(c.x()), float(cardY_ < 0 ? 0 : cardY_), float(c.width()), float(c.height()),
                         float(std::max(0, shown_)), float(std::max(0, before_)), float(mix_), float(shown_ < 0 ? 0 : seenCard_),
                         float(now), burst_ < 0 ? float(state_.live) : 0.f, float(kick_), float(shown_ < 0 ? 0 : rowAt(shown_)),
                         p0.x(), p0.y(), p0.z(), state_.bass, p1.x(), p1.y(), p1.z(), state_.high,
                         float(size.width() / r), float(size.height() / r), float(kWide), float(kNameWide),
                         float(kAcross), float(kDown), float(kCardWide), float(kCardTall), accent_.redF(), accent_.greenF(), accent_.blueF(), float(kShown),
                         float(loopAt_ * 6), (shown_ >= 0 && filmOf_[0] == shown_) || (burst_ >= 0 && filmOf_[0] == burst_) ? 1.f : 0.f, before_ >= 0 && filmOf_[1] == before_ ? 1.f : 0.f, burst_ < 0 ? 9.f : float(burstAt_),
                         float(burstFrom_.x()), float(burstFrom_.y()), float(burstFrom_.width()), float(burstFrom_.height()),
                         float(std::max(0, burst_)), float(std::min(9.0, dropAt_)), 0.f, 0.f,
                         float(yaw_), float(pitch_), 0.f, 0.f,
                         float(std::min(9.0, openAt_)), float(std::min(9.0, closeAt_)), state_.live ? 1.f : 0.f, 0.f};
    for (int k = 0; k < kShown; ++k) { float* to = n + 4 * (kHead + k); to[0] = long_[size_t(k)]; to[1] = light_[size_t(k)]; to[2] = strip_[size_t(k)]; to[3] = name_[size_t(k)]; }
    u->updateDynamicBuffer(numbers_.get(), 0, sizeof n, n);
}

void Panel::draw(QRhiCommandBuffer* cb)
{
    struct Last { Notice& n; QRhiCommandBuffer* cb; ~Last() { n.draw(cb); } } last{notice, cb}; // over the side bar
    if (!pipe_ || !srb_ || (slide_ <= 0 && button_ <= 0 && closeAt_ >= 0.7)) return;
    const int wide = slide_ > 0 ? qRound((seenCard_ > 0 ? card().right() + 260 : kWide + 230) * ratio_) : qRound(150 * ratio_), all = whole() ? pixels_.width() : 0, tall = slide_ > 0 || whole() ? pixels_.height() : qRound(90 * ratio_);
    cb->setGraphicsPipeline(pipe_.get());
    cb->setViewport(QRhiViewport(0, 0, float(pixels_.width()), float(pixels_.height())));
    cb->setScissor(QRhiScissor(0, std::max(0, pixels_.height() - tall), std::min(std::max(wide, all), pixels_.width()), std::min(tall, pixels_.height())));
    cb->setShaderResources(srb_.get());
    cb->draw(3);
}
