// Atom Player: a cover becomes a cloud of particles with depth, and the cloud moves to the music.
// For now the music is a made-up song of numbers (no sound is heard or played).
//
//   AtomPlayer.exe [pictures...]            a window; drop pictures on it
//   AtomPlayer.exe --shot <folder> --times 2,10,30 [pictures...]
//                                           no window: plays from the start and saves those moments
//   --size 1920x1080  --count 600000  --scene form|drift|shatter|arch|sand|threads|bowl|strings|rings|dome|fountain|confetti|plumes|mark|stars|beams  --quiet (no music)
//   --swap 12 (next picture every 12 s)  --dump <folder> (the depth as a picture)
#include "Conductor.h"
#include "Cover.h"
#include "Depth.h"
#include "Ear.h"
#include "Song.h"
#include "LogoFetch.h"
#include "Letters.h"
#include "Stage.h"
#include "Panel.h"
#include "Icon.h"
#include "Desk.h"
#include <cstdio>
#include <fcntl.h>
#include <io.h>
#include <cstring>
#include <QColorSpace>
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImageReader>
#include <QKeyEvent>
#include <QKeySequence>
#include <QProcess>
#include <QMimeData>
#include <QPlatformSurfaceEvent>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QTextStream>
#include <QTimer>
#include <QWindow>
#include <rhi/qrhi.h>
#include <private/qdxgivsyncservice_p.h>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <set>
#include <thread>
#include <windows.h>
#include <objbase.h>
#include <dwmapi.h>
#undef near
#undef far

// On a laptop with two graphics cards: the strong one.
extern "C" {
__declspec(dllexport) unsigned long NvOptimusEnablement = 1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}

namespace {

void say(const QString& text)
{
    static QFile file(QCoreApplication::applicationDirPath() + (QCoreApplication::arguments().contains(QLatin1String("--shot")) ? "/atom.log" : "/player.log")); // the window's own is not written over by tests
    if (!file.isOpen()) file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text);
    QTextStream(&file) << text << '\n';
    file.flush();
    QTextStream(stderr) << text << '\n';
}

struct Options {
    QStringList pictures;
    QString shot, dump, logo, artist, title;
    int lookup = -1; // ask the net for the artist's logo: 1 yes, 0 no; otherwise yes in the window, no when only taking pictures
    QList<double> times;
    QSize size{1600, 900};
    int count = 600000, scene = -1;
    double swap = 0;
    bool quiet = false, hidden = false, fake = false;
    bool desk = false;         // --wallpaper: starts as the desktop's picture (Desk)
    double exitAfter = 0;
    bool floats = false;       // --floats: with --screen, the numbers themselves as they go to the screen (16 bit floating point RGBA) beside each picture
    QStringList screens;       // --screen hdr:1000:200:250:0.98 (see pretendDisplay): as if on such a screen; in a window several, with commas: each for a second
    QString settings;          // --settings <file>: for tests; they never touch the window's own
    QString themeKey;          // --theme-key <key>: where it is written whether Windows is dark (tests)
    int panel = -1;            // --panel 0|1: with the side bar open, at that page
    QList<QPointF> clicks;     // --click x,y;x,y: pressed there, one after the other (tests)
    QPointF point{-99, -99};   // --point x,y: the mouse is there (tests)
    double ratio = 1, wheel = 0; // --ratio 1.5: as on a screen with large letters; --wheel -600: turned that far at --point
    QStringList bench; // --bench all|form,drift: how long one picture of each scene takes on the graphics card
    bool live = false;
    int kind = -1;  // --kind: the music is taken for this, whatever it sounds like
    int music = -1; // --music: the made-up song is of this kind
    std::vector<Features> levels; // one a second, see --levels
    std::vector<std::pair<double, Features>> strokes; // and every drum of it, with its time
    float zoom = 1;
    double egg = -1; // --egg 640: pictures of the easter egg from that second of the show's recording (Conductor::eggTest)
    QString sync; double syncFrom = 0, syncFor = 30, syncLie = 0; // --synctest <48 kHz mono float32 song> --from s --for s --lie ms
    QString unknown; // a mistyped option must not open a window on somebody's screen
};

// The song of the easter egg: ILLENIUM, Zeds Dead & Mako, "I'll Come Runnin'" (ODYSSEY, 2026, about 3:42), the original only.
// Any apostrophe, any case, "Runnin'" or "Running"; ILLENIUM among the artists; nothing after the name but "(feat. …)" or
// "(with …)": no remix, live, acoustic, VIP, edit, sped-up … And if the player tells the length, 3:20 to 4:05 (the show's own
// recording, a live set or a medley called the same is not it).
bool isEgg(const Song& s)
{
    auto bare = [](const QString& x) { QString o; for (const QChar c : x.toLower()) if (c.isLetterOrNumber()) o += c; return o; };
    if (!bare(s.artist).contains(QLatin1String("illenium"))) return false;
    QString t = s.title.toLower();
    t.replace(QRegularExpression(QStringLiteral(R"([\(\[]\s*(feat\.?|ft\.?|featuring|with)\s[^\)\]]*[\)\]])")), QString()); // who sings is no version
    t.replace(QRegularExpression(QStringLiteral(R"(\s(feat\.?|ft\.?|featuring)\s.*$)")), QString());
    const QString name = bare(t);
    if (name != QLatin1String("illcomerunnin") && name != QLatin1String("illcomerunning")) return false; // anything more is another version
    if (s.length > 1 && (s.length < 200 || s.length > 245)) return false;
    return true;
}

// Which easter egg a song has: 0 I'll Come Runnin', -1 none.
int eggOf(const Song& s) { return isEgg(s) ? 0 : -1; }
const char* eggName(int) { return "I'll Come Running"; }

Options parse(const QStringList& args)
{
    Options o;
    for (int i = 1; i < args.size(); ++i) {
        const QString a = args[i];
        auto next = [&] { return i + 1 < args.size() ? args[++i] : QString(); };
        if (a == "--shot") o.shot = next();
        else if (a == "--synctest") o.sync = next();
        else if (a == "--from") o.syncFrom = next().toDouble();
        else if (a == "--for") o.syncFor = next().toDouble();
        else if (a == "--lie") o.syncLie = next().toDouble();
        else if (a == "--dump") o.dump = next();
        else if (a == "--artist") o.artist = next(); // whose pictures these are: looks in the logos folder as it does for a song
        else if (a == "--title") o.title = next();
        else if (a == "--lookup") o.lookup = 1;
        else if (a == "--offline") o.lookup = 0;
        else if (a == "--logo") o.logo = next(); // a picture of the artist's mark, for every cover
        else if (a == "--times") { for (const QString& t : next().split(',', Qt::SkipEmptyParts)) o.times << t.toDouble(); }
        else if (a == "--size") { const auto p = next().split('x'); if (p.size() == 2) o.size = QSize(p[0].toInt(), p[1].toInt()); }
        else if (a == "--count") o.count = next().toInt();
        else if (a == "--settings") o.settings = next();
        else if (a == "--theme-key") o.themeKey = next();
        else if (a == "--panel") o.panel = next().toInt();
        else if (a == "--click") { for (const QString& c : next().split(';', Qt::SkipEmptyParts)) { const auto p = c.split(','); if (p.size() == 2) o.clicks << QPointF(p[0].toDouble(), p[1].toDouble()); } }
        else if (a == "--ratio") o.ratio = std::max(0.5, next().toDouble());
        else if (a == "--zoom") o.zoom = next().toFloat();
        else if (a == "--wheel") o.wheel = next().toDouble();
        else if (a == "--point") { const auto p = next().split(','); if (p.size() == 2) o.point = QPointF(p[0].toDouble(), p[1].toDouble()); }
        else if (a == "--bench") o.bench = next().split(',', Qt::SkipEmptyParts);
        else if (a == "--floats") o.floats = true;
        else if (a == "--screen") o.screens = next().split(',', Qt::SkipEmptyParts);
        else if (a == "--swap") o.swap = next().toDouble();
        else if (a == "--quiet") o.quiet = true;
        else if (a == "--egg") o.egg = next().toDouble();
        else if (a == "--fake") o.fake = true; // the made-up song even in a window
        else if (a == "--live") o.live = true; // --shot with the real music, at its own pace
        else if (a == "--levels") { // a song heard before, from the numbers --live wrote down: no music needed
            QFile f(next());
            if (f.open(QIODevice::ReadOnly | QIODevice::Text))
                for (const QString& line : QString::fromUtf8(f.readAll()).split('\n')) {
                    const QStringList w = line.simplified().split(' ');
                    if (w.size() > 11 && w[0] == "*" && w[2] == "hit") {
                        const int k = w[4] == "on" ? 1 : 0;
                        Features f;
                        f.hit = w[3].toFloat(); f.onBeat = k; f.kick = w[5 + k].toFloat(); f.snare = w[7 + k].toFloat(); f.bpm = w[9 + k].toFloat(); f.sure = w[11 + k].toFloat();
                        o.strokes.push_back({w[1].toDouble(), f});
                    }
                    if (w.size() > 8 && w[1] == "|" && w[5] == "loud") o.levels.push_back({w[2].toFloat(), w[3].toFloat(), w[4].toFloat(), w[6].toFloat(), w[8].toFloat()});
                }
        }
        else if (a == "--kind" || a == "--music") { const QString s = next(); for (int k = 0; k < 4; ++k) if (s == kindName(Kind(k))) (a == "--kind" ? o.kind : o.music) = k; }
        else if (a == "--wallpaper") o.desk = true;
        else if (a == "--hidden") o.hidden = true;        // tests: the window off the screen, never focused
        else if (a == "--exit-after") o.exitAfter = next().toDouble();
        else if (a == "--scene") { const QString s = next(); for (int k = 0; k < kScenes; ++k) if (s == sceneName(Scene(k))) o.scene = k; }
        else if (!a.startsWith("--")) o.pictures << a;
        else o.unknown = a;
    }
    o.count = std::clamp(o.count, 256, 4000000) / 256 * 256;
    return o;
}

void winrtReady() { CoInitializeEx(nullptr, COINIT_MULTITHREADED); }

QString modelPath()
{
    const QString near = QCoreApplication::applicationDirPath() + "/models/depth-anything-v2-small.onnx";
    return QFileInfo::exists(near) ? near : QStringLiteral(ATOM_ROOT "/models/depth-anything-v2-small.onnx");
}

// The easter egg's earth and moon: NASA's Blue Marble with Solar System Scope's clouds, NASA's moon (LRO) with its heights.
// Read only when that song comes. false: the files are not there.
QString filmFile() // the easter egg's film part (Film.h): next to the program, else where it is made
{
    const QString near = QCoreApplication::applicationDirPath() + "/egg/comerunnin.bin";
    return QFileInfo::exists(near) ? near : QStringLiteral(ATOM_ROOT "/egg/comerunnin.bin");
}

bool readWorlds(QImage* earth, QImage* moon)
{
    auto file = [](const char* name) {
        const QString near = QCoreApplication::applicationDirPath() + "/textures/" + QLatin1String(name);
        return QFileInfo::exists(near) ? near : QStringLiteral(ATOM_ROOT "/textures/") + QLatin1String(name);
    };
    auto with = [&](const char* colour, const char* fourth, QImage* out) {
        QImage c = QImage(file(colour)).convertToFormat(QImage::Format_RGBA8888);
        const QImage a = QImage(file(fourth)).convertToFormat(QImage::Format_Grayscale8).scaled(c.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        if (c.isNull() || a.isNull()) return false;
        for (int y = 0; y < c.height(); ++y) {
            uchar* to = c.scanLine(y);
            const uchar* from = a.constScanLine(y);
            for (int x = 0; x < c.width(); ++x) to[x * 4 + 3] = from[x];
        }
        *out = c;
        return true;
    };
    return with("earth.jpg", "clouds.jpg", earth) && with("moon.jpg", "moonheight.jpg", moon);
}

QImage readPicture(const QString& path)
{
    QImageReader r(path);
    r.setAutoTransform(true);
    return r.read();
}

// The marks of everybody who made this song: first all together, then one after the other (a name, an emblem, the next artist's ...).
std::vector<Logo> marksOf(const QString& artist, const QString& title, const QString& given = {})
{
    std::vector<std::vector<Logo>> each;
    auto read = [](const QStringList& files) {
        std::vector<Logo> out;
        for (const QString& file : files) {
            logoWasUsed(file);
            for (const QImage& part : partsOf(readPicture(file))) if (Logo l = buildLogo(part); l.found && out.size() < 4) { l.note = QFileInfo(file).completeBaseName(); out.push_back(std::move(l)); }
        }
        return out;
    };
    if (!given.isEmpty()) each.push_back(read({given}));
    else if (!artist.isEmpty()) for (const QString& who : peopleOf(artist, title)) if (auto l = read(logosOf(who)); !l.empty()) each.push_back(std::move(l));
    std::vector<Logo> out;
    if (each.size() > 1) {
        std::vector<QImage> first;
        for (const auto& e : each) if (first.size() < 3) first.push_back(e[0].picture);
        if (Logo l = buildLogo(together(first)); l.found) { l.note = QStringLiteral("together"); out.push_back(std::move(l)); }
    }
    for (size_t k = 0; k < 4; ++k) for (auto& e : each) if (k < e.size() && out.size() < 8) out.push_back(std::move(e[k]));
    return out;
}
std::vector<QImage> picturesOf(const std::vector<Logo>& logos)
{
    std::vector<QImage> out;
    for (const Logo& l : logos) if (logos.size() == 1 || l.note != QLatin1String("together")) out.push_back(l.picture);
    return out;
}
QString notesOf(const std::vector<Logo>& logos)
{
    QStringList out;
    for (const Logo& l : logos) out << QStringLiteral("%1 %2:1").arg(l.note).arg(1 / std::max(0.01f, l.tall), 0, 'f', 1);
    return out.join(QStringLiteral(", "));
}

// The player itself, without a window: the song, the conductor and the stage.
struct Show {
    Options options;
    Depth depth;
    Stage stage;
    Conductor conductor;
    Panel panel;
    quint32 salt_ = QRandomGenerator::global()->generate();
    Synth synth;
    Ear ear;
    bool listening = false;
    Features last;
    int beats = 0;
    int picture = -1;
    double sinceSwap = 0, clock = 0;
    quint32 covers = 0;
    bool told_ = false, worldsAsked_ = false;
    Kind kind_ = Kind::Band;
    Display display;

    // The picture is written for the screen it is on.
    void suit()
    {
        const Choices& c = panel.choices;
        const Output o = outputFor(display, c.hdr, c.high, c.wide);
        if (!(o == stage.output())) say(QStringLiteral("output: %1, white %2, lights up to %3 (large ones %4), P3 %5 in 100").arg(QLatin1String(o.format == Output::Linear ? "16 bit linear" : o.format == Output::Bits10 ? "10 bit" : "8 bit")).arg(o.white, 0, 'f', 2).arg(o.head, 0, 'f', 2).arg(o.headFull, 0, 'f', 2).arg(qRound(o.wide * 100)));
        stage.setOutput(o);
        auto zh = [](const char* s) { return QString::fromUtf8(s); };
        const bool bright = display.mode == Display::Bright;
        QString can = (display.name.isEmpty() ? zh("这块屏幕") : display.name) + zh("：") + zh(bright ? "HDR 已开" : display.mode == Display::Wide ? "系统管理颜色" : "普通模式") + zh("，%1 位").arg(display.bits);
        if (bright) can += zh("，最亮 %1 尼特，白色 %2 尼特").arg(qRound(display.peak)).arg(qRound(display.white));
        if (display.p3 > 0) can += zh("，P3 覆盖 %1%").arg(std::min(100, qRound(display.p3 * 100)));
        const QString now = zh("正在输出：") + zh(o.head > 1.001f ? "HDR" : "普通亮度") + zh(o.format == Output::Linear ? "，16 位浮点" : o.format == Output::Bits10 ? "，10 位" : "，8 位") + zh(o.wide > 0 ? "，广色域" : "");
        QStringList told{can, now};
        if (bright && c.hdr && display.peak < display.white * 1.35f) told << zh("Windows 的“SDR 内容亮度”调得很高，已经接近或超过屏幕报的最高亮度，留给高光的空间很小。把它调低一些，HDR 会更明显。");
        if (!bright && display.canHdr) told << zh("这块屏幕支持 HDR，但 Windows 里没有打开。在 Windows 设置的“显示”里打开后，这里会自动跟上。");
        if (display.mode == Display::Plain && display.p3 > 0.85f) told << zh("普通模式下 Windows 不管理颜色，画面直接按屏幕自己的色域显示，“广色域”开关不起作用。");
        panel.setScreen(told);
    }

    // What was chosen in the side bar takes effect.
    void obey()
    {
        const Choices& c = panel.choices;
        for (int k = 0; k < kScenes; ++k) conductor.allow(k, c.on[k]);
        conductor.setOrder(Order(c.order), salt_);
        stage.setShare(c.grains / 100.f);
        stage.setScale(c.sharp / 100.f);
        suit();
    }
    void openPanel(QRhi* rhi, QRhiRenderPassDescriptor* pass)
    {
        if (!options.settings.isEmpty()) panel.choices.load(options.settings);
        panel.changed = [this] { obey(); if (!options.settings.isEmpty()) panel.choices.save(options.settings); };
        panel.play = [this](int k) { conductor.force(k); };
        panel.init(rhi, pass);
        if (options.panel >= 0) { panel.setTab(options.panel); panel.setOpen(true); }
        obey();
    }
    // The artist's mark: a picture of it if there is one (--logo, or the logos folder), else the lettering on the cover.
    CoverData make(QImage img, const QString& artist = {}, const QString& title = {})
    {
        if (img.colorSpace().isValid() && img.colorSpace() != QColorSpace(QColorSpace::SRgb)) // the numbers of a P3 cover mean other colours
            if (const QImage same = img.convertedToColorSpace(QColorSpace(QColorSpace::SRgb)); !same.isNull()) img = same;
        CoverData c = buildCover(img, &depth, stage.count(), ++covers, options.dump);
        c.picture = img;
        if (options.lookup == 1 && !options.shot.isEmpty() && options.logo.isEmpty() && !artist.isEmpty()) // in a window it comes later, see askLater
            for (const QString& who : peopleOf(artist, title)) { QString note; fetchLogos(who, &note); if (!note.isEmpty()) say(QStringLiteral("logo: ") + note); }
        c.logos = marksOf(artist, title, options.logo);
        if (c.logos.empty() && !c.homes.empty()) {
            QElapsedTimer took;
            took.start();
            const Lettering l = readLettering(img, artist.isEmpty() ? QStringList() : artistsOf(artist), {title, artist.section(QStringLiteral(" \u2014 "), 1)}, options.dump);
            if (l.found()) if (Logo own = buildLogo(l.mask, l.w, l.h); own.found) { own.note = l.note; c.logos.push_back(std::move(own)); }
            say(QStringLiteral("lettering: %1 in %2 ms").arg(l.found() ? l.note : QStringLiteral("none")).arg(took.elapsed()));
        }
        QElapsedTimer setting;
        setting.start();
        c.signs = makeSigns(title, artist, picturesOf(c.logos));
        // Nobody to stand in the places, and no mark to hang there instead: then the artist's name, or else the song's.
        if (c.logos.empty() && !c.layered && !c.homes.empty()) {
            const QStringList who = artist.isEmpty() ? QStringList() : peopleOf(artist, title);
            QStringList lines;
            QString name = who.isEmpty() ? title.section(QStringLiteral(" ("), 0, 0).section(QStringLiteral(" ["), 0, 0).trimmed() : QString();
            if (who.size() > 1) lines = who.mid(0, 2);
            else if (name = who.isEmpty() ? name : who.first(); name.size() > 9) { // in two lines of about the same length
                int at = -1;
                for (int k = 0; k < name.size(); ++k) if (name[k] == ' ' && (at < 0 || std::abs(k - name.size() / 2) < std::abs(at - name.size() / 2))) at = k;
                lines = at > 0 ? QStringList{name.left(at), name.mid(at + 1)} : QStringList{name};
            } else if (!name.isEmpty()) lines = {name};
            for (QString& l : lines) l = l.toUpper();
            if (!lines.isEmpty()) if (Logo own = buildLogo(writtenMark(lines)); own.found) { own.note = QStringLiteral("the name, written"); c.logos.push_back(std::move(own)); }
        }
        say(QStringLiteral("signs: %1 in %2 ms").arg(c.signs.list.size()).arg(setting.elapsed()));
        if (!options.dump.isEmpty() && !c.signs.sheet.isEmpty()) {
            QImage s(kSheet, kSheet, QImage::Format_RGB888);
            for (int y = 0; y < kSheet; ++y) for (int x = 0; x < kSheet; ++x) { const char* p = c.signs.sheet.constData() + (qsizetype(y) * kSheet + x) * 2; s.setPixel(x, y, qRgb(uchar(p[0]), uchar(p[1]), 40)); }
            s.save(options.dump + "/signs.png");
        }
        return c;
    }
    // Marks that came from the net while the picture is already moving.
    struct Late { std::vector<Logo> logos; Signs signs; };
    Late lateLogos(const QString& artist, const QString& title)
    {
        Late out;
        out.logos = marksOf(artist, title);
        if (!out.logos.empty()) out.signs = makeSigns(title, artist, picturesOf(out.logos));
        return out;
    }
    void useLogos(const Late& late)
    {
        stage.setLogos(late.logos);
        stage.setSigns(late.signs);
        conductor.setSigns(late.signs.list);
        conductor.setLogos(int(late.logos.size()));
        say(QStringLiteral("marks, later: %1").arg(notesOf(late.logos)));
    }
    void use(const CoverData& c, const QString& genre = {})
    {
        if (c.homes.empty()) return;
        stage.setCover(c);
        conductor.setPalette(c.palette);
        conductor.setSigns(c.signs.list);
        conductor.setSubject(c.centre, c.layered ? c.reach : QVector3D(0, 1, -1), c.aspect);
        conductor.newSong(int(c.logos.size()), kindOfGenre(genre), c.layered);
        if (!genre.trimmed().isEmpty()) say("genre: " + genre.trimmed());
        if (!c.logos.empty()) say(QStringLiteral("marks: ") + notesOf(c.logos));
        say(QStringLiteral("cover: %1; %2").arg(c.note, depth.note()));
    }
    size_t stroke = 0;
    float beat_[2] = {0, 0};
    Features remembered(double dt)
    {
        const std::vector<Features>& all = options.levels;
        const size_t before = size_t(clock);
        clock += dt;
        const size_t i = std::min(size_t(clock), all.size() - 1), j = std::min(i + 1, all.size() - 1);
        const float p = float(clock - std::floor(clock));
        auto mix = [&](float a, float b) { return a + (b - a) * p; };
        Features f{mix(all[i].bass, all[j].bass), mix(all[i].mid, all[j].mid), mix(all[i].high, all[j].high), mix(all[i].loud, all[j].loud), size_t(clock) != before ? all[i].hit : 0.f};
        if (options.strokes.empty()) return f;
        f.hit = 0;
        while (stroke < options.strokes.size() && options.strokes[stroke].first <= clock) { // the drums where they really were
            const Features& s = options.strokes[stroke++].second;
            f.hit = std::max(f.hit, s.hit); f.kick = std::max(f.kick, s.kick); f.snare = std::max(f.snare, s.snare); f.onBeat |= s.onBeat;
            beat_[0] = s.bpm; beat_[1] = s.sure;
        }
        f.bpm = beat_[0]; f.sure = beat_[1]; f.deep = 0.6f;
        return f;
    }
    double syncAge_ = 0, lastFound_ = -9, lastFoundAt_ = 0;
    const float sounding_ = qEnvironmentVariableIsSet("ATOM_EAR") ? 1e-7f : 3e-4f; // what counts as sounding (tests play it all but silent)
    int syncSaid_ = 0, agree_ = 0, misses_ = 0, locSaid_ = 0;
    void step(QRhiCommandBuffer* cb, QRhiRenderTarget* rt, double dt)
    {
        if (!told_) { told_ = true; if (options.kind >= 0) conductor.forceKind(options.kind); if (options.music >= 0) synth.play(Kind(options.music)); conductor.orbit(0, 0, options.zoom); }
        if (conductor.kind() != kind_) { kind_ = conductor.kind(); say("music: " + conductor.heard()); }
        last = !options.levels.empty() ? remembered(dt) : options.quiet ? Features{} : listening ? ear.take() : synth.next(dt);
        beats += last.hit > 0;
        conductor.step(dt, last);
        // The easter egg keeps to the song: every half second the bass of the last 6 s against the song's own (Film::match).
        const SongSound& sound = stage.film();
        if (conductor.egging() && listening && sound.ready() && (syncAge_ += dt) > 0.5) {
            syncAge_ = 0;
            static float bands[3][600];
            const float* live[3] = {bands[0], bands[1], bands[2]};
            double at = 0;
            int n = ear.lows(bands[0], 600, &at);
            if (n < 600 && n >= 300) n = ear.lows(bands[0], 300, &at); // at first 3 s are enough
            for (int c = 1; c < 3 && n >= 300; ++c) { double a2 = 0; if (ear.lows(bands[c], n, &a2, c) != n || a2 != at) n = 0; } // the same moments
            if (!conductor.eggKnows()) { // the player does not say where it is: the sound is looked for in the whole song
                double sure = 0;
                const double p = n >= 600 && nowSeconds() - at < 0.3 && last.level > sounding_ ? sound.locate(live, 3, n, conductor.eggHeard(), &sure) : -1;
                if (++locSaid_ % 4 == 0) say(QStringLiteral("egg: looking by its sound: %1 s, sure %2 (%3 heard)").arg(p, 0, 'f', 2).arg(sure, 0, 'f', 2).arg(n));
                if (p >= 0 && sure > 0.5) {
                    agree_ = std::abs(p - (lastFound_ + (at - lastFoundAt_))) < 0.08 ? agree_ + 1 : 1;
                    lastFound_ = p; lastFoundAt_ = at;
                    if (agree_ >= 2) { conductor.eggFound(p, at); say(QStringLiteral("egg: the player does not say where the song is; its sound says %1 s (sure %2)").arg(p, 0, 'f', 2).arg(sure, 0, 'f', 2)); }
                } else agree_ = 0;
                n = 0;
            }
            if (n >= 300 && nowSeconds() - at < 0.3) {
                double sure = 0;
                const double song = conductor.eggSongAt(at), ahead = sound.match(live, 3, n, song, &sure);
                conductor.eggNudge(ahead, sure);
                if (conductor.eggBySound()) { // kept by the sound alone: lost for 4 s while it sounds, it was moved
                    misses_ = sure < 0.35 && last.level > sounding_ ? misses_ + 1 : 0;
                    if (misses_ >= 8) { misses_ = 0; conductor.eggForget(); say(QStringLiteral("egg: the sound no longer fits, looking again")); }
                }
                if ((syncSaid_ += 1) >= 10) { syncSaid_ = 0; say(QStringLiteral("egg: song %1 s, the sound says %2%3 ms (sure %4), kept %5%6 ms").arg(song, 0, 'f', 2).arg(ahead >= 0 ? "+" : "").arg(int(std::lround(ahead * 1000))).arg(sure, 0, 'f', 2).arg(conductor.eggOffset() >= 0 ? "+" : "").arg(int(std::lround(conductor.eggOffset() * 1000)))); }
            }
        }
        if (conductor.egging() && conductor.eggSong() == 0 && !stage.hasFilm() && !worldsAsked_) { // Only the legacy fallback needs planet textures.
            worldsAsked_ = true;
            auto read = [this] {
                auto earth = std::make_shared<QImage>(), moon = std::make_shared<QImage>();
                const bool ok = readWorlds(earth.get(), moon.get());
                say(ok ? QStringLiteral("easter egg: earth %1x%2, moon %3x%4").arg(earth->width()).arg(earth->height()).arg(moon->width()).arg(moon->height()) : QStringLiteral("easter egg: no textures folder, it stays dark"));
                return ok ? std::make_pair(earth, moon) : std::make_pair(std::shared_ptr<QImage>(), std::shared_ptr<QImage>());
            };
            if (!options.shot.isEmpty()) { const auto got = read(); if (got.first) stage.setWorlds(*got.first, *got.second); }
            else std::thread([this, read] { const auto got = read(); if (got.first) QMetaObject::invokeMethod(QCoreApplication::instance(), [this, got] { stage.setWorlds(*got.first, *got.second); }, Qt::QueuedConnection); }).detach();
        }
        stage.frame(cb, rt, conductor.look, float(dt), &panel);
    }
};

class Window : public QWindow {
public:
    explicit Window(const Options& o)
    {
        show_.options = o;
        if (!o.themeKey.isEmpty()) icon_.key = o.themeKey.toStdWString();
        setSurfaceType(QSurface::Direct3DSurface);
        setTitle(QStringLiteral("Atom Player"));
        resize(o.size);
        setMinimumSize(QSize(480, 270));
        if (show_.options.settings.isEmpty() && !o.hidden) show_.options.settings = QCoreApplication::applicationDirPath() + "/settings.ini";
        if (o.hidden) { setFlags(flags() | Qt::WindowDoesNotAcceptFocus | Qt::Tool); setPosition(-8000, 0); }
        show_.panel.desk = [this] { QTimer::singleShot(0, this, [this] { toDesk(true); }); };
        show_.panel.keyChanged = [this] { useKey(); };
        desk_.picked = [this](int what) { QTimer::singleShot(0, this, [this, what] { if (what == 1) toDesk(false); else leaveFromDesk(); }); };
        deskTimer_.setInterval(250);
        QObject::connect(&deskTimer_, &QTimer::timeout, this, [this] { deskTick(); });
    }
    ~Window() override { closing_ = true; desk_.tray(false); desk_.detach(false); release(); }
    // In place of show(): as a window, or behind the desktop's icons (--wallpaper, or so chosen in the side bar).
    void start()
    {
        winId(); // made, not yet shown
        useKey();
        if (show_.options.desk || (show_.panel.choices.deskStart && !show_.options.hidden)) { startOnDesk(0); return; }
        if (show_.options.hidden) showNoActivate(); else show();
    }
    // A window off the screen is never asked to paint: a test starts it by hand.
    void showNoActivate() { setProperty("_q_showWithoutActivating", true); show(); unseen_ = true; QTimer::singleShot(200, this, [this] { if (!rhi_) init(); requestUpdate(); }); }

protected:
    void exposeEvent(QExposeEvent*) override
    {
        if (isExposed() && !rhi_) init();
        if (isExposed() && rhi_) requestUpdate();
    }
    bool event(QEvent* e) override
    {
        switch (e->type()) {
        case QEvent::UpdateRequest: render(); break;
        case QEvent::PlatformSurface:
            if (static_cast<QPlatformSurfaceEvent*>(e)->surfaceEventType() == QPlatformSurfaceEvent::SurfaceAboutToBeDestroyed) release();
            else icon_.put(HWND(winId()));
            break;
        case QEvent::DragEnter: { auto* d = static_cast<QDragEnterEvent*>(e); if (d->mimeData()->hasUrls()) d->acceptProposedAction(); return true; }
        case QEvent::Drop: {
            auto* d = static_cast<QDropEvent*>(e);
            QStringList got;
            for (const QUrl& u : d->mimeData()->urls()) if (u.isLocalFile()) got << u.toLocalFile();
            if (!got.isEmpty()) { show_.options.pictures = got; show_.picture = -1; nextPicture(1); }
            d->acceptProposedAction();
            return true;
        }
        case QEvent::Leave: show_.panel.leave(); break;
        default: break;
        }
        return QWindow::event(e);
    }
    bool nativeEvent(const QByteArray& type, void* message, qintptr* result) override
    {
        const MSG* m = static_cast<const MSG*>(message);
        if (m->message == WM_HOTKEY && (m->wParam == 1 || m->wParam == 2)) {
            if (show_.panel.recording()) show_.panel.stopRecording(); // keys that are taken already: nothing changes
            else if (m->wParam == 1) toDesk(!desk_.on());
            else nextScene(1);
            return true;
        }
        if (m->message == WM_MOUSEACTIVATE && desk_.on()) { *result = MA_NOACTIVATE; return true; }
        // Explorer started again and took the window with it: the program comes back as it was, behind the new desktop's icons.
        if (m->message == WM_DESTROY && desk_.on() && !closing_ && !QCoreApplication::closingDown()) {
            say("desktop: Explorer went away with the window");
            if (!desk_.test()) {
                QStringList args = QCoreApplication::arguments().mid(1);
                if (!args.contains(QLatin1String("--wallpaper"))) args << QStringLiteral("--wallpaper");
                desk_.tray(false);
                QProcess::startDetached(QCoreApplication::applicationFilePath(), args);
            }
            TerminateProcess(GetCurrentProcess(), 3);
        }
        icon_.message(m);
        return QWindow::nativeEvent(type, message, result);
    }
    void keyPressEvent(QKeyEvent* e) override
    {
        if (show_.panel.recording()) { recordKey(e); return; }
        // One key for each scene, along the keyboard in the order of Scene; F is left out (full screen).
        static constexpr char keys[] = "123456789QWERTYUIOPASDGHJKLZXCVBN,./";
        static_assert(sizeof keys - 1 == kScenes);
        if (e->key() > 0 && e->key() < 128)
            if (const char* k = std::strchr(keys, e->key())) { show_.conductor.force(int(k - keys)); say(QStringLiteral("key %1: %2").arg(QLatin1Char(*k)).arg(sceneName(Scene(k - keys)))); return; }
        switch (e->key()) {
        case Qt::Key_0: show_.conductor.force(-1); break;
        case Qt::Key_Space: show_.conductor.drop(); break;
        case Qt::Key_M: show_.options.quiet = !show_.options.quiet; break;
        // With pictures of one's own, the arrows go through them; following the music (no pictures), through the scenes.
        case Qt::Key_Right: if (show_.options.pictures.isEmpty()) nextScene(1); else nextPicture(1); break;
        case Qt::Key_Left: if (show_.options.pictures.isEmpty()) nextScene(-1); else nextPicture(-1); break;
        case Qt::Key_F: case Qt::Key_F11: setVisibility(visibility() == FullScreen ? Windowed : FullScreen); break;
        case Qt::Key_Tab: show_.panel.setOpen(!show_.panel.open()); break;
        case Qt::Key_Escape: if (show_.panel.open()) show_.panel.setOpen(false); else if (visibility() == FullScreen) setVisibility(Windowed); break;
        default: break;
        }
    }
    void mousePressEvent(QMouseEvent* e) override
    {
        if (e->button() != Qt::LeftButton) return;
        last_ = e->position(); mine_ = show_.panel.press(e->position());
    }
    void mouseMoveEvent(QMouseEvent* e) override
    {
        show_.panel.move(e->position());
        if (!(e->buttons() & Qt::LeftButton) || mine_) return;
        const QPointF d = e->position() - last_;
        last_ = e->position();
        show_.conductor.orbit(float(-d.x() * 0.005), float(d.y() * 0.005), 1);
    }
    void wheelEvent(QWheelEvent* e) override { if (show_.panel.wheel(e->position(), e->angleDelta().y())) return; show_.conductor.orbit(0, 0, float(std::pow(0.999, e->angleDelta().y()))); }

private:
    void init()
    {
        QRhiD3D11InitParams params;
        rhi_.reset(QRhi::create(QRhi::D3D11, &params));
        if (!rhi_) { say("no Direct3D 11"); return; }
        say(QStringLiteral("graphics: %1").arg(QString::fromUtf8(rhi_->driverInfo().deviceName)));
        const HWND hwnd = HWND(winId());
        screens_ = show_.options.screens;
        show_.display = screens_.isEmpty() ? displayOf(hwnd) : pretendDisplay(screens_.first());
        say("screen: " + show_.display.note());
        const auto* native = static_cast<const QRhiD3D11NativeHandles*>(rhi_->nativeHandles());
        card_ = {DWORD(native->adapterLuidLow), LONG(native->adapterLuidHigh)};
        chain_ = std::make_unique<Chain>(rhi_.get(), hwnd);
        if (!show_.stage.init(rhi_.get(), chain_->pass(), show_.options.count)) { say(show_.stage.error); setTitle("Atom Player: " + show_.stage.error); return; }
        if (!show_.stage.useFilm(filmFile(), false)) say("easter egg film: " + show_.stage.error);
        show_.openPanel(rhi_.get(), chain_->pass());
        if (!fit()) { say(chain_->error); show_.stage.error = chain_->error; return; }
        QDxgiVSyncService::instance()->registerWindow(this); // tells when the screen has shown a picture
        if (screens_.isEmpty()) watch(hwnd);
        if (show_.options.scene >= 0) show_.conductor.force(show_.options.scene);
        show_.use(buildCover(placeholderCover(), nullptr, show_.stage.count(), 0)); // at once; the model loads behind
        std::thread([this] {
            show_.depth.open(modelPath());
            QMetaObject::invokeMethod(this, [this] { say(show_.depth.note()); ready_ = true;
                if (show_.options.pictures.isEmpty() && !show_.options.fake) followSong(); else nextPicture(1); }, Qt::QueuedConnection);
        }).detach();
        if (!show_.options.fake) { show_.listening = true; show_.ear.start(); }
        clock_.start();
        beat_.start();
    }
    static QSize pixels(HWND hwnd) { RECT r{}; GetClientRect(hwnd, &r); return {int(r.right - r.left), int(r.bottom - r.top)}; }
    // The window's pictures in the size and the format wanted now.
    bool fit()
    {
        const QSize size = pixels(HWND(winId()));
        const Output::Format want = show_.stage.output().format;
        if (size == chain_->size() && want == asked_) return true;
        if (!chain_->set(size, want)) return false;
        asked_ = want;
        if (chain_->format() != want) { // this card and this screen do not go together that well: the ordinary way
            say("fell back to 8 bit: " + chain_->error);
            show_.display.mode = Display::Plain;
            show_.display.bits = 8;
            show_.suit();
            asked_ = Output::Bits8;
        }
        if (size != drawn_) { drawn_ = size; show_.stage.resize(size); show_.conductor.setAspect(float(size.width()) / std::max(1, size.height())); }
        return true;
    }
    // The window may go to another screen, HDR may be switched, white made brighter: asked twice a second, away from the drawing.
    void watch(HWND hwnd)
    {
        watcher_ = std::thread([this, hwnd, was = show_.display]() mutable {
            while (!over_.within(500)) {
                const Display d = displayOf(hwnd);
                if (d == was) continue;
                was = d;
                QMetaObject::invokeMethod(this, [this, d] { useDisplay(d); }, Qt::QueuedConnection);
            }
        });
    }
    void useDisplay(const Display& d)
    {
        if (!chain_) return;
        say("screen: " + d.note());
        const bool moved = d.monitor != show_.display.monitor;
        show_.display = d;
        show_.suit();
        if (moved) { QDxgiVSyncService::instance()->unregisterWindow(this); QDxgiVSyncService::instance()->registerWindow(this); }
    }
    // The cover of what Apple Music or AM Player has on, as long as no picture was dropped in.
    // The artist's logo from the net, if it is not here yet; the picture goes on meanwhile.
    void askLater(const QString& artist, const QString& title, int song)
    {
        if (show_.options.lookup == 0 || !show_.options.logo.isEmpty() || artist.isEmpty()) return;
        std::thread([this, song, artist, title] {
            Sleep(3000);
            const QStringList all = artistsOf(artist);
            if (all.size() > 1 && song == song_ && !logosAsked(all.first()) && logosOf(all.first()).isEmpty() && !all.first().contains(',')) // "Above & Beyond"?
                fetchLogos(all.first(), nullptr, true);
            bool left = true;
            for (int round = 0; round < 3 && left; ++round) { // a place that did not answer is asked again a little later
                for (int k = 0; k < 75 && round; ++k) { Sleep(1000); if (song != song_) return; }
                left = false;
                for (const QString& who : peopleOf(artist, title)) {
                    if (song != song_) return; // skipped: nothing is asked
                    if (logosAsked(who)) continue;
                    left = true;
                    QString note;
                    const int got = fetchLogos(who, &note);
                    if (!note.isEmpty()) say(QStringLiteral("logo: ") + note);
                    if (!got) continue;
                    Show::Late l = show_.lateLogos(artist, title);
                    if (!l.logos.empty()) QMetaObject::invokeMethod(this, [this, song, l = std::move(l)] { if (song == song_) show_.useLogos(l); }, Qt::QueuedConnection);
                }
            }
        }).detach();
    }
    void followSong()
    {
        std::thread([this] {
            winrtReady();
            QString shown;          // the song on the screen
            QByteArray with, seen;  // its picture's file; the one that was there when last asked
            QString name;           // the song last heard of
            int eggOn = -1; // which
            QElapsedTimer since, looked;
            since.start();
            looked.start();
            while (true) {
                // Right after a change often; later only now and then, in case its picture still changes.
                Sleep(eggOn >= 0 ? 200 : since.elapsed() < 15000 ? 350 : 900); // the easter egg follows the song closely
                Song s = currentSong();
                const double wall = nowSeconds();
                if (eggOn >= 0 && !s.playing && eggOf(s) == eggOn) { // paused: its clock stands
                    QMetaObject::invokeMethod(this, [this, at = s.position, wall, len = s.length] { if (show_.conductor.egging()) show_.conductor.egg(true, at, false, wall, len); }, Qt::QueuedConnection);
                    continue;
                }
                if (s.title.isEmpty() || (!s.playing && !shown.isEmpty())) continue; // paused: what is shown stays (two players open: not over to the other one's song and back)
                if (s.artist.isEmpty() && !s.playing) continue;                      // "Not Playing"
                if (s.key() != name) { name = s.key(); seen.clear(); since.restart(); }
                if (const int which = eggOf(s); which >= 0 || eggOn >= 0) { // the easter egg: on while that song plays, with where it is
                    eggOn = which;
                    QMetaObject::invokeMethod(this, [this, which, egg = which >= 0, at = s.position, playing = s.playing, wall, len = s.length] { if (show_.options.pictures.isEmpty() && !show_.options.fake) { if (egg) show_.conductor.eggSong(which); if (egg && !show_.conductor.egging()) say(QStringLiteral("easter egg: %2, at %1 s").arg(at, 0, 'f', 1).arg(QLatin1String(eggName(which)))); show_.conductor.egg(egg, at, playing, wall, len); } }, Qt::QueuedConnection);
                }
                const bool fresh = s.key() != shown, twice = !s.picture.isEmpty() && s.picture == seen; // seen twice: not in the middle of changing
                seen = s.picture;
                QImage img;
                if (twice && s.picture != with) img = coverOf(s);
                else if (fresh && twice && since.elapsed() > 2500) img = coverOf(s); // still the one of the song before: the same album, it seems. If not, it is changed when the right one comes
                if (img.isNull() && fresh && since.elapsed() > (s.byTitle ? 600 : s.late ? 12000 : 6000) && (s.picture.isEmpty() || coverOf(s).isNull())) {
                    // The program shows none: looked up by the song's name (fetchCover), unless --offline. Else its name, written.
                    if (show_.options.lookup != 0 && !s.artist.isEmpty()) {
                        QString note;
                        const QByteArray got = fetchCover(s.title, s.artist, &note);
                        say(note);
                        const Song now = currentSong();
                        if (!got.isEmpty() && (now.title.isEmpty() || now.key() == s.key())) { s.picture = got; img = coverOf(s); }
                    }
                    if (img.isNull()) { img = writtenCover(s.title, s.artist); s.picture = "none"; }
                }
                if (img.isNull()) continue;
                say(QStringLiteral("song: %1 (%2)%3").arg(s.title + (s.from.isEmpty() ? QString() : QStringLiteral(", from ") + s.from), s.picture == "none" ? QStringLiteral("it has no cover") : QStringLiteral("%1x%2").arg(img.width()).arg(img.height()), fresh ? QString() : QStringLiteral(": the cover came later")));
                shown = s.key();
                with = s.picture;
                const int song = fresh ? ++song_ : song_.load();
                CoverData c = show_.make(img, s.artist, s.title);
                QMetaObject::invokeMethod(this, [this, c = std::move(c), s] {
                    if (!show_.options.pictures.isEmpty()) return;
                    show_.use(c, s.genre);
                }, Qt::QueuedConnection);
                if (fresh) askLater(s.artist, s.title, song);
            }
        }).detach();
    }
    void nextPicture(int by)
    {
        if (!ready_ || busy_) return;
        const QStringList& list = show_.options.pictures;
        QImage fallback;
        QString path;
        if (list.isEmpty()) { if (show_.picture == 0) return; show_.picture = 0; fallback = placeholderCover(); }
        else { show_.picture = int((show_.picture + by + list.size()) % list.size()); path = list[show_.picture]; }
        busy_ = true;
        show_.sinceSwap = 0;
        std::thread([this, path, fallback] {
            const QImage img = path.isEmpty() ? fallback : readPicture(path);
            CoverData c = img.isNull() ? CoverData{} : show_.make(img, show_.options.artist, show_.options.title);
            askLater(show_.options.artist, show_.options.title, ++song_);
            QMetaObject::invokeMethod(this, [this, c = std::move(c), path] {
                busy_ = false;
                if (c.homes.empty()) say("cannot read " + path); else show_.use(c);
            }, Qt::QueuedConnection);
        }).detach();
    }
    void render()
    {
        if (!rhi_ || !chain_ || !(isExposed() || unseen_ || desk_.on()) || !show_.stage.error.isEmpty()) return;
        if (desk_.on() && covered_ && show_.panel.choices.deskRest) { later(250); due_ = 0; return; } // nobody sees the desktop
        if (screens_.size() > 1 && int(total_) != pretended_) { pretended_ = int(total_); useDisplay(pretendDisplay(screens_[pretended_ % screens_.size()])); }
        if (!fit()) { later(200); return; } // no size (made small): asked again
        chain_->wait();
        QDxgiVSyncService::instance()->beginFrame(card_);
        QRhiCommandBuffer* cb = nullptr;
        if (rhi_->beginOffscreenFrame(&cb) != QRhi::FrameOpSuccess) { later(50); return; }
        const double dt = std::min(0.05, clock_.nsecsElapsed() / 1e9);
        clock_.start();
        show_.panel.setNow(int(show_.conductor.scene()), show_.conductor.forced(), fpsNow_);
        show_.panel.step(dt, QSizeF(size()), devicePixelRatio());
        if (!show_.options.clicks.isEmpty() && allFrames_ % 60 == 59) { const QPointF at = show_.options.clicks.takeFirst(); say(QStringLiteral("click %1,%2: %3").arg(at.x()).arg(at.y()).arg(show_.panel.press(at) ? "panel" : "picture")); }
        show_.step(cb, chain_->target(), dt);
        rhi_->endOffscreenFrame();
        chain_->present();
        show_.sinceSwap += dt;
        if (show_.options.swap > 0 && show_.sinceSwap > show_.options.swap && show_.options.pictures.size() > 1) nextPicture(1);
        ++frames_; ++allFrames_; total_ += dt;
        if (show_.options.exitAfter > 0 && total_ > show_.options.exitAfter) { say(QStringLiteral("window: %1 frames in %2 s, %3x%4").arg(allFrames_).arg(total_, 0, 'f', 1).arg(chain_->size().width()).arg(chain_->size().height())); QCoreApplication::quit(); return; }
        if ((titleTime_ += dt) > 0.5) {
            fpsNow_ = qRound(frames_ / titleTime_);
            setTitle(QStringLiteral("Atom Player  ·  %1%2  ·  %3 fps  ·  %4k particles").arg(show_.conductor.egging() ? QString::fromLatin1(eggName(show_.conductor.eggSong())) : QLatin1String(sceneName(show_.conductor.scene())),
                     show_.conductor.dark() ? " (dark)" : "").arg(qRound(frames_ / titleTime_)).arg(show_.stage.count() / 1000));
            frames_ = 0; titleTime_ = 0;
        }
        // Nothing to hear: 60 pictures a second are enough. Nothing means silence (paused, between two songs, no music program),
        // about -70 dB: not a quiet part of a song. That was measured against the loudest of late, so a soft intro after a loud
        // song, or a long quiet bridge, dropped to 60 while the music went on (2026-12-20).
        idle_ = show_.last.level > 3e-4f ? 0 : idle_ + dt;
        int cloaked = 0; // on another desktop: nobody sees it
        if (allFrames_ % 30 == 0 && !unseen_ && SUCCEEDED(DwmGetWindowAttribute(HWND(winId()), DWMWA_CLOAKED, &cloaked, sizeof cloaked)) && cloaked) { later(250); due_ = 0; return; }
        const int most = show_.panel.choices.fps, cap = idle_ <= 4 ? most : most > 0 ? std::min(most, 60) : 60;
        if ((idle_ > 4) != slowed_) { slowed_ = idle_ > 4; say(slowed_ ? QStringLiteral("frames: at most 60 a second, nothing sounds") : QStringLiteral("frames: as many as set again, music")); }
        if (cap <= 0) { due_ = 0; requestUpdate(); return; }
        // The next one is due a whole step after this one was, not after it was done: so the steps stay even.
        const qint64 step = 1000000000LL / cap, now = beat_.nsecsElapsed();
        due_ = due_ <= 0 || now - due_ > step ? now + step : due_ + step;
        const qint64 left = due_ - now;
        if (left > 1500000) later(int((left - 500000) / 1000000)); else requestUpdate();
    }
    // ---- as the desktop's picture (Desk) ----
    bool toDesk(bool want)
    {
        if (want == desk_.on()) return true;
        const HWND hwnd = HWND(winId());
        if (want) {
            wasFull_ = visibility() == FullScreen;
            if (wasFull_) setVisibility(Windowed);
            show_.panel.setOpen(false);
            show_.panel.stopRecording();
            if (!desk_.attach(hwnd, show_.panel.choices.deskScreen == 1)) { say("desktop: cannot go there, " + desk_.note); if (wasFull_) setVisibility(FullScreen); return false; }
            RECT r{};
            GetClientRect(hwnd, &r);
            say(QStringLiteral("desktop: behind the icons, %1x%2").arg(r.right).arg(r.bottom));
            if (!show_.options.hidden && !desk_.test()) {
                const QString key = show_.panel.choices.keys[0].vk ? show_.panel.choices.keys[0].name : QString();
                desk_.tray(true, key.isEmpty() ? QStringLiteral("Atom Player 壁纸：点这里回到窗口") : QStringLiteral("Atom Player 壁纸：点这里或按 %1 回到窗口").arg(key));
            }
            covered_ = false;
            deskTimer_.start();
        } else {
            deskTimer_.stop();
            desk_.tray(false);
            desk_.detach();
            covered_ = false;
            say("desktop: a window again");
            if (wasFull_) setVisibility(FullScreen);
            if (!show_.options.hidden) { raise(); requestActivate(); }
        }
        requestUpdate();
        return true;
    }
    // At start: Explorer may not be there yet (it was started again): asked once a second for a while.
    void startOnDesk(int tries)
    {
        if (toDesk(true)) {
            if (show_.options.hidden) showNoActivate(); else show(); // Qt learns it is shown; the window stays behind the icons
            desk_.again();
            return;
        }
        if (tries < 20) { QTimer::singleShot(1000, this, [this, tries] { startOnDesk(tries + 1); }); return; }
        if (show_.options.hidden) showNoActivate(); else show();
    }
    void deskTick()
    {
        const bool covered = desk_.look();
        if (covered == covered_) return;
        covered_ = covered;
        if (show_.panel.choices.deskRest) say(covered ? QStringLiteral("desktop: covered, resting") : QStringLiteral("desktop: seen again"));
        if (!covered) requestUpdate();
    }
    void leaveFromDesk() { closing_ = true; deskTimer_.stop(); desk_.tray(false); desk_.detach(false); QCoreApplication::quit(); }
    // The key that goes to the desktop and back, anywhere in Windows. Tests never take one from the person.
    // The keys that work anywhere in Windows (ids 1 and 2: choices.keys 0 and 1). Tests never take one from the person.
    void useKey()
    {
        const HWND hwnd = HWND(winId());
        for (int k = 0; k < 2; ++k) {
            UnregisterHotKey(hwnd, k + 1);
            const Choices::Hot& h = show_.panel.choices.keys[k];
            show_.panel.setKeyNote(k, {});
            if (show_.options.hidden || !h.vk) continue;
            const char* what = k ? "next scene key: " : "desktop key: ";
            if (RegisterHotKey(hwnd, k + 1, UINT(h.mods) | MOD_NOREPEAT, UINT(h.vk))) say(what + h.name);
            else { show_.panel.setKeyNote(k, QStringLiteral("%1 被别的程序占用了，换一个吧。").arg(h.name)); say(what + h.name + " is taken"); }
        }
    }
    void nextScene(int by)
    {
        show_.conductor.next(by);
        say(QStringLiteral("scene by hand: %1%2").arg(QLatin1String(sceneName(show_.conductor.scene())), show_.conductor.forced() >= 0 ? QStringLiteral(" (held)") : QString()));
    }
    void recordKey(QKeyEvent* e)
    {
        const int k = e->key();
        if (k == Qt::Key_Escape) { show_.panel.stopRecording(); return; }
        if (k == 0 || k == Qt::Key_unknown || k == Qt::Key_Control || k == Qt::Key_Alt || k == Qt::Key_Shift || k == Qt::Key_Meta || k == Qt::Key_AltGr) return;
        const Qt::KeyboardModifiers m = e->modifiers();
        const int mods = (m & Qt::AltModifier ? 1 : 0) | (m & Qt::ControlModifier ? 2 : 0) | (m & Qt::ShiftModifier ? 4 : 0) | (m & Qt::MetaModifier ? 8 : 0);
        if (!(mods & 11)) { show_.panel.setKeyNote(show_.panel.recordingFor(), QStringLiteral("要带 Ctrl、Alt 或 Win。")); return; }
        const UINT vk = UINT(e->nativeVirtualKey());
        if (!vk) return;
        LONG scan = LONG(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC)) << 16;
        if ((vk >= VK_PRIOR && vk <= VK_DOWN) || vk == VK_INSERT || vk == VK_DELETE || vk == VK_DIVIDE || vk == VK_NUMLOCK) scan |= 1 << 24;
        wchar_t name[64] = L"";
        QString key = GetKeyNameTextW(scan, name, 64) > 0 ? QString::fromWCharArray(name) : QKeySequence(k).toString(QKeySequence::NativeText);
        if (key.size() == 1) key = key.toUpper();
        QStringList parts;
        if (mods & 2) parts << QStringLiteral("Ctrl");
        if (mods & 1) parts << QStringLiteral("Alt");
        if (mods & 4) parts << QStringLiteral("Shift");
        if (mods & 8) parts << QStringLiteral("Win");
        parts << key;
        Choices::Hot& h = show_.panel.choices.keys[show_.panel.recordingFor()];
        h.mods = mods;
        h.vk = int(vk);
        h.name = parts.join(QStringLiteral(" + "));
        show_.panel.stopRecording();
        useKey();
        if (show_.panel.changed) show_.panel.changed(); // kept
    }
    void later(int ms)
    {
        if (waiting_) return;
        waiting_ = true;
        QTimer::singleShot(ms, Qt::PreciseTimer, this, [this] { waiting_ = false; requestUpdate(); });
    }
    void release()
    {
        over_.set();
        if (watcher_.joinable()) watcher_.join();
        if (chain_) QDxgiVSyncService::instance()->unregisterWindow(this);
        chain_.reset();
    }
    struct Bell { // "stop now", without waiting for the half second to be up
        std::mutex m;
        std::condition_variable c;
        bool rung = false;
        void set() { { std::lock_guard l(m); rung = true; } c.notify_all(); }
        bool within(int ms) { std::unique_lock l(m); return c.wait_for(l, std::chrono::milliseconds(ms), [this] { return rung; }); }
    };

    // In this order: what was made last goes first, the graphics device last of all.
    std::unique_ptr<QRhi> rhi_;
    std::unique_ptr<Chain> chain_;
    Bell over_;
    std::thread watcher_;
    LUID card_{};
    QStringList screens_;
    int pretended_ = 0;
    Output::Format asked_ = Output::Bits8;
    QSize drawn_;
    Show show_;
    Icon icon_;
    QElapsedTimer clock_, beat_;
    qint64 due_ = 0;
    int fpsNow_ = 0;
    QPointF last_;
    bool mine_ = false, ready_ = false, busy_ = false, unseen_ = false;
    int frames_ = 0, allFrames_ = 0;
    double total_ = 0;
    double titleTime_ = 0, idle_ = 0;
    bool slowed_ = false;
    bool waiting_ = false;
    Desk desk_;
    QTimer deskTimer_;
    bool covered_ = false, wasFull_ = false, closing_ = false;
    std::atomic<int> song_{0};
};

// What was written for a better screen than a picture file knows: as an ordinary screen would show it, and so dark that the brightest light just fits. With numbers.
QImage seen(const QRhiReadbackResult& got, const Output& out, QImage* low)
{
    const int w = got.pixelSize.width(), h = got.pixelSize.height();
    const auto* v = reinterpret_cast<const qfloat16*>(got.data.constData());
    const bool linear = out.format == Output::Linear;
    QImage one(w, h, QImage::Format_RGB888);
    *low = QImage(w, h, QImage::Format_RGB888);
    double sum = 0, top = 0;
    qint64 over = 0, wide = 0, bad = 0;
    auto code = [](float x) { return uchar(std::clamp(std::pow(std::max(0.f, x), 1 / 2.2f), 0.f, 1.f) * 255 + 0.5f); };
    for (int y = 0; y < h; ++y) {
        uchar *a = one.scanLine(y), *b = low->scanLine(y);
        for (int x = 0; x < w; ++x, v += 4, a += 3, b += 3) {
            const float c[3] = {v[0], v[1], v[2]};
            if (!std::isfinite(c[0] + c[1] + c[2])) { ++bad; continue; }
            const float m = std::max({c[0], c[1], c[2]});
            sum += 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2];
            top = std::max(top, double(m));
            over += m > out.white * 1.02f;
            wide += std::min({c[0], c[1], c[2]}) < -0.01f * m && m > 0.05f;
            for (int k = 0; k < 3; ++k) { a[k] = linear ? code(c[k] / out.white) : uchar(std::clamp(c[k], 0.f, 1.f) * 255 + 0.5f); b[k] = code(c[k] / out.white / out.head); }
        }
    }
    const double n = double(w) * h;
    if (linear) say(QStringLiteral("light: mean %1 nits, most %2 nits, %3 in 100 brighter than white, %4 in 100 beyond sRGB, %5 broken").arg(sum / n * 80, 0, 'f', 1).arg(top * 80, 0, 'f', 0).arg(over * 100 / n, 0, 'f', 2).arg(wide * 100 / n, 0, 'f', 2).arg(bad));
    if (!linear || out.head <= 1.001f) *low = {};
    return one;
}

// No window at all: for checking the picture without putting anything on the screen.
int shoot(const Options& o)
{
    QRhiD3D11InitParams params;
    std::unique_ptr<QRhi> rhi(QRhi::create(QRhi::D3D11, &params));
    if (!rhi) { say("no Direct3D 11"); return 2; }
    say(QStringLiteral("graphics: %1").arg(QString::fromUtf8(rhi->driverInfo().deviceName)));
    std::unique_ptr<QRhiTexture> tex(rhi->newTexture(o.screens.isEmpty() ? QRhiTexture::RGBA8 : QRhiTexture::RGBA16F, o.size, 1, QRhiTexture::RenderTarget | QRhiTexture::UsedAsTransferSource));
    tex->create();
    std::unique_ptr<QRhiTextureRenderTarget> rt(rhi->newTextureRenderTarget(QRhiTextureRenderTargetDescription(QRhiColorAttachment(tex.get()))));
    std::unique_ptr<QRhiRenderPassDescriptor> pass(rt->newCompatibleRenderPassDescriptor());
    rt->setRenderPassDescriptor(pass.get());
    rt->create();
    auto show = std::make_unique<Show>();
    show->options = o;
    if (!o.screens.isEmpty()) { show->display = pretendDisplay(o.screens.first()); say("screen: " + show->display.note()); }
    if (!show->stage.init(rhi.get(), pass.get(), o.count)) { say(show->stage.error); return 3; }
    if (!show->stage.useFilm(filmFile(), true)) say("easter egg film: " + show->stage.error);
    show->stage.resize(o.size);
    show->conductor.setAspect(float(o.size.width()) / std::max(1, o.size.height()));
    if (!show->stage.error.isEmpty()) { say(show->stage.error); return 3; }
    show->openPanel(rhi.get(), pass.get());
    show->depth.open(modelPath());
    say(show->depth.note());
    if (o.scene >= 0) show->conductor.force(o.scene);
    std::vector<CoverData> covers;
    int eggWhich = -1;
    double eggAt = -1; // the song that plays is the easter egg's, this far into it
    if (o.pictures.isEmpty() && !o.fake) {
        std::thread([&] { winrtReady(); const Song s = currentSong(); if (o.egg <= 0 && (eggWhich = eggOf(s)) >= 0) { eggAt = std::max(s.position, 0.0); say(QStringLiteral("easter egg: %1 - %2, at %3 s").arg(s.title, s.artist).arg(s.position, 0, 'f', 1)); } QImage img = coverOf(s); if (img.isNull() && !s.artist.isEmpty()) img = writtenCover(s.title, s.artist); say(QStringLiteral("song: %1 - %2, cover %3x%4").arg(s.title, s.artist).arg(img.width()).arg(img.height())); if (!img.isNull()) covers.push_back(show->make(img, s.artist, s.title)); }).join();
    }
    if (o.live) { show->listening = true; show->ear.start(); }
    if (covers.empty() && o.pictures.isEmpty()) covers.push_back(show->make(placeholderCover()));
    for (const QString& p : o.pictures) { const QImage img = readPicture(p); if (!img.isNull()) covers.push_back(show->make(img, o.artist, o.title)); else say("cannot read " + p); }
    if (covers.empty()) return 4;
    show->use(covers[0]);
    if (o.egg > 0) show->conductor.eggTest(o.egg);
    else if (eggAt >= 0) { show->conductor.eggSong(eggWhich); show->conductor.egg(true, eggAt); }
    else if (!o.title.isEmpty()) { Song named; named.title = o.title; named.artist = o.artist; if (const int w = eggOf(named); w >= 0) { say(QStringLiteral("easter egg: by --title, %1").arg(QLatin1String(eggName(w)))); show->conductor.eggSong(w); show->conductor.egg(true, 0); } }
    if (!o.bench.isEmpty()) {
        QString line = QStringLiteral("ms for one picture:");
        double sum = 0;
        int many = 0;
        auto run = [&](int n) {
            for (int k = 0; k < n; ++k) {
                QRhiCommandBuffer* cb = nullptr;
                if (rhi->beginOffscreenFrame(&cb) != QRhi::FrameOpSuccess) return;
                show->step(cb, rt.get(), 1 / 60.0);
                rhi->endOffscreenFrame();
            }
            rhi->finish();
        };
        if (o.bench.first() == QLatin1String("egg")) { // --bench egg --egg 640 --times ...: the easter egg at these seconds
            for (double t : o.times) {
                show->conductor.eggTest(t);
                run(240);
                double best = 1e9;
                for (int again = 0; again < 3; ++again) { show->conductor.eggTest(t); QElapsedTimer c; c.start(); run(120); best = std::min(best, c.nsecsElapsed() / 1e6 / 120); }
                line += QStringLiteral(" %1 s %2").arg(t).arg(best, 0, 'f', 2);
            }
            say(line);
            return 0;
        }
        run(1500);
        for (int k = 0; k < kScenes; ++k) {
            if (o.bench.first() != QLatin1String("all") && !o.bench.contains(QLatin1String(sceneName(Scene(k))))) continue;
            show->conductor.force(k);
            run(240);
            double best = 1e9;
            for (int again = 0; again < 3; ++again) { QElapsedTimer t; t.start(); run(300); best = std::min(best, t.nsecsElapsed() / 1e6 / 300); }
            line += QStringLiteral(" %1 %2").arg(QLatin1String(sceneName(Scene(k)))).arg(best, 0, 'f', 2);
            sum += best;
            ++many;
        }
        say(line + QStringLiteral(" | mean %1").arg(sum / std::max(1, many), 0, 'f', 3));
        return 0;
    }
    if (o.shot == "-") _setmode(_fileno(stdout), _O_BINARY);
    else QDir().mkpath(o.shot);
    QList<double> times = o.times.isEmpty() ? QList<double>{3} : o.times;
    std::sort(times.begin(), times.end());
    double dt = 1 / 60.0;
    QElapsedTimer pace;
    pace.start();
    QString heard;
    double t = 0, sinceSwap = 0;
    size_t at = 0;
    QElapsedTimer timer;
    timer.start();
    int frames = 0;
    std::multiset<double> todo(times.begin(), times.end());
    int dropsSeen = 0;
    bool building = false;
    double told = 0, low = 0, mid = 0, high = 0, loud = 0, hit = 0;
    int n = 0;
    while (!todo.empty()) {
        QRhiReadbackResult got;
        double want = 0;
        while (true) {
            if (o.live) { // at the music's own pace
                while (pace.nsecsElapsed() < 8000000) Sleep(1);
                dt = std::min(0.05, pace.nsecsElapsed() / 1e9);
                pace.restart();
                if (const QString now = show->ear.state(); now != heard) { heard = now; say(QStringLiteral("%1 s: %2").arg(t, 0, 'f', 1).arg(heard)); }
            }
            want = *todo.begin();
            const bool last = t + dt >= want;
            show->panel.setNow(int(show->conductor.scene()), show->conductor.forced(), 60);
            if (o.point.x() >= 0) { show->panel.move(o.point); if (frames == 40) show->panel.wheel(o.point, o.wheel); }
            show->panel.step(dt, QSizeF(o.size) / o.ratio, o.ratio);
            if (!show->options.clicks.isEmpty() && frames % 30 == 29) show->panel.press(show->options.clicks.takeFirst());
            QRhiCommandBuffer* cb = nullptr;
            if (rhi->beginOffscreenFrame(&cb) != QRhi::FrameOpSuccess) return 5;
            show->step(cb, rt.get(), dt);
            if (last) { QRhiResourceUpdateBatch* u = rhi->nextResourceUpdateBatch(); u->readBackTexture({tex.get()}, &got); cb->resourceUpdate(u); }
            rhi->endOffscreenFrame();
            t += dt; sinceSwap += dt; ++frames;
            if (o.live || !o.levels.empty()) { // how the levels went, to tune by (numbers only)
                const Features& f = show->last;
                low += f.bass; mid += f.mid; high += f.high; loud += f.loud; hit = std::max(hit, double(f.hit)); ++n;
                if (o.live && (f.hit > 0 || f.kick > 0 || f.snare > 0)) say(QStringLiteral("* %1 hit %2%3 kick %4 snare %5 bpm %6 sure %7").arg(t, 0, 'f', 3).arg(f.hit, 0, 'f', 2).arg(f.onBeat ? " on" : "").arg(f.kick, 0, 'f', 2).arg(f.snare, 0, 'f', 2).arg(f.bpm, 0, 'f', 1).arg(f.sure, 0, 'f', 2));
                if (const bool builds = show->conductor.look.build > 0.25f; builds != building) { building = builds; say(QStringLiteral("%1 %2").arg(t, 0, 'f', 2).arg(QLatin1String(builds ? "BUILD" : "build over"))); }
                const int drops = show->conductor.drops();
                if (drops > dropsSeen && !last) { dropsSeen = drops; say(QStringLiteral("%1 DROP").arg(t, 0, 'f', 2)); for (double d : {0.12, 0.5, 1.6}) todo.insert(t + d); }
                if (t - told >= 1) {
                    say(QStringLiteral("%1 | %2 %3 %4 loud %5 hit %6 | energy %7 %8%9").arg(int(t), 3).arg(low / n, 0, 'f', 2).arg(mid / n, 0, 'f', 2).arg(high / n, 0, 'f', 2).arg(loud / n, 0, 'f', 2).arg(hit, 0, 'f', 2)
                        .arg(show->conductor.energy(), 0, 'f', 2).arg(QLatin1String(sceneName(show->conductor.scene())), show->conductor.dark() ? " dark" : ""));
                    told = t; low = mid = high = loud = hit = 0; n = 0;
                }
            }
            if (show->conductor.egging() && int(t + dt) / 5 != int(t) / 5) say(QStringLiteral("egg: %1 s, show %2:%3, %4 drops heard").arg(t + dt, 0, 'f', 1).arg(int(show->conductor.eggTime()) / 60).arg(std::fmod(show->conductor.eggTime(), 60.0), 4, 'f', 1, QChar('0')).arg(show->conductor.drops()));
            if (o.swap > 0 && sinceSwap > o.swap && covers.size() > 1) { sinceSwap = 0; at = (at + 1) % covers.size(); show->use(covers[at]); }
            if (last) break;
        }
        todo.erase(todo.begin());
        QImage img, low;
        if (o.screens.isEmpty()) img = QImage(reinterpret_cast<const uchar*>(got.data.constData()), got.pixelSize.width(), got.pixelSize.height(), QImage::Format_RGBA8888);
        else img = seen(got, show->stage.output(), &low);
        if (o.shot == "-") { // straight out as raw 8-bit RGBA, one picture after another (for a video, without filling the disk)
            for (int y = 0; y < img.height(); ++y) if (std::fwrite(img.constScanLine(y), 4, size_t(img.width()), stdout) != size_t(img.width())) return 6;
            continue;
        }
        const double S = show->conductor.eggTime();
        const QString name = QStringLiteral("%1/t%2-%3.png").arg(o.shot).arg(qRound(want * 100), 6, 10, QChar('0')).arg(show->conductor.egging() ? QStringLiteral("egg%1m%2").arg(int(S) / 60).arg(S - 60 * (int(S) / 60), 4, 'f', 1, QChar('0')) : QLatin1String(sceneName(show->conductor.scene())));
        img.convertToFormat(QImage::Format_RGB888).save(name);
        if (o.floats && !o.screens.isEmpty()) { QFile raw(QString(name).replace(QLatin1String(".png"), QLatin1String(".f16"))); if (raw.open(QIODevice::WriteOnly)) raw.write(got.data); }
        if (!low.isNull()) low.save(QString(name).replace(QLatin1String(".png"), QLatin1String("-low.jpg")));
        if (o.live) say(QStringLiteral("   low %1 mid %2 high %3 loud %4, %5 beats, %6 drops").arg(show->last.bass, 0, 'f', 2).arg(show->last.mid, 0, 'f', 2).arg(show->last.high, 0, 'f', 2).arg(show->last.loud, 0, 'f', 2).arg(show->beats).arg(show->conductor.drops()));
        say(QStringLiteral("%1  scene %2%3 energy %4 bright %5 melt %6").arg(name, QLatin1String(sceneName(show->conductor.scene())), show->conductor.dark() ? " dark" : "").arg(show->conductor.energy(), 0, 'f', 2).arg(show->conductor.look.bright, 0, 'f', 2).arg(show->conductor.look.melt, 0, 'f', 2));
    }
    say(QStringLiteral("%1 frames in %2 ms").arg(frames).arg(timer.elapsed()));
    return 0;
}

} // namespace

// --synctest: the easter egg's keeping to the song (Film::locate, Film::match) tried on a file, without a window or a sound:
// the file is put through Ear as if it were heard from --from on; every half second where the sound says the song is.
int syncTest(const Options& o)
{
    QFile f(o.sync);
    if (!f.open(QIODevice::ReadOnly)) { say("no " + o.sync); return 3; }
    const QByteArray b = f.readAll();
    const float* x = reinterpret_cast<const float*>(b.constData());
    const qint64 N = b.size() / 4;
    SongSound film;
    { Film whole; if (!whole.load(filmFile())) { say("film: " + whole.error); return 4; } film = whole; }
    Ear ear;
    static float bands[3][600];
    const float* live[3] = {bands[0], bands[1], bands[2]};
    const qint64 s0 = qint64(o.syncFrom * 48000), s1 = std::min(N, s0 + qint64(o.syncFor * 48000));
    int found = 0, wrong = 0, tries = 0;
    double lastP = -9, lastAt = 0;
    int agree = 0;
    for (qint64 s = s0; s + 24000 <= s1; s += 24000) {
        ear.test(x + s, 24000, double(s - s0) / 48000);
        double at = 0;
        int n = ear.lows(bands[0], 600, &at);
        if (n < 600 && n >= 300) n = ear.lows(bands[0], 300, &at);
        for (int c = 1; c < 3 && n >= 300; ++c) { double a2 = 0; ear.lows(bands[c], n, &a2, c); }
        const double truth = double(s + 24000) / 48000; // the song's second of the last one heard
        QString line = QStringLiteral("song %1:").arg(truth, 0, 'f', 2);
        if (n >= 600) {
            double sure = 0;
            const double p = film.locate(live, 3, n, -1, &sure);
            ++tries;
            const bool ok = std::abs(p - truth) < 0.05;
            if (sure > 0.5) { if (ok) ++found; else ++wrong; }
            agree = sure > 0.5 && std::abs(p - (lastP + (at - lastAt))) < 0.08 ? agree + 1 : sure > 0.5 ? 1 : 0;
            lastP = p; lastAt = at;
            line += QStringLiteral(" located %1 (%2 ms off) sure %3%4").arg(p, 0, 'f', 2).arg(int(std::lround((p - truth) * 1000))).arg(sure, 0, 'f', 2).arg(agree >= 2 ? " FOUND" : "");
        }
        if (n >= 300) {
            double sure = 0;
            const double ahead = film.match(live, 3, n, truth - o.syncLie / 1000, &sure);
            line += QStringLiteral("   match %1 ms (should be %2) sure %3").arg(int(std::lround(ahead * 1000))).arg(int(std::lround(o.syncLie))).arg(sure, 0, 'f', 2);
        }
        say(line);
    }
    say(QStringLiteral("located: %1 of %2 right and sure, %3 wrong and sure").arg(found).arg(tries).arg(wrong));
    return 0;
}

int main(int argc, char** argv)
{
    QGuiApplication app(argc, argv);
    const Options o = parse(app.arguments());
    if (!o.unknown.isEmpty()) { say("unknown option " + o.unknown); return 2; }
    if (!o.shot.isEmpty() || !o.bench.isEmpty()) return shoot(o); // timing never opens a window either
    if (!o.sync.isEmpty()) return syncTest(o);
    Window w(o);
    w.start();
    if (o.exitAfter > 0) QTimer::singleShot(int((o.exitAfter + 15) * 1000), &app, [] { say("window: never drawn"); QCoreApplication::exit(6); });
    return app.exec();
}
