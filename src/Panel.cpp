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
struct Set { const char* name; int fps, grains, sharp; };
const Set kSets[3] = {{"省电", 60, 50, 75}, {"均衡", 120, 100, 100}, {"最好", 0, 100, 100}};
const int kFps[4] = {60, 120, 240, 0}, kGrains[4] = {30, 50, 75, 100}, kSharp[3] = {50, 75, 100};
QFont font(double size, int weight = QFont::Normal)
{
    QFont f;
    f.setFamilies({QStringLiteral("Microsoft YaHei UI"), QStringLiteral("Segoe UI")});
    f.setPixelSize(int(size));
    f.setWeight(QFont::Weight(weight));
    f.setHintingPreference(QFont::PreferNoHinting);
    return f;
}
QString text(const char* s) { return QString::fromUtf8(s); }
}

void Choices::load(const QString& file)
{
    const QSettings s(file, QSettings::IniFormat);
    const QStringList off = s.value("off").toStringList();
    for (int k = 0; k < kScenes; ++k) on[k] = !off.contains(QLatin1String(sceneName(Scene(k)))); // what is new is on
    order = std::clamp(s.value("order", 0).toInt(), 0, 2);
    fps = s.value("fps", 0).toInt();
    fps = fps <= 0 ? 0 : std::clamp(fps, 30, 500);
    grains = std::clamp(s.value("particles", 100).toInt(), 10, 100);
    hdr = s.value("hdr", 1).toInt() != 0;
    high = std::clamp(s.value("highlights", 1).toInt(), 0, 2);
    wide = s.value("wide", 1).toInt() != 0;
    sharp = std::clamp(s.value("sharpness", 100).toInt(), 25, 100);
    for (int k = 0; k < 2; ++k) {
        const QString at = QLatin1String(k ? "next" : "desk");
        keys[k].mods = s.value(at + "KeyMods", keys[k].mods).toInt() & 15;
        keys[k].vk = std::clamp(s.value(at + "Key", keys[k].vk).toInt(), 0, 254);
        keys[k].name = s.value(at + "KeyName", keys[k].name).toString();
    }
    deskScreen = std::clamp(s.value("deskScreen", 0).toInt(), 0, 1);
    deskRest = s.value("deskRest", 1).toInt() != 0;
    deskStart = s.value("deskStart", 0).toInt() != 0;
}
void Choices::save(const QString& file) const
{
    QSettings s(file, QSettings::IniFormat);
    QStringList off;
    for (int k = 0; k < kScenes; ++k) if (!on[k]) off << QLatin1String(sceneName(Scene(k)));
    s.setValue("off", off);
    s.setValue("order", order);
    s.setValue("fps", fps);
    s.setValue("particles", grains);
    s.setValue("sharpness", sharp);
    s.setValue("hdr", hdr);
    s.setValue("highlights", high);
    s.setValue("wide", wide);
    for (int k = 0; k < 2; ++k) {
        const QString at = QLatin1String(k ? "next" : "desk");
        s.setValue(at + "KeyMods", keys[k].mods);
        s.setValue(at + "Key", keys[k].vk);
        s.setValue(at + "KeyName", keys[k].name);
    }
    s.setValue("deskScreen", deskScreen);
    s.setValue("deskRest", deskRest);
    s.setValue("deskStart", deskStart);
}

void Panel::setNow(int scene, int forced, int fps)
{
    if (scene != now_ || forced != forced_ || (tab_ == 1 && fps != fps_)) dirty_ = true;
    now_ = scene; forced_ = forced; fps_ = fps;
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
void Panel::act(const Hit& h)
{
    dirty_ = true;
    switch (h.what) {
    case Close: setOpen(false); return;
    case Tab: tab_ = h.which; scroll_ = scrollTo_ = 0; recording_ = -1; return;
    case Play: if (play) play(h.which); return;
    case Auto: if (play) play(-1); return;
    case Order_: choices.order = h.which; break;
    case All: choices.on.fill(true); break;
    case None: choices.on.fill(false); break;
    case Switch: choices.on[h.which] = !choices.on[h.which]; break;
    case Preset: choices.fps = kSets[h.which].fps; choices.grains = kSets[h.which].grains; choices.sharp = kSets[h.which].sharp; break;
    case Fps: choices.fps = h.which; break;
    case Grains: choices.grains = h.which; break;
    case Sharp: choices.sharp = h.which; break;
    case Hdr: choices.hdr = h.which; break;
    case High: choices.high = h.which; break;
    case Wide: choices.wide = h.which; break;
    case DeskNow: recording_ = -1; if (desk) desk(); return;
    case KeyRecord: recording_ = recording_ == h.which ? -1 : h.which; keyNote_[h.which].clear(); return;
    case KeyOff: recording_ = -1; choices.keys[h.which] = {}; keyNote_[h.which].clear(); if (keyChanged) keyChanged(); break;
    case DeskScreen: choices.deskScreen = h.which; break;
    case DeskRest: choices.deskRest = h.which; break;
    case DeskStart: choices.deskStart = h.which; break;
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
        const double each = (wide - 6) / names.size();
        for (int k = 0; k < names.size(); ++k) {
            const QRectF r(left + 3 + each * k, y + 3, each, 28);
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
    row(54, {text("效果"), text("性能"), text("显示"), text("壁纸")}, tab_, Tab, {0, 1, 2, 3});

    area = QRectF(6, 94, size.width() - 12, size.height() - 94 - 10);
    p.setClipRect(area);
    if (tab_ == 0) {
        double y = 100 - (low ? scroll_ : 0);
        say(QRectF(left + 2, y, wide, 22), Qt::AlignVCenter, text("自动切换时"), font(12), weak);
        row(y + 24, {text("跟着曲风"), text("随机"), text("按顺序")}, choices.order, Order_, {0, 1, 2});
        y += 70;
        const int many = int(std::count(choices.on.begin(), choices.on.end(), true));
        say(QRectF(left + 2, y, 110, 30), Qt::AlignVCenter, text("已开 %1 / %2").arg(many).arg(kScenes), font(12), weak);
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
        const double whole = kScenes * kRow + (low ? y + scroll_ - area.top() : 0), first = low ? y : y - scroll_;
        most_ = std::max(0.0, whole - list.height());
        area = list;
        p.save();
        p.setClipRect(list);
        for (int k = 0; k < kScenes; ++k) {
            const QRectF r(left - 8, first + k * kRow, wide + 16, kRow);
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
        y += 50;
        for (int k = 0; k < told_.size(); ++k) { // the first line stands out
            const QFont f = font(k ? 12 : 13);
            const double tall = QFontMetricsF(f).boundingRect(QRectF(0, 0, wide - 2, 500), Qt::TextWordWrap, told_[k]).height();
            say(QRectF(left + 2, y, wide - 2, tall + 2), Qt::AlignLeft | Qt::TextWordWrap, told_[k], f, k ? weak : strong);
            y += tall + 6;
        }
        most_ = std::max(0.0, y + scroll_ + 6 - area.bottom());
    } else {
        double y = 100 - scroll_;
        auto title = [&](const char* t) { say(QRectF(left + 2, y, wide, 22), Qt::AlignVCenter, text(t), font(12), weak); y += 24; };
        auto at = [](const int* list, int n, int v) { for (int k = 0; k < n; ++k) if (list[k] == v) return k; return -1; };
        title("一键设置");
        int set = -1;
        QStringList names;
        for (int k = 0; k < 3; ++k) { names << text(kSets[k].name); if (kSets[k].fps == choices.fps && kSets[k].grains == choices.grains && kSets[k].sharp == choices.sharp) set = k; }
        row(y, names, set, Preset, {0, 1, 2});
        y += 46;
        title("帧率上限");
        row(y, {"60", "120", "240", text("跟随屏幕")}, at(kFps, 4, choices.fps), Fps, {60, 120, 240, 0});
        y += 46;
        title("粒子数量");
        row(y, {"30%", "50%", "75%", "100%"}, at(kGrains, 4, choices.grains), Grains, {30, 50, 75, 100});
        y += 46;
        title("清晰度");
        row(y, {"50%", "75%", "100%"}, at(kSharp, 3, choices.sharp), Sharp, {50, 75, 100});
        y += 50;
        say(QRectF(left + 2, y, wide, 20), Qt::AlignVCenter, text("现在每秒 %1 帧").arg(fps_), font(13), strong);
        say(QRectF(left + 2, y + 24, wide, 60), Qt::AlignLeft | Qt::TextWordWrap, text("帧率对耗电影响最大。没有音乐时，最多每秒 60 帧。"), font(12), weak);
        most_ = std::max(0.0, y + scroll_ + 64 - area.bottom());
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
                               float(34 * r), float(34 * r), float(20 * r), d.x() * d.x() + d.y() * d.y() < 22 * 22 ? 1.f : 0.f};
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
