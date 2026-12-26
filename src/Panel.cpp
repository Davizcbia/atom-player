#include "Panel.h"
#include <QFile>
#include <QPainter>
#include <QPainterPath>
#include <QFontMetricsF>
#include <QSettings>
#include <QStringList>
#include <cmath>

namespace {
// In the order of Scene; the keys are those of Window::keyPressEvent.
const char* const kNames[kScenes] = {"封面成形", "封面漂浮", "爆裂", "拱门", "沙化", "细丝", "碗", "垂线", "圆环", "穹顶", "喷泉", "纸屑", "烟柱", "歌手 logo", "星流", "光球", "云团", "音箱",
    "光球尘雾", "旋涡之眼", "旷野", "舞台灯", "封面屏幕墙", "光速", "光环隧道", "黑洞", "双星系", "烟花球", "极光", "光环和羽毛", "光绳", "连线光球", "电流网", "粒子球", "流线场", "断弧"};
const char kKeys[] = "123456789QWERTYUIOPASDGHJKLZXCVBN,./";
static_assert(sizeof kKeys - 1 == kScenes);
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
    if (window != window_ || ratio != ratio_) { window_ = window; ratio_ = ratio; dirty_ = true; }
    auto glide = [&](double& v, double to, double seconds) { if (v == to) return false; v += (to - v) * (1 - std::exp(-dt / seconds)); if (std::abs(v - to) < 0.002) v = to; return true; };
    glide(slide_, open_ ? 1 : 0, 0.075);
    seen_ += dt;
    glide(button_, !open_ && seen_ < 2.5 ? 1 : 0, 0.10);
    if (!open_ && slide_ <= 0) return;
    scrollTo_ = std::clamp(scrollTo_, 0.0, most_);
    if (std::abs(scroll_ - scrollTo_) > 0.3) { glide(scroll_, scrollTo_, 0.06); dirty_ = true; } else if (scroll_ != scrollTo_) { scroll_ = scrollTo_; dirty_ = true; }
    for (int k = 0; k < kScenes; ++k) { double v = knob_[k]; if (glide(v, choices.on[k] ? 1 : 0, 0.05)) { knob_[k] = float(v); dirty_ = true; } }
    if (dirty_) paint();
}

bool Panel::move(const QPointF& at)
{
    seen_ = 0;
    const bool was = over(mouse_);
    mouse_ = at;
    if (drag_ >= 0) { drag(at.x() - box().x()); return true; }
    const bool is = over(at);
    if (was || is) dirty_ = true;
    return is;
}
bool Panel::wheel(const QPointF& at, double by)
{
    if (!over(at)) return false;
    scrollTo_ = std::clamp(scrollTo_ - by * 0.9, 0.0, most_);
    return true;
}
bool Panel::press(const QPointF& at)
{
    mouse_ = at;
    if (!open_) {
        const QPointF d = at - QPointF(34, 34);
        if (d.x() * d.x() + d.y() * d.y() > 24 * 24) return false;
        setOpen(true);
        return true;
    }
    if (!over(at)) return false;
    const QPointF in = at - box().topLeft();
    for (const Hit& h : std::vector<Hit>(hits_)) if (h.at.contains(in)) { act(h); break; }
    return true;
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
    case Tab: tab_ = h.which; scroll_ = scrollTo_ = 0; recording_ = -1; return;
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
    case Many: case Most: drag_ = h.what; track_ = h.at.adjusted(12, 0, -12, 0); slidTo_ = h.what == Most ? shown().most : shown().many; drag(mouse_.x() - box().x()); return;
    case Sharp: mine().sharp = h.which; break;
    case Smooth: mine().smooth = h.which; break;
    case Thrift: choices.thrift = h.which; break;
    case Hdr: choices.hdr = h.which; break;
    case High: choices.high = h.which; break;
    case Wide: choices.wide = h.which; break;
    case Sand: choices.sand = h.which; break;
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

void Panel::paint()
{
    dirty_ = false;
    fresh_ = true;
    hits_.clear();
    const QSizeF size = box().size();
    const QSize want(qRound(size.width() * ratio_), qRound(size.height() * ratio_));
    if (want.isEmpty()) return;
    if (image_.size() != want) image_ = QImage(want, QImage::Format_RGBA8888_Premultiplied);
    image_.setDevicePixelRatio(ratio_);
    image_.fill(Qt::transparent);
    QPainter p(&image_);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    const QPointF mouse = over(mouse_) ? mouse_ - box().topLeft() : QPointF(-99, -99);
    const QColor strong(235, 238, 242), weak(235, 238, 242, 150), fill(255, 255, 255, 26), chosen(255, 255, 255, 64), green(52, 188, 90);
    const double left = 16, right = size.width() - 16, wide = right - left;
    auto say = [&](const QRectF& r, int flags, const QString& t, const QFont& f, const QColor& c) { p.setFont(f); p.setPen(c); p.drawText(r, flags, t); };
    auto slab = [&](const QRectF& r, double radius, const QColor& c) { p.setPen(Qt::NoPen); p.setBrush(c); p.drawRoundedRect(r, radius, radius); };
    auto hot = [&](const QRectF& r) { return r.contains(mouse); };
    // What is below the pages' names. In a low window all of it moves with the wheel, otherwise only the list.
    QRectF area(0, 0, size.width(), size.height());
    const bool low = size.height() < 520;
    auto reach = [&](const QRectF& a, What what, int which) { if (const QRectF b = a.intersected(area); !b.isEmpty()) hits_.push_back({b, what, which}); };
    // One of several: they share a row.
    auto row = [&](double y, const QStringList& names, int which, What what, const std::vector<int>& values) {
        const QRectF all(left, y, wide, 34);
        slab(all, 17, fill);
        if (Words::english()) { // words are of very different lengths: each as wide as it needs, the rest shared; smaller if they do not fit
            double size = 13, sum = 0;
            auto need = [&](const QString& n) { return QFontMetricsF(font(size, QFont::DemiBold)).horizontalAdvance(n); };
            for (; size > 10.5; size -= 1) { sum = 0; for (const QString& n : names) sum += need(n) + 10; if (sum <= wide - 6) break; }
            // Equal parts where every word fits into one.
            const double even = (wide - 6) / names.size();
            bool equal = true;
            for (const QString& n : names) equal &= need(n) + 10 <= even;
            double from = left + 3;
            for (int k = 0; k < names.size(); ++k) {
                const double each = equal ? even : need(names[k]) + 10 + (wide - 6 - sum) / names.size();
                const QRectF r(from, y + 3, each, 28);
                from += each;
                if (k == which) slab(r, 14, chosen); else if (hot(r)) slab(r, 14, QColor(255, 255, 255, 18));
                say(r, Qt::AlignCenter, names[k], font(size, k == which ? QFont::DemiBold : QFont::Normal), k == which ? strong : weak);
                reach(r, what, values[size_t(k)]);
            }
            return;
        }
        double parts = 0, from = left + 3; // among five, one with a long name is wider
        auto part = [&](const QString& n) { return names.size() > 4 && n.size() > 3 && n[0].unicode() > 255 ? 1.45 : 1.0; };
        for (const QString& n : names) parts += part(n);
        for (int k = 0; k < names.size(); ++k) {
            const double each = (wide - 6) / parts * part(names[k]);
            const QRectF r(from, y + 3, each, 28);
            from += each;
            if (k == which) slab(r, 14, chosen); else if (hot(r)) slab(r, 14, QColor(255, 255, 255, 18));
            say(r, Qt::AlignCenter, names[k], font(13, k == which ? QFont::DemiBold : QFont::Normal), k == which ? strong : weak);
            reach(r, what, values[size_t(k)]);
        }
    };
    auto button = [&](const QRectF& r, const QString& t, What what) { slab(r, r.height() / 2, hot(r) ? chosen : fill); say(r, Qt::AlignCenter, t, font(13), strong); reach(r, what, 0); };

    say(QRectF(left + 2, 12, 200, 32), Qt::AlignVCenter | Qt::AlignLeft, QStringLiteral("Atom Player"), font(17, QFont::DemiBold), strong);
    const QRectF close(right - 30, 13, 30, 30);
    slab(close, 15, hot(close) ? chosen : fill);
    p.setPen(QPen(strong, 1.6, Qt::SolidLine, Qt::RoundCap));
    const QPointF c = close.center();
    p.drawLine(c + QPointF(-4.5, -4.5), c + QPointF(4.5, 4.5));
    p.drawLine(c + QPointF(-4.5, 4.5), c + QPointF(4.5, -4.5));
    hits_.push_back({close, Close, 0});
    { // the language, on every page: whoever cannot read the one finds the other
        const QRectF all(right - 30 - 10 - 96, 14, 96, 28);
        slab(all, 14, fill);
        for (int k = 0; k < 2; ++k) {
            const QRectF r(all.left() + 2 + k * 46, 16, 46, 24);
            const bool is = choices.english == (k == 1);
            if (is) slab(r, 12, chosen); else if (hot(r)) slab(r, 12, QColor(255, 255, 255, 18));
            QFont f = font(12, is ? QFont::DemiBold : QFont::Normal);
            if (!k) f.setFamilies({QStringLiteral("Microsoft YaHei UI")});
            say(r, Qt::AlignCenter, k ? QStringLiteral("EN") : QString::fromUtf8("中文"), f, is ? strong : weak);
            hits_.push_back({r, Language, k});
        }
    }
    row(54, {text("效果"), text("性能"), text("显示"), text("壁纸"), text("更新")}, tab_, Tab, {0, 1, 2, 3, 4});
    if (update && update->news()) { p.setPen(Qt::NoPen); p.setBrush(green); p.drawEllipse(QPointF(right - 10, 62), 3.4, 3.4); }

    area = QRectF(6, 94, size.width() - 12, size.height() - 94 - 10);
    p.setClipRect(area);
    if (tab_ == 0) {
        double y = 100 - (low ? scroll_ : 0);
        say(QRectF(left + 2, y, wide, 22), Qt::AlignVCenter, text("自动切换时"), font(12), weak);
        row(y + 24, {text("跟着曲风"), text("随机"), text("按顺序")}, choices.order, Order_, {0, 1, 2});
        y += 70;
        int many = 0;
        for (int k = 0; k < kScenes; ++k) many += choices.on[k] && !shelved(Scene(k));
        say(QRectF(left + 2, y, 110, 30), Qt::AlignVCenter, text("已开 %1 / %2").arg(many).arg(kShown), font(12), weak);
        button(QRectF(right - 152, y, 72, 30), text("全选"), All);
        button(QRectF(right - 74, y, 74, 30), text("全取消"), None);
        y += 38;
        if (forced_ >= 0) { // a scene was asked for: it stays until one says otherwise
            const QRectF r(left, y, wide, 34);
            slab(r, 17, hot(r) ? QColor(52, 188, 90, 120) : QColor(52, 188, 90, 80));
            say(r, Qt::AlignCenter, text("停在「%1」，点这里恢复自动").arg(text(kNames[forced_])), font(13), strong);
            reach(r, Auto, 0);
            y += 42;
        } else if (!many) { say(QRectF(left, y, wide, 26), Qt::AlignCenter, text("全部关掉时，只显示封面"), font(12), weak); y += 32; }
        const QRectF list = low ? area : QRectF(6, y, size.width() - 12, size.height() - y - 10);
        const double whole = kShown * kRow + (low ? y + scroll_ - area.top() : 0), first = low ? y : y - scroll_;
        most_ = std::max(0.0, whole - list.height());
        area = list;
        p.save();
        p.setClipRect(list);
        for (int k = 0, place = 0; k < kScenes; ++k) {
            if (shelved(Scene(k))) continue;
            const QRectF r(left - 8, first + place++ * kRow, wide + 16, kRow);
            if (!r.intersects(list)) continue;
            const bool inside = list.contains(mouse);
            const QRectF knob(right - 44, r.center().y() - 12, 42, 24), name(r.left(), r.top(), knob.left() - 8 - r.left(), kRow);
            if (inside && hot(r)) slab(r.adjusted(0, 2, 0, -2), 11, QColor(255, 255, 255, 15));
            const bool now = k == now_;
            if (now) { p.setPen(Qt::NoPen); p.setBrush(green); p.drawEllipse(QPointF(left + 3, r.center().y()), 3.2, 3.2); }
            say(QRectF(left + 14, r.top(), 150, kRow), Qt::AlignVCenter, text(kNames[k]), font(14, now ? QFont::DemiBold : QFont::Normal), choices.on[k] || now ? strong : weak);
            const QRectF key(knob.left() - 34, r.center().y() - 10, 20, 20);
            slab(key, 5, QColor(255, 255, 255, 18));
            say(key, Qt::AlignCenter, QString(QLatin1Char(kKeys[k])), font(11), weak);
            const double v = knob_[k];
            slab(knob, 12, QColor(int(120 + (52 - 120) * v), int(124 + (188 - 124) * v), int(132 + (90 - 132) * v), int(90 + 165 * v)));
            p.setBrush(QColor(236, 238, 240));
            p.drawEllipse(QPointF(knob.left() + 12 + 18 * v, knob.center().y()), 9.6, 9.6);
            reach(knob.adjusted(-6, -9, 10, 9), Switch, k);
            reach(name, Play, k);
        }
        p.restore();
        if (most_ > 0) { // where one is in the list
            const double tall = std::max(30.0, list.height() * list.height() / whole);
            slab(QRectF(size.width() - 8, list.top() + (list.height() - tall) * std::clamp(scroll_ / most_, 0.0, 1.0), 3, tall), 1.5, QColor(255, 255, 255, 60));
        }
    } else if (tab_ == 4) {
        double y = 100 - scroll_;
        auto title = [&](const char* t) { say(QRectF(left + 2, y, wide, 22), Qt::AlignVCenter, text(t), font(12), weak); y += 24; };
        auto words = [&](const QString& t, const QColor& c, double size = 12, int weight = QFont::Normal) {
            const QFont f = font(size, weight);
            const double tall = QFontMetricsF(f).boundingRect(QRectF(0, 0, wide - 4, 900), Qt::TextWordWrap, t).height();
            say(QRectF(left + 2, y, wide - 4, tall + 2), Qt::AlignLeft | Qt::TextWordWrap, t, f, c);
            y += tall + 8;
        };
        auto press = [&](const QRectF& r, const QString& t, Wish w, bool main) {
            slab(r, r.height() / 2, main ? (hot(r) ? QColor(52, 188, 90, 150) : QColor(52, 188, 90, 105)) : hot(r) ? chosen : fill);
            say(r, Qt::AlignCenter, t, font(13, main ? QFont::DemiBold : QFont::Normal), strong);
            reach(r, Wished, w);
        };
        const QColor soft(150, 220, 170), bad(255, 170, 150);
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
                slab(QRectF(left, y + 4, wide, 6), 3, QColor(255, 255, 255, 40));
                slab(QRectF(left, y + 4, std::max(6.0, wide * update->part() / 100), 6), 3, QColor(52, 188, 90, 220));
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
        most_ = std::max(0.0, y + scroll_ + 6 - area.bottom());
    } else if (tab_ == 3) {
        double y = 100 - scroll_;
        auto title = [&](const char* t) { say(QRectF(left + 2, y, wide, 22), Qt::AlignVCenter, text(t), font(12), weak); y += 24; };
        auto words = [&](const QString& t, const QColor& c) {
            const QFont f = font(12);
            const double tall = QFontMetricsF(f).boundingRect(QRectF(0, 0, wide - 2, 500), Qt::TextWordWrap, t).height();
            say(QRectF(left + 2, y, wide - 2, tall + 2), Qt::AlignLeft | Qt::TextWordWrap, t, f, c);
            y += tall + 8;
        };
        const QRectF go(left, y, wide, 40);
        slab(go, 20, hot(go) ? QColor(52, 188, 90, 150) : QColor(52, 188, 90, 105));
        say(go, Qt::AlignCenter, text("设为壁纸"), font(14, QFont::DemiBold), strong);
        reach(go, DeskNow, 0);
        y += 50;
        words(text("画面会铺满一个屏幕，放在桌面图标后面。你的壁纸不会被改，退出后桌面照旧。按快捷键或点任务栏右下角的图标回到窗口。"), weak);
        // The keys work anywhere in Windows, also while it is the wallpaper.
        for (int which = 0; which < 2; ++which) {
            title(which ? "下一个效果的快捷键（在哪儿都能按）" : "壁纸的快捷键（在哪儿都能按，开或关）");
            const Choices::Hot& hk = choices.keys[which];
            const bool now = recording_ == which;
            const QRectF shown(left, y, wide - 132, 34), change(right - 126, y + 2, 64, 30), off(right - 58, y + 2, 58, 30);
            slab(shown, 10, now ? QColor(52, 188, 90, 80) : fill);
            say(shown, Qt::AlignCenter, now ? text("按下新的组合…") : hk.vk ? hk.name : text("没有"), font(14, QFont::DemiBold), now || hk.vk ? strong : weak);
            reach(shown, KeyRecord, which);
            slab(change, 15, hot(change) ? chosen : fill); say(change, Qt::AlignCenter, now ? text("取消") : text("更改"), font(13), strong); reach(change, KeyRecord, which);
            slab(off, 15, hot(off) ? chosen : fill); say(off, Qt::AlignCenter, text("不用"), font(13), strong); reach(off, KeyOff, which);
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
        most_ = std::max(0.0, y + scroll_ + 6 - area.bottom());
    } else if (tab_ == 2) {
        double y = 100 - scroll_;
        auto title = [&](const char* t) { say(QRectF(left + 2, y, wide, 22), Qt::AlignVCenter, text(t), font(12), weak); y += 24; };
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
        y += 50;
        for (int k = 0; k < told_.size(); ++k) { // the first line stands out
            const QFont f = font(k ? 12 : 13);
            const double tall = QFontMetricsF(f).boundingRect(QRectF(0, 0, wide - 2, 500), Qt::TextWordWrap, told_[k]).height();
            say(QRectF(left + 2, y, wide - 2, tall + 2), Qt::AlignLeft | Qt::TextWordWrap, told_[k], f, k ? weak : strong);
            y += tall + 6;
        }
        most_ = std::max(0.0, y + scroll_ + 6 - area.bottom());
    } else {
        const Choices::Perf shown = this->shown();
        double y = 100 - scroll_;
        auto title = [&](const char* t) { say(QRectF(left + 2, y, wide, 22), Qt::AlignVCenter, text(t), font(12), weak); y += 24; };
        auto words = [&](const QString& t, const QColor& c, double size = 12) {
            const QFont f = font(size);
            const double tall = QFontMetricsF(f).boundingRect(QRectF(0, 0, wide - 4, 500), Qt::TextWordWrap, t).height();
            say(QRectF(left + 2, y, wide - 4, tall + 2), Qt::AlignLeft | Qt::TextWordWrap, t, f, c);
            y += tall + 8;
        };
        auto at = [](auto&& list, int v) { int k = 0; for (int one : list) { if (one == v) return k; ++k; } return -1; };
        // Its number stands to the right of its name.
        auto slider = [&](const char* name, What what, int value) {
            const int least = what == Most ? kLeastCap : kFewest, now = drag_ == what ? slidTo_ : value;
            say(QRectF(left + 2, y, wide, 22), Qt::AlignVCenter, text(name), font(12), weak);
            say(QRectF(left + 2, y, wide - 4, 22), Qt::AlignVCenter | Qt::AlignRight, many(now), font(13, QFont::DemiBold), strong);
            y += 24;
            const QRectF all(left, y, wide, 34), track = all.adjusted(12, 0, -12, 0);
            const double v = std::clamp(std::log(double(now) / least) / std::log(double(kMostOfAll) / least), 0.0, 1.0), x = track.left() + track.width() * v;
            slab(QRectF(track.left() - 3, all.center().y() - 3, track.width() + 6, 6), 3, QColor(255, 255, 255, 40));
            slab(QRectF(track.left() - 3, all.center().y() - 3, x - track.left() + 3, 6), 3, QColor(52, 188, 90, 200));
            const bool held = drag_ == what || (drag_ < 0 && QRectF(x - 14, all.top(), 28, 34).contains(mouse));
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(236, 238, 240));
            p.drawEllipse(QPointF(x, all.center().y()), held ? 11 : 9.6, held ? 11 : 9.6);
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
        if (choices.hint && !state_.saving) { words(text("这是你以前的设置，照旧保留。想让程序自己调，选“流畅优先”。"), QColor(150, 220, 170)); y += 2; }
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
        if (state_.onIt) words(state_.saving ? text("正在用电池，暂时换成省电的设置。插上电源后恢复；现在也可以改，只在用电池时算数。") : text("正在用电池，按你刚才改的来。插上电源后恢复原来的设置。"), QColor(150, 220, 170));
        if (state_.slow && !shown.mode) words(text("显卡跟不上这么多粒子，没到设定的帧率。想更流畅，把粒子调少，或者选“流畅优先”。"), QColor(255, 190, 150));
        if (state_.lowered && shown.mode) {
            QStringList what;
            if (state_.sharp < shown.sharp) what << text("清晰度降到 %1%").arg(state_.sharp);
            if (state_.solid) what << (state_.smooth > 1 ? text("抗锯齿降到 %1 倍").arg(state_.smooth) : text("抗锯齿关掉了"));
            if (!what.isEmpty()) words(text("为了保住帧率，") + what.join(text("，")) + text("。"), weak);
        }
        words(text("帧率越高越耗电。没有音乐时最多 60 帧。"), weak);
        most_ = std::max(0.0, y + scroll_ + 6 - area.bottom());
    }
}

bool Panel::init(QRhi* rhi, QRhiRenderPassDescriptor* pass)
{
    rhi_ = rhi;
    pass_ = pass;
    for (int k = 0; k < kScenes; ++k) knob_[k] = choices.on[k] ? 1.f : 0.f;
    numbers_.reset(rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, 64));
    return numbers_->create();
}

void Panel::upload(QRhiResourceUpdateBatch* u, const Stage& stage, const QSize& pixels)
{
    pixels_ = pixels;
    if (!numbers_ || (slide_ <= 0 && button_ <= 0)) return;
    const QSize size = image_.isNull() ? QSize(1, 1) : image_.size();
    bool again = !srb_ || made_ != stage.made();
    if (!words_ || words_->pixelSize() != size) {
        words_.reset(rhi_->newTexture(QRhiTexture::RGBA8, size));
        words_->create();
        again = true;
        fresh_ = true;
    }
    if (fresh_) {
        fresh_ = false;
        if (image_.isNull()) { QImage none(1, 1, QImage::Format_RGBA8888_Premultiplied); none.fill(Qt::transparent); u->uploadTexture(words_.get(), none); }
        else u->uploadTexture(words_.get(), image_);
    }
    if (again) {
        made_ = stage.made();
        using B = QRhiShaderResourceBinding;
        srb_.reset(rhi_->newShaderResourceBindings());
        srb_->setBindings({B::uniformBuffer(0, B::FragmentStage, numbers_.get()), B::sampledTexture(1, B::FragmentStage, stage.blurred(3), stage.sampler()), B::sampledTexture(2, B::FragmentStage, words_.get(), stage.sampler())});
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
    const double r = ratio_, off = (1 - slide_) * (kWide + 30);
    const QPointF d = mouse_ - QPointF(34, 34);
    const float numbers[16] = {float(std::round((box().x() - off) * r)), float(std::round(box().y() * r)), float(size.width()), float(size.height()),
                               float(24 * r), float(std::min(1.0, slide_ * 1.6)), float(button_), float(r),
                               float(pixels.width()), float(pixels.height()), stage.output().format == Output::Linear ? 1.f : 0.f, stage.output().white,
                               float(34 * r), float(34 * r), float(20 * r), (d.x() * d.x() + d.y() * d.y() < 22 * 22 ? 1.f : 0.f) + (update && update->news() ? 2.f : 0.f)};
    u->updateDynamicBuffer(numbers_.get(), 0, sizeof numbers, numbers);
}

void Panel::draw(QRhiCommandBuffer* cb)
{
    if (!pipe_ || !srb_ || (slide_ <= 0 && button_ <= 0)) return;
    const int wide = slide_ > 0 ? qRound((kWide + 60) * ratio_) : qRound(60 * ratio_), tall = slide_ > 0 ? pixels_.height() : qRound(60 * ratio_);
    cb->setGraphicsPipeline(pipe_.get());
    cb->setViewport(QRhiViewport(0, 0, float(pixels_.width()), float(pixels_.height())));
    cb->setScissor(QRhiScissor(0, std::max(0, pixels_.height() - tall), std::min(wide, pixels_.width()), std::min(tall, pixels_.height())));
    cb->setShaderResources(srb_.get());
    cb->draw(3);
}
