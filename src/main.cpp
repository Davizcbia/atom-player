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
#include "Pace.h"
#include "Panel.h"
#include "Icon.h"
#include "Desk.h"
#include <cstdio>
#include <fcntl.h>
#include <io.h>
#include <cstring>
#include <QColorSpace>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImageReader>
#include <QKeyEvent>
#include <QKeySequence>
#include <QDesktopServices>
#include <QEventLoop>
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
#include <future>
#include <condition_variable>
#include <mutex>
#include <set>
#include <thread>
#include <windows.h>
#include <tlhelp32.h>
#include <objbase.h>
#include <dwmapi.h>
#include <psapi.h>
#include "Probe.h"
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

// Milliseconds since Windows started this program.
int sinceBegin()
{
    FILETIME began, a, b, c, now;
    GetProcessTimes(GetCurrentProcess(), &began, &a, &b, &c);
    GetSystemTimePreciseAsFileTime(&now);
    const auto n = [](const FILETIME& f) { return (qint64(f.dwHighDateTime) << 32) | f.dwLowDateTime; };
    return int((n(now) - n(began)) / 10000);
}

struct Options {
    QStringList pictures;
    QString shot, dump, logo, artist, title;
    QString hear;
    int lookup = -1; // ask the net for the artist's logo: 1 yes, 0 no; otherwise yes in the window, no when only taking pictures
    QList<double> times;
    QSize size{1600, 900};
    int count = 600000, scene = -1, grow = 0;
    bool sand = false, noSand = false;
    double swap = 0;
    bool quiet = false, hidden = false, fake = false;
    bool desk = false;         // --wallpaper: starts as the desktop's picture (Desk)
    double exitAfter = 0;
    bool floats = false;       // --floats: with --screen, the numbers themselves as they go to the screen (16 bit floating point RGBA) beside each picture
    QStringList screens;       // --screen hdr:1000:200:250:0.98 (see pretendDisplay): as if on such a screen; in a window several, with commas: each for a second
    QString settings;          // --settings <file>: for tests; they never touch the window's own
    QString themeKey;          // --theme-key <key>: where it is written whether Windows is dark (tests)
    int panel = -1;            // --panel 0|1: with the side bar open, at that page
    QString parts;             // --parts song.f32 (48 kHz, mono): heard without a sound; what would be kept of it, and the parts worked out from that
    bool notice = false, hint = false; // --notice: the warning, as if it had never been read; --hint: the hint to a new person
    QList<QPointF> clicks;     // --click x,y;x,y: pressed there, one after the other (tests)
    QPointF point{-99, -99};   // --point x,y: the mouse is there (tests)
    QList<std::array<double, 3>> mouse; // --mouse t,x,y;t,x,y: pictures with the mouse on its way from one to the next (tests, films)
    double ratio = 1, wheel = 0; // --ratio 1.5: as on a screen with large letters; --wheel -600: turned that far at --point
    QStringList bench; // --bench all|form,drift: how long one picture of each scene takes on the graphics card
    bool live = false;
    int kind = -1;  // --kind: the music is taken for this, whatever it sounds like
    int music = -1; // --music: the made-up song is of this kind
    std::vector<Features> levels; // one a second, see --levels
    std::vector<std::pair<double, Features>> strokes; // and every drum of it, with its time
    float zoom = 1;
    int eggSong = 0;
    bool phoenix = false; // --phoenix: pictures of the second easter egg; --times are the seconds of its recording
    double egg = -1; // --egg 640: pictures of the easter egg from that second of the show's recording (Conductor::eggTest)
    QString sync; double syncFrom = 0, syncFor = 30, syncLie = 0; int syncJumps = 0; // --synctest <48 kHz mono float32 song> --from s --for s --lie ms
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

// Which easter egg a song has: 0 I'll Come Runnin', 1 and 2 the phoenix (Phoenix.h), -1 none. The phoenix is the end of the same
// show; two songs have its music (below). 3 Go Back (GoBack.h): John Summit, Sub Focus & Julia Church, the original (3:41), no remix.
// The phoenix's two: "Good Things Fall Apart vs. Sad Songs" (ASCEND (Tour Edits), 6:06) and "Good Things Fall
// Apart (Live Edit)" or "(Sphere Edit)" (5:06). The single itself and its remixes are other music.
int eggOf(const Song& s)
{
    if (isEgg(s)) return 0;
    auto bare = [](const QString& x) { QString o; for (const QChar c : x.toLower()) if (c.isLetterOrNumber()) o += c; return o; };
    const QString by = bare(s.artist);
    const bool summit = by.contains(QLatin1String("johnsummit")) || by.contains(QLatin1String("subfocus"));
    if (!summit && !by.contains(QLatin1String("illenium"))) return -1;
    QString t = s.title.toLower();
    t.replace(QRegularExpression(QStringLiteral(R"([\(\[]\s*(feat\.?|ft\.?|featuring|with)\s[^\)\]]*[\)\]])")), QString());
    const QString name = bare(t);
    auto lasts = [&](double from, double to) { return s.length <= 1 || (s.length > from && s.length < to); };
    if (summit) return name == QLatin1String("goback") && lasts(215, 226) ? 3 : -1;
    if (name == QLatin1String("goodthingsfallapartvssadsongs") && lasts(360, 372)) return 1;
    if ((name == QLatin1String("goodthingsfallapartliveedit") || name == QLatin1String("goodthingsfallapartsphereedit")) && lasts(300, 312)) return 2;
    return -1;
}
const char* eggName(int which) { return which <= 0 ? "I'll Come Running" : which == 3 ? "Go Back" : "Phoenix"; }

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
        else if (a == "--jumps") o.syncJumps = next().toInt(); // --synctest: so many times put forward or back; how soon it is found
        else if (a == "--eggsong") o.eggSong = next().toInt(); // 1, 2: the phoenix's songs, 3: Go Back, for --synctest and --phoenix (--times are then the song's seconds)
        else if (a == "--dump") o.dump = next();
        else if (a == "--artist") o.artist = next(); // whose pictures these are: looks in the logos folder as it does for a song
        else if (a == "--title") o.title = next();
        else if (a == "--lookup") o.lookup = 1;
        else if (a == "--offline") o.lookup = 0;
        else if (a == "--sand") o.sand = true;      // --shot: with the start (a window has it unless it is turned off)
        else if (a == "--grow") o.grow = next().toInt(); // --shot: after a second so many particles instead (Stage::setNext)
        else if (a == "--no-sand") o.noSand = true;
        else if (a == "--logo") o.logo = next(); // a picture of the artist's mark, for every cover
        else if (a == "--every") { const double n = next().toDouble(); for (int k = 1; k <= int(n * 60); ++k) if (k / 60.0 > o.syncFrom) o.times << k / 60.0; } // with --from before it: only from there on
        else if (a == "--hear") o.hear = next(); // --shot: a sound (raw floats, one channel, 48000 a second) put through Ear as if it were heard
        else if (a == "--times") { for (const QString& t : next().split(',', Qt::SkipEmptyParts)) o.times << t.toDouble(); }
        else if (a == "--size") { const auto p = next().split('x'); if (p.size() == 2) o.size = QSize(p[0].toInt(), p[1].toInt()); }
        else if (a == "--count") o.count = next().toInt();
        else if (a == "--settings") o.settings = next();
        else if (a == "--theme-key") o.themeKey = next();
        else if (a == "--parts") o.parts = next();
        else if (a == "--notice") o.notice = true;
        else if (a == "--hint") o.hint = true;
        else if (a == "--panel") o.panel = next().toInt();
        else if (a == "--click") { for (const QString& c : next().split(';', Qt::SkipEmptyParts)) { const auto p = c.split(','); if (p.size() == 2) o.clicks << QPointF(p[0].toDouble(), p[1].toDouble()); } }
        else if (a == "--ratio") o.ratio = std::max(0.5, next().toDouble());
        else if (a == "--zoom") o.zoom = next().toFloat();
        else if (a == "--wheel") o.wheel = next().toDouble();
        else if (a == "--point") { const auto p = next().split(','); if (p.size() == 2) o.point = QPointF(p[0].toDouble(), p[1].toDouble()); }
        else if (a == "--mouse") { for (const QString& c : next().split(';', Qt::SkipEmptyParts)) { const auto p = c.split(','); if (p.size() == 3) o.mouse << std::array<double, 3>{p[0].toDouble(), p[1].toDouble(), p[2].toDouble()}; } }
        else if (a == "--bench") o.bench = next().split(',', Qt::SkipEmptyParts);
        else if (a == "--floats") o.floats = true;
        else if (a == "--screen") o.screens = next().split(',', Qt::SkipEmptyParts);
        else if (a == "--swap") o.swap = next().toDouble();
        else if (a == "--quiet") o.quiet = true;
        else if (a == "--egg") o.egg = next().toDouble();
        else if (a == "--phoenix") { o.phoenix = true; o.egg = 0; }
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

QString modelPath(const QString& file = QStringLiteral("depth-anything-v2-small.onnx"))
{
    const QString near = QCoreApplication::applicationDirPath() + "/models/" + file;
    return QFileInfo::exists(near) ? near : QStringLiteral(ATOM_ROOT "/models/") + file;
}

// The easter egg's earth and moon: NASA's Blue Marble with Solar System Scope's clouds, NASA's moon (LRO) with its heights.
// Read only when that song comes. false: the files are not there.
QString filmFile() // the easter egg's film part (Film.h): next to the program, else where it is made
{
    const QString near = QCoreApplication::applicationDirPath() + "/egg/comerunnin.bin";
    return QFileInfo::exists(near) ? near : QStringLiteral(ATOM_ROOT "/egg/comerunnin.bin");
}

QString goBackFolder() // the third easter egg (GoBack.h)
{
    const QString near = QCoreApplication::applicationDirPath() + "/egg/goback";
    return QFileInfo::exists(near + "/show.txt") ? near : QStringLiteral(ATOM_ROOT "/egg/goback");
}

QString phoenixFolder() // the second easter egg (Phoenix.h)
{
    const QString near = QCoreApplication::applicationDirPath() + "/egg/phoenix";
    return QFileInfo::exists(near + "/flight.txt") ? near : QStringLiteral(ATOM_ROOT "/egg/phoenix");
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
    // The start: a wall of sand stands while everything is loaded, then the wind takes it and the program's mark is left.
    // At most two seconds from the first picture on (kStart). What arrives meanwhile (the song's cover) waits for the end.
    static constexpr double kStart = 2.0, kWind = 1.45, kStill = 0.25, kSeen = 0.45;
    struct { bool on = false, ready = false, hurry = false; double age = 0, readyAge = 0, st = -1, rate = 0; } sand;
    std::unique_ptr<std::pair<CoverData, QString>> held;
    void startSand() { sand = {}; sand.on = true; conductor.eggLater(true); }
    void hurrySand() { sand.hurry = true; }
    void stepSand(double dt)
    {
        if (!sand.on) return;
        sand.age += dt;
        if (sand.st < 0 && sand.ready && sand.age >= sand.readyAge + 0.05 && (sand.age >= kStill || sand.hurry)) { sand.st = 0; sand.rate = kWind / std::clamp(kStart - sand.age, 0.6, kWind); say(QStringLiteral("start: the wind after %1 s").arg(sand.age, 0, 'f', 2)); }
        else if (sand.st >= 0) sand.st += dt * (sand.hurry ? std::max(sand.rate, kWind / 0.35) : sand.rate);
        if (sand.st >= kWind + kSeen) conductor.eggLater(false); // an easter egg comes after the opening, never into it: the mark is seen first
        if (sand.st >= kWind && held && !conductor.eggWaits()) { // on to the song at once
            const auto next = std::move(held);
            say("start: over, the cover that waited");
            use(std::move(next->first), next->second);
        }
        if (sand.st >= kWind + 0.9) { sand.on = false; stage.setSand(false); return; } // until then the picture behind comes back
        stage.setSand(true, float(sand.st < 0 ? -1 : sand.st), sand.ready ? float(std::min(1.0, (sand.age - sand.readyAge) / 0.25)) : 0.f, float(std::min(1.0, sand.age / 0.12)));
    }
    bool sanding() const { return sand.on && sand.st < kWind; }
    Kind kind_ = Kind::Band;
    Display display;

    // The picture is written for the screen it is on.
    void suit()
    {
        const Choices& c = panel.choices;
        const Output o = outputFor(display, c.hdr, c.high, c.wide);
        if (!(o == stage.output())) say(QStringLiteral("output: %1, white %2, lights up to %3 (large ones %4), P3 %5 in 100").arg(QLatin1String(o.format == Output::Linear ? "16 bit linear" : o.format == Output::Bits10 ? "10 bit" : "8 bit")).arg(o.white, 0, 'f', 2).arg(o.head, 0, 'f', 2).arg(o.headFull, 0, 'f', 2).arg(qRound(o.wide * 100)));
        stage.setOutput(o);
        auto zh = [](const char* s) { return Words::of(s); };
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
        conductor.setMild(!c.flicker);
        stage.setCalm(c.calm);
        ear.pure = !c.guess;
        if (!c.remember) forgetSong(false);
        perform();
        suit();
    }

    // ---- what the picture may cost (Choices::Perf, Pace) ----
    Pace pace;
    bool live = false;                        // in a window; pictures for checking have just the particles they were given
    bool battery_ = false;                    // on battery
    std::function<void(int)> remake;          // set by the window: the same cover again with so many particles, made behind the picture
    std::function<bool(int)> roomFor;         // is there memory on the card for so many
    std::atomic<int> want{600000};            // what new covers are made with
    bool making = false;                      // one is under way
    bool now_ = false;                        // it is taken as soon as it is ready, not at the next change of scene
    double waited_ = 0, paceSaid_ = 0;
    QSize size_{1600, 900};
    std::shared_ptr<CoverData> kept;          // the cover that is shown, without its particles
    int slowFor_ = 0;
    bool slow_ = false;                       // 画面优先, and the card cannot keep to the rate
    bool onIt() const { return battery_ && panel.choices.thrift; }
    bool saving() const { return onIt() && !panel.choices.awayByHand; }
    Choices::Perf perf() const { const Choices& c = panel.choices; return !onIt() ? c.perf : c.awayByHand ? c.away : Choices::thrifty(c.perf); }
    double rate() const { const Choices::Perf p = perf(); return p.rate <= 0 ? display.hz : display.hz / std::max(1.0, std::round(display.hz / p.rate)); } // one that does not go into this screen's: the nearest
    int smoothMost(int sharp) const // by itself: the most the card can do, unless it would take too much of its memory
    {
        const double pixels = double(size_.width()) * size_.height() * sharp * sharp / 10000;
        int out = 1;
        for (int n : stage.smooths()) if (n <= 2 || n * pixels <= 4e7) out = std::max(out, n);
        return out;
    }
    static int level(float thousands) { for (int n : {600, 1200, 2400}) if (thousands <= n * 1.001f) return n * 1000; return 4000000; }
    void ask(int count)
    {
        want = count;
        if (count / 256 * 256 == stage.count()) { stage.dropNext(); making = now_ = false; return; }
        making = true;
        if (remake) remake(count);
    }
    void perform()
    {
        const Choices::Perf p = perf();
        if (!live) { stage.setScale(p.sharp / 100.f); if (p.smooth) stage.setSmooth(p.smooth); return; }
        const int most = p.smooth ? p.smooth : smoothMost(p.sharp);
        if (!p.mode) {
            const int count = p.many * 1000 / 256 * 256;
            if (count != want / 256 * 256) { now_ = true; if (!roomFor || roomFor(count)) ask(p.many * 1000); else say("particles: no room on the card for so many"); }
            stage.setScale(p.sharp / 100.f);
            stage.setSmooth(most);
            smooth_ = most;
        } else {
            pace.wish({rate(), float(p.most), most, p.sharp, QStringLiteral("%1x%2 %3% %4Hz %5 %6").arg(size_.width()).arg(size_.height()).arg(p.sharp).arg(qRound(rate())).arg(battery_ ? "battery" : "plugged", display.name)});
            const int least = level(600), top = level(float(p.most));
            if (want < least || want > top) { now_ = true; ask(want < least ? least : top); }
        }
        light();
    }
    int place() const { return conductor.egging() ? conductor.eggSong() == 3 ? Pace::kGoBack : conductor.look.phoenix || conductor.eggSong() ? Pace::kPhoenix : Pace::kFilm : int(conductor.scene()); }
    // The numbers go to the stage.
    void light()
    {
        if (!live) return;
        const Choices::Perf p = perf();
        float active = float(stage.count()) / 1000;
        const bool bird = !p.smooth && (place() == Pace::kPhoenix || place() == Pace::kGoBack); // by itself: eight samples cost these much and show little
        if (!p.mode) stage.setSmooth(bird ? std::min(smooth_, 4) : smooth_);
        if (p.mode) {
            active = std::min(active, pace.grains());
            stage.setScale(pace.sharp() / 100.f);
            stage.setSmooth(bird ? std::min(pace.smooth(), 4) : pace.smooth());
        }
        stage.setShare(active * 1000 / stage.count());
        stage.setEmbers(std::clamp((p.mode ? pace.grains() : float(p.many)) / 600.f, 0.35f, 1.f));
        const int at = place();
        stage.setDim(at < kScenes ? Pace::dim(at, active) : 1.f);
        active_ = active;
    }
    float active_ = 600;
    int smooth_ = 4; // 画面优先: samples for one point
    // Once for every picture, before it is drawn. ms: how long the card worked on one lately (below 0: not known). resting: nothing is learned from it.
    void keepPace(double dt, double ms, bool resting)
    {
        const Choices::Perf p = perf();
        const int at = place();
        const bool other = at != pace.where();
        if (other) pace.place(at);
        bool changed = p.mode && pace.step(dt, ms, resting, stage.count() / 1000.f);
        if (p.mode && kept && !making && !stage.hasNext()) {
            const int need = level(std::min(pace.need(), float(p.most)));
            if (pace.need() * 1000 > stage.count() * 0.99f && need / 256 * 256 > stage.count()) {
                if (!roomFor || roomFor(need)) { say(QStringLiteral("pace: room for %1 thousand").arg(need / 1000)); ask(need); }
                else want = stage.count(); // it stays at what there is
            }
        }
        if (stage.nextReady() && !sanding()) {
            waited_ += dt;
            if (now_ || other || conductor.dark() || conductor.egging() || waited_ > 40) {
                stage.takeNext();
                say(QStringLiteral("particles: now %1 thousand").arg(stage.count() / 1000));
                waited_ = 0;
                now_ = making = false;
                changed = true;
            }
        }
        if (changed || other) light();
        if ((paceSaid_ += dt) > 10) { paceSaid_ = 0; if (p.mode) say(QStringLiteral("pace: %1, %2").arg(at < kScenes ? sceneName(Scene(at)) : at == Pace::kFilm ? "egg 1" : at == Pace::kGoBack ? "go back" : "phoenix").arg(pace.note())); }
    }
    void tellPanel(Panel::Now& n) // what the side bar's light goes by
    {
        n.beat = conductor.look.beatAt;
        n.bass = last.bass; n.mid = last.mid; n.high = last.high; n.kick = last.kick;
        for (int k = 0; k < 3; ++k) n.palette[k] = conductor.look.palette[k];
        n.live = conductor.egging() ? 0 : conductor.look.dome && conductor.look.domeOn > 0.5f ? 2 : 1; // the eggs draw straight to the screen
        n.drops = conductor.drops();
        panel.setNow(n);
    }
    void openPanel(QRhi* rhi, QRhiRenderPassDescriptor* pass)
    {
        if (!options.settings.isEmpty()) panel.choices.load(options.settings);
        Words::useEnglish(panel.choices.english);
        panel.changed = [this] { obey(); if (!options.settings.isEmpty()) panel.choices.save(options.settings); };
        panel.play = [this](int k) { conductor.force(k); };
        panel.init(rhi, pass);
        panel.notice.chosen = [this](int fewer) { panel.choices.calm = fewer; if (fewer) panel.choices.flicker = 0; panel.choices.warned = Notice::kVersion; say(fewer ? "warning: read, fewer flashes" : "warning: read, as it is"); if (panel.changed) panel.changed(); };
        if (options.notice || (live && !options.hidden && !options.settings.isEmpty() && panel.choices.warned < Notice::kVersion)) panel.notice.warn(); // tests only see it when they ask for it
        if (options.panel >= 0) { panel.setTab(options.panel); panel.setOpen(true); }
        panel.setSmooths(stage.smooths());
        if (live && !options.settings.isEmpty()) pace.load(options.settings);
        obey();
    }
    // The artist's mark: a picture of it if there is one (--logo, or the logos folder), else the lettering on the cover.
    CoverData make(QImage img, const QString& artist = {}, const QString& title = {})
    {
        if (img.colorSpace().isValid() && img.colorSpace() != QColorSpace(QColorSpace::SRgb)) // the numbers of a P3 cover mean other colours
            if (const QImage same = img.convertedToColorSpace(QColorSpace(QColorSpace::SRgb)); !same.isNull()) img = same;
        CoverData c = buildCover(img, &depth, live ? want.load() : stage.count(), ++covers, options.dump);
        c.picture = img;
        if (options.lookup == 1 && !options.shot.isEmpty() && options.logo.isEmpty() && !artist.isEmpty()) // in a window it comes later, see askLater
            for (const QString& who : peopleOf(artist, title)) { QString note; fetchLogos(who, &note); if (!note.isEmpty()) say(QStringLiteral("logo: ") + note); }
        c.logos = marksOf(artist, title, options.logo);
        const bool owned = !c.logos.empty(); // the artist's own, not lettering or a written name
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
        { // the artist's name (or the song's) and who stands on the cover, for the places after the Sphere shows
            const QStringList who = artist.isEmpty() ? QStringList() : peopleOf(artist, title);
            const DressFor f{img, c.body, c.layered, who.isEmpty() ? title.section(QStringLiteral(" ("), 0, 0) : who.first(), title, who};
            c.turns = turnsOf(f, owned ? c.logos : std::vector<Logo>());
            c.dress = c.turns->made(0);
            say(QStringLiteral("places: %1").arg(c.dress->note));
            const std::lock_guard<std::mutex> hold(roundsLock_);
            dressFor_ = f;
        }
        remember(img, artist, title, c.logos);
        if (!options.dump.isEmpty() && !c.signs.sheet.isEmpty()) {
            QImage s(kSheet, kSheet, QImage::Format_RGB888);
            for (int y = 0; y < kSheet; ++y) for (int x = 0; x < kSheet; ++x) { const char* p = c.signs.sheet.constData() + (qsizetype(y) * kSheet + x) * 2; s.setPixel(x, y, qRgb(uchar(p[0]), uchar(p[1]), 40)); }
            s.save(options.dump + "/signs.png");
        }
        return c;
    }
    // What the places after the Sphere shows are given: the artist's lettering (wide) and emblem (not wide), and the cover for who stands on it.
    struct DressFor { QImage cover; std::vector<float> body; bool layered = false; QString name, title; QStringList people; };
    DressFor dressFor_; // of the latest song, for logos that come later; roundsLock_
    // Whose turn it is, one after the other: first what they have together, then each of them with the first name and mark that is theirs, then with the second. Who has no picture of a name has it written.
    static std::shared_ptr<DomeTurns> turnsOf(const DressFor& f, const std::vector<Logo>& logos)
    {
        auto out = std::make_shared<DomeTurns>();
        out->cover = f.cover; out->body = f.body; out->field = kField; out->clear = f.layered;
        struct Own { QString name; std::vector<QImage> signs, emblems; };
        std::vector<Own> each;
        QImage both;
        for (const QString& who : f.people) {
            Own o{who, {}, {}};
            const QStringList files = logosOf(who);
            const QString key = files.isEmpty() ? QString() : QFileInfo(files.first()).completeBaseName().section('~', 0, 0);
            if (!key.isEmpty()) for (const Logo& l : logos) if (l.note.section('~', 0, 0) == key) (l.tall < 1 / 2.2f ? o.signs : o.emblems).push_back(l.picture); // wide: lettering
            each.push_back(std::move(o));
        }
        if (each.empty()) { Own o{f.name, {}, {}}; for (const Logo& l : logos) if (l.note != QLatin1String("together")) (l.tall < 1 / 2.2f ? o.signs : o.emblems).push_back(l.picture); each.push_back(std::move(o)); }
        for (const Logo& l : logos) if (l.note == QLatin1String("together") && l.tall < 1 / 2.2f) both = l.picture;
        if (!both.isNull()) { QImage first; for (const Own& o : each) if (first.isNull() && !o.emblems.empty()) first = o.emblems.front(); out->list.push_back({both, first, f.name, false}); }
        size_t rounds = 1;
        for (const Own& o : each) rounds = std::max({rounds, o.signs.size(), o.emblems.size()}) ; if (f.layered) ++rounds;
        for (size_t r = 0; r < std::min<size_t>(rounds, 3); ++r) for (const Own& o : each) {
            const size_t has = std::max({size_t(1), o.signs.size(), o.emblems.size()}) + (f.layered ? 1 : 0);
            if (r >= has || out->list.size() >= 10) continue;
            const bool mark = f.layered && (r + size_t(&o - each.data())) % 2 == 1; // who stands on the cover, and a name or an emblem, by turns
            out->list.push_back({o.signs.empty() ? QImage() : o.signs[r % o.signs.size()], o.emblems.empty() ? QImage() : o.emblems[(f.layered ? r / 2 : r) % o.emblems.size()], o.name, mark});
        }
        return out;
    }
    // The next of them is made on another thread, and put on when it is there.
    std::future<std::shared_ptr<DomeDress>> turning_;
    std::shared_ptr<DomeTurns> turnOf_;
    int turnWorn_ = 0, turnComing_ = 0;
    void turns()
    {
        if (!kept || !kept->turns || kept->turns->list.size() < 2) return;
        if (turning_.valid()) {
            if (options.shot.isEmpty() && turning_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
            auto d = turning_.get();
            if (d && turnOf_ == kept->turns) { stage.dome.take(std::move(*d)); turnWorn_ = turnComing_; say(QStringLiteral("places: turn %1 of %2, %3").arg(turnWorn_ % int(turnOf_->list.size()) + 1).arg(turnOf_->list.size()).arg(turnOf_->list[size_t(turnWorn_) % turnOf_->list.size()].name)); }
            turnOf_.reset();
        } else if (conductor.look.domePick != turnWorn_) {
            turnOf_ = kept->turns; turnComing_ = conductor.look.domePick;
            turning_ = std::async(std::launch::async, [t = turnOf_, k = size_t(turnComing_)] { return t->made(k); });
        }
    }
    // For the round pictures of the second easter egg (Discs.h): what this song has, and the covers seen since the program was started. Only in memory.
    std::mutex roundsLock_;
    Discs::Source rounds_;
    std::vector<std::pair<quint64, QImage>> seen_; // the latest first, made small
    static std::vector<QImage> marksIn(const std::vector<Logo>& logos)
    {
        std::vector<Logo> own;
        for (const Logo& l : logos) if (l.note != QLatin1String("the name, written")) own.push_back(l);
        return picturesOf(own);
    }
    void remember(const QImage& cover, const QString& artist, const QString& title, const std::vector<Logo>& logos)
    {
        if (cover.isNull() || (artist.isEmpty() && title.isEmpty() && options.pictures.isEmpty())) return; // the program's own mark
        const QImage tiny = cover.scaled(8, 8, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_Grayscale8);
        int sum = 0;
        quint64 like = 0; // the same cover in another size, or of another song of the album, is known by it
        for (int y = 0; y < 8; ++y) for (int x = 0; x < 8; ++x) sum += tiny.constScanLine(y)[x];
        for (int y = 0; y < 8; ++y) for (int x = 0; x < 8; ++x) like = like << 1 | quint64(tiny.constScanLine(y)[x] * 64 > sum);
        QImage thumb = cover.scaled(512, 512, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        const QStringList names = artist.isEmpty() ? QStringList() : peopleOf(artist, title);
        const std::lock_guard<std::mutex> hold(roundsLock_);
        std::erase_if(seen_, [&](const auto& s) { return s.first == like; });
        seen_.insert(seen_.begin(), {like, std::move(thumb)});
        if (seen_.size() > 15) seen_.resize(15);
        rounds_ = {cover, {}, marksIn(logos), title, names};
        for (size_t k = 1; k < seen_.size(); ++k) rounds_.covers.push_back(seen_[k].second);
    }
    void tellRounds() { const std::lock_guard<std::mutex> hold(roundsLock_); stage.setRounds(rounds_); }
    // Marks that came from the net while the picture is already moving.
    struct Late { std::vector<Logo> logos; Signs signs; std::shared_ptr<DomeDress> dress; std::shared_ptr<DomeTurns> turns; };
    Late lateLogos(const QString& artist, const QString& title)
    {
        Late out;
        out.logos = marksOf(artist, title);
        if (!out.logos.empty()) out.signs = makeSigns(title, artist, picturesOf(out.logos));
        if (!out.logos.empty()) {
            DressFor f;
            { const std::lock_guard<std::mutex> hold(roundsLock_); if (rounds_.title == title) rounds_.marks = marksIn(out.logos); f = dressFor_; }
            if (f.title == title && !f.cover.isNull()) { out.turns = turnsOf(f, out.logos); out.dress = out.turns->made(0); }
        }
        return out;
    }
    void useLogos(const Late& late)
    {
        if (held) { held->first.logos = late.logos; held->first.signs = late.signs; if (late.dress) { held->first.dress = late.dress; held->first.turns = late.turns; } return; }
        stage.setLogos(late.logos);
        stage.setSigns(late.signs);
        tellRounds();
        stage.nextMarks(late.logos, late.signs); // also of the larger set of particles that waits, or is being made
        if (kept) { auto k = std::make_shared<CoverData>(*kept); k->logos = late.logos; k->signs = late.signs; if (late.dress) { k->dress = late.dress; k->turns = late.turns; } kept = k; }
        if (late.dress) { stage.dome.take(*late.dress); turnWorn_ = conductor.look.domePick = 0; }
        conductor.setSigns(late.signs.list);
        conductor.setLogos(int(late.logos.size()));
        say(QStringLiteral("marks, later: %1").arg(notesOf(late.logos)));
    }
    void use(CoverData c, const QString& genre = {}, bool first = false) // first: the program's own mark, under the sand
    {
        if (c.homes.empty()) return;
        if (first) { sand.ready = true; sand.readyAge = sand.age; }
        else if (sanding()) { held = std::make_unique<std::pair<CoverData, QString>>(std::move(c), genre); return; }
        std::vector<float> homes = std::move(c.homes);
        c.homes = {};
        kept = std::make_shared<CoverData>(c);
        c.homes = std::move(homes);
        tellRounds();
        stage.dome.take(c.dress ? *c.dress : Dome::dress(c.picture, {}, 0, false, QStringLiteral("Atom Player")));
        conductor.setPalette(c.palette, c.colourful);
        conductor.setSigns(c.signs.list);
        conductor.setSubject(c.centre, c.layered ? c.reach : QVector3D(0, 1, -1), c.aspect);
        conductor.newSong(int(c.logos.size()), kindOfGenre(genre), c.layered);
        turnWorn_ = 0;
        if (!genre.trimmed().isEmpty()) say("genre: " + genre.trimmed());
        if (!c.logos.empty()) say(QStringLiteral("marks: ") + notesOf(c.logos));
        say(QStringLiteral("cover: %1; %2").arg(c.note, depth.note()));
        const int own = int(c.homes.size() / 8);
        if (own == stage.count()) {
            const bool old = stage.hasNext(); // the larger one that waits is of the song before
            stage.setCover(std::move(c));
            if (old) stage.dropNext();
            if (live && remake && (old || (own != want / 256 * 256 && !making))) { making = true; if (!perf().mode) now_ = true; remake(want); } // it was made with another number than is wanted by now
        }
        else { making = now_ = true; if (!stage.setNext(std::move(c))) { say("particles: no room on the card for so many"); making = false; want = stage.count(); if (remake) remake(want); } }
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
    double syncAge_ = 0, followAge_ = 0, newSince_ = 0; // newSince_: what sounded before that is from before the song was moved
    bool eggSeen_ = false;
    int followed_ = -1;                                 // which egg's song
    void dropAll() { leaving_ = true; keepSong(true); }
    struct Heard2 { Follow::Say say; double at = 0, kept = -1; int which = -1; };
    std::shared_ptr<Follow> follow_ = std::make_shared<Follow>();
    std::future<Heard2> hearing_;
    const float sounding_ = qEnvironmentVariableIsSet("ATOM_EAR") ? 1e-7f : 3e-4f; // what counts as sounding (tests play it all but silent)
    int syncSaid_ = 0;
    double domeWait_ = 2.5;
    bool domeSaid_ = false;
    // ---- songs that were heard before (Recall.h) ----
    Shelf shelf;
    struct Held { QString key, file; double length = 0, start = -1, saved = 0, told = -1; bool known = false, fresh = false; int to = -1; std::shared_ptr<Tune> tune; } song;
    std::future<std::vector<Part>> parting_;
    std::future<Heard2> placing_; std::shared_ptr<Follow> place_ = std::make_shared<Follow>(); double placeAge_ = 0, listenAge_ = 0;
    // What the player says, every time it is asked. changed: it went over to this song while we looked, so this is its beginning.
    void nowPlays(const QString& key, double length, double position, double wall, bool playing)
    {
        if (!panel.choices.remember || options.fake) return;
        if (key != song.key) {
            const bool seen = !song.key.isEmpty();
            forgetSong(true);
            if (length > 0 && (length < 45 || length > 1200)) return;
            song.key = key; song.length = length; song.file = shelf.fileOf(key); song.tune = std::make_shared<Tune>();
            place_ = std::make_shared<Follow>();
            if (!song.file.isEmpty() && song.tune->load(song.file) && (length <= 0 || std::abs(song.tune->length() - length) < 2.5)) {
                song.length = song.tune->length(); song.known = song.tune->known() > 0.6;
                QFile f(song.file); if (f.open(QIODevice::ReadWrite)) f.setFileTime(QDateTime::currentDateTime(), QFileDevice::FileModificationTime); // used just now (Shelf::tidy)
                if (song.known) { song.tune->finish(); parting_ = std::async(std::launch::async, [t = song.tune] { return t->parts(); }); }
                say(QStringLiteral("song: heard before, %1 of it").arg(song.tune->known(), 0, 'f', 2));
            } else if (length > 0) song.tune->begin(length); else { song = {}; song.key = key; return; } // how long it is has to be known to learn it
            if (position < 0 && seen) song.start = wall - 0.5; // a player that says nothing: it has just begun
        }
        if (!song.tune) return;
        if (!playing) { song.start = song.told = -1; song.to = -1; return; }
        if (position >= 0) {
            const double start = wall - position; song.told = start;
            if (song.start < 0 || std::abs(start - song.start) > 1.2) { song.start = start; song.to = -1; } else if (!song.known) song.start += (start - song.start) * 0.1;
        }
    }
    void forgetSong(bool keep) // it is over, or nothing is to be kept
    {
        conductor.setParts({}); conductor.songAt(-1); panel.setSong({});
        if (parting_.valid()) parting_ = {};
        if (keep) keepSong(true);
        song = {};
    }
    void keepSong(bool over)
    {
        if (!song.tune || !song.fresh || song.file.isEmpty() || song.tune->known() < (over ? 0.35 : 0.9)) return;
        song.fresh = false; song.saved = song.tune->known();
        auto copy = std::make_shared<Tune>(*song.tune);
        say(QStringLiteral("song: kept, %1 of it").arg(song.saved, 0, 'f', 2));
        auto put = [copy, file = song.file, where = shelf] { copy->save(file); where.tidy(); };
        if (leaving_) put(); else std::thread(put).detach();
    }
    int dropsSaid_ = 0, sceneSaid_ = -1;
    bool leaving_ = false, heardSome_ = false, showed_ = false; double loneFor_ = 0, sinceOn_ = 0;
    void heedSong(double dt)
    {
        panel.drums(last.kick, last.snare, last.hat);
        if (!song.tune) return;
        if (parting_.valid() && parting_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            auto p = parting_.get(); QString t;
            for (const Part& q : p) t += QStringLiteral(" %1%2%3@%4").arg(QLatin1String(q.kind == Part::Loud ? "LOUD" : q.kind == Part::Build ? "build" : q.kind == Part::Quiet ? "quiet" : "middle")).arg(q.alike >= 0 ? QString::number(q.alike) : QString()).arg(q.last ? QStringLiteral("*") : QString()).arg(q.from, 0, 'f', 1);
            say(QStringLiteral("song: its parts:") + t);
            conductor.setParts(std::move(p));
        }
        const double now = nowSeconds();
        conductor.songAt(song.known && song.start >= 0 && !conductor.egging() ? now - song.start : -1);
        if (song.known && song.start >= 0 && (conductor.drops() != dropsSaid_ || int(conductor.scene()) != sceneSaid_)) { say(QStringLiteral("song: at %1 s %2%3").arg(now - song.start, 0, 'f', 2).arg(QLatin1String(sceneName(conductor.scene()))).arg(conductor.drops() != dropsSaid_ ? ", drop" : "")); dropsSaid_ = conductor.drops(); sceneSaid_ = int(conductor.scene()); }
        panel.setSong(song.known ? Words::of("这首歌记得，按整首编排") : Words::of("第一次听这首，正在记（%1%）").arg(qRound(song.tune->known() * 20) * 5));
        if (!listening) return;
        // does the sound belong where the clock is
        if (song.known) {
            if (placing_.valid() && placing_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
                const Heard2 h = placing_.get(); // a player that says where it is is believed, but for a second or two
                if (h.say.moved && h.which == int(qHash(song.key) & 0xffffff) && (song.told < 0 || std::abs(h.at - h.say.at - song.told) < 2.5)) { song.start = h.at - h.say.at; song.to = -1; say(QStringLiteral("song: its sound says it is at %1 s").arg(h.say.at, 0, 'f', 2)); }
            }
            if ((placeAge_ += dt) > 0.4 && !placing_.valid() && last.level > sounding_ && !conductor.egging()) {
                auto h = std::make_shared<Heard>(); ear.heard(*h, Heard::kMost);
                if (now - h->at < 0.3 && h->n >= 300) { placeAge_ = 0; const double kept = song.start >= 0 ? h->at - song.start : -1; placing_ = std::async(std::launch::async, [h, kept, which = int(qHash(song.key) & 0xffffff), t = song.tune, f = place_] { return Heard2{f->hear(*t, *h, kept), h->at, kept, which}; }); }
            }
        }
        // and what is not known of it yet is written down
        if ((listenAge_ += dt) > 0.25 && song.start >= 0 && !song.known && last.level > sounding_) {
            listenAge_ = 0;
            static float band[3][100]; double at = 0, a2 = 0; const int n = ear.lows(band[0], 100, &at, 0);
            if (n == 100 && now - at < 0.3 && ear.lows(band[1], n, &a2, 1) == n && a2 == at && ear.lows(band[2], n, &a2, 2) == n && a2 == at) {
                const int end = int(std::lround((at - song.start) * 100)); int from = song.to < 0 || song.to > end || song.to < end - n ? end - std::min(n, 30) : song.to;
                for (int k = from; k < end; ++k) for (int b = 0; b < 3; ++b) song.tune->put(b, k, band[b][n - (end - k)]);
                song.tune->done(from, end); song.to = end; song.fresh = true;
                if (song.saved == 0 && end > song.length * 100 - 400) keepSong(false); // nearly over: not left to the last moment
            }
        } else if (listenAge_ > 1) song.to = -1;
    }

    void readyDome(double dt) // the places after the Sphere shows are made a little after the start, on other threads
    {
        if (sanding()) return;
        const bool now = conductor.forced() >= int(Scene::Gate) || !live;
        if ((domeWait_ -= dt) < 0 || now) stage.dome.load();
        const bool ready = stage.dome.all();
        turns();
        conductor.setDome(ready);
        if (ready && !domeSaid_) { domeSaid_ = true; say("dome: ready"); }
        if (stage.dome.tookMs > 0) { say(QStringLiteral("dome: its pictures took %1 ms").arg(stage.dome.tookMs, 0, 'f', 1)); stage.dome.tookMs = 0; }
        if (!stage.dome.error.isEmpty()) { say(stage.dome.error); stage.dome.error.clear(); }
    }
    void step(QRhiCommandBuffer* cb, QRhiRenderTarget* rt, double dt)
    {
        if (panel.notice.holds()) { stage.frame(cb, rt, conductor.look, 0, &panel); return; } // nothing moves before the warning was read
        if (!told_) { told_ = true; if (options.kind >= 0) conductor.forceKind(options.kind); if (options.music >= 0) synth.play(Kind(options.music)); conductor.orbit(0, 0, options.zoom); }
        if (conductor.kind() != kind_) { kind_ = conductor.kind(); say("music: " + conductor.heard()); }
        last = !options.levels.empty() ? remembered(dt) : options.quiet ? Features{} : listening ? ear.take() : synth.next(dt);
        // Somebody new, and nothing plays: a made-up beat shows what it does, until something sounds or the side bar was found.
        if (last.level > sounding_) heardSome_ = true;
        const bool lone = listening && live && !heardSome_ && !panel.choices.shownHow && (loneFor_ += dt) > 4;
        if (lone) { last = synth.next(dt); last.level = 1; if (loneFor_ > 9 && !showed_) { showed_ = true; conductor.drop(); } } // not the cover alone: into one of the places
        panel.notice.hint((options.hint || (live && !options.hidden && !options.settings.isEmpty())) && !panel.choices.shownHow && !panel.open() && !sand.on && (sinceOn_ += dt) > 7, !heardSome_);
        heedSong(dt);
        stepSand(dt);
        if (sanding()) { const float level = last.level; last = Features{}; last.level = level; } // nothing moves to the music under the sand
        beats += last.hit > 0;
        readyDome(dt);
        conductor.step(dt, last);
        if (conductor.egging() != eggSeen_) { eggSeen_ = !eggSeen_; say(eggSeen_ ? QStringLiteral("easter egg: begins") : QStringLiteral("easter egg: over")); }
        // The easter egg keeps to the song. Five times a second, on another thread: does the sound still belong where the clock is (Follow)? And
        // every half second, as long as it does: how many milliseconds off is it (match).
        const SongSound& sound = conductor.eggSong() == 3 ? stage.goBack().song() : conductor.eggSong() ? stage.phoenix().song(conductor.eggSong()) : stage.film();
        if (!conductor.egging() || !listening || !sound.ready()) followed_ = -1;
        else {
            if (followed_ != conductor.eggSong()) { followed_ = conductor.eggSong(); follow_->reset(); newSince_ = nowSeconds(); }
            newSince_ = std::max(newSince_, conductor.eggToldAt()); // the player says it was moved: what sounded before is old
            if (hearing_.valid() && hearing_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
                const Heard2 h = hearing_.get();
                if (h.say.moved && h.which == followed_ && h.at >= newSince_) {
                    const bool knew = conductor.eggKnows();
                    conductor.eggMoved(h.say.at, h.at);
                    newSince_ = h.at - h.say.n / 100.0;
                    say(QStringLiteral("egg: its sound says the song is at %1 s%2 (fits %3, the next best %4, from %5 s)").arg(h.say.at, 0, 'f', 2).arg(knew ? QStringLiteral(", not at %1 s").arg(h.kept, 0, 'f', 2) : QString()).arg(h.say.best, 0, 'f', 2).arg(h.say.second, 0, 'f', 2).arg(h.say.n / 100.0, 0, 'f', 1));
                }
            }
            if ((followAge_ += dt) > 0.2 && !hearing_.valid() && last.level > sounding_) {
                auto h = std::make_shared<Heard>();
                ear.heard(*h, Heard::kMost);
                const int fresh = int((h->at - newSince_ - 0.05) * 100); // hundredths
                if (nowSeconds() - h->at < 0.3 && h->n >= 160 && fresh >= 160) {
                    followAge_ = 0;
                    if (fresh < h->n) { const int n = fresh; for (auto& p : h->v) for (auto& band : p) std::copy(band + h->n - n, band + h->n, band); h->n = n; }
                    const double kept = conductor.eggKnows() ? conductor.eggSongAt(h->at) + conductor.eggOffset() : -1;
                    hearing_ = std::async(std::launch::async, [h, kept, which = followed_, song = &sound, f = follow_] { return Heard2{f->hear(*song, *h, kept), h->at, kept, which}; });
                }
            }
            static const bool clock = qEnvironmentVariableIsSet("ATOM_CLOCK"); // for checking: where the picture is, against what the pretend player writes
            if (clock) say(QStringLiteral("clock %1 %2").arg(nowSeconds(), 0, 'f', 4).arg(conductor.eggClock(), 0, 'f', 4));
            if ((syncAge_ += dt) > 0.5 && conductor.eggKnows()) {
                syncAge_ = 0;
                static float bands[3][600];
                const float* live[3] = {bands[0], bands[1], bands[2]};
                double at = 0;
                int n = ear.lows(bands[0], 600, &at);
                if (n < 600 && n >= 300) n = ear.lows(bands[0], 300, &at); // at first 3 s are enough
                if (n > 300 && at - newSince_ < n / 100.0 + 0.05) n = ear.lows(bands[0], 300, &at);
                for (int c = 1; c < 3 && n >= 300; ++c) { double a2 = 0; if (ear.lows(bands[c], n, &a2, c) != n || a2 != at) n = 0; } // the same moments
                if (n >= 300 && at - newSince_ >= n / 100.0 + 0.05 && nowSeconds() - at < 0.3) {
                    double sure = 0;
                    const double song = conductor.eggSongAt(at) + conductor.eggFar(), ahead = sound.match(live, 3, n, song, &sure);
                    conductor.eggNudge(ahead, sure);
                    if ((syncSaid_ += 1) >= 10) { syncSaid_ = 0; say(QStringLiteral("egg: song %1 s, the sound says %2%3 ms (sure %4), kept %5%6 ms").arg(song, 0, 'f', 2).arg(ahead >= 0 ? "+" : "").arg(int(std::lround(ahead * 1000))).arg(sure, 0, 'f', 2).arg(conductor.eggOffset() >= 0 ? "+" : "").arg(int(std::lround(conductor.eggOffset() * 1000)))); }
                }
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
        if (!live) stage.setDim(place() < kScenes ? Pace::dim(place(), stage.count() / 1000.f) : 1.f);
        stage.frame(cb, rt, conductor.look, float(dt), &panel);
    }
};

void weigh(const char* when) // ATOM_MEMORY: what the program holds
{
    static const bool on = qEnvironmentVariableIsSet("ATOM_MEMORY"); if (!on) return;
    PROCESS_MEMORY_COUNTERS_EX m{}; m.cb = sizeof m; GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m), sizeof m);
    say(QStringLiteral("memory: %1 MB, %2 in use  %3").arg(m.PrivateUsage >> 20).arg(m.WorkingSetSize >> 20).arg(QLatin1String(when)));
}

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
        if (!show_.options.settings.isEmpty()) show_.shelf.setFolder(QFileInfo(show_.options.settings).absolutePath() + "/songs");
        show_.panel.shelf = [this] { return show_.shelf.count(); };
        show_.panel.forget = [this] { show_.forgetSong(false); show_.shelf.clear(); say("songs: all forgotten"); };
        show_.ear.gridModel = modelPath(QStringLiteral("beat.onnx"));
        desk_.picked = [this](int what) { QTimer::singleShot(0, this, [this, what] { if (what == 1) toDesk(false); else leaveFromDesk(); }); };
        deskTimer_.setInterval(250);
        QObject::connect(&deskTimer_, &QTimer::timeout, this, [this] { deskTick(); });
    }
    // The end of the program: the wallpaper is put back, the sign beside the clock is taken away, what Pace has learned is kept. The window itself is not taken apart (see main).
    void leave()
    {
        closing_ = true;
        show_.dropAll();
        desk_.tray(false);
        desk_.detach(false);
        if (!show_.options.settings.isEmpty() && show_.live) show_.pace.save(show_.options.settings);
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
        if (m->message == WM_ENDSESSION) windowsEnds_ = m->wParam != 0; // 0: somebody stopped it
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
        show_.hurrySand();
        if (show_.panel.recording()) { recordKey(e); return; }
        // No key for each scene any more: the side bar has them all, a click on a name shows that one.
        if (show_.panel.notice.warning()) { const int k = e->key(); if (k == Qt::Key_Return || k == Qt::Key_Enter || k == Qt::Key_Space) show_.panel.notice.enter(); else if (k == Qt::Key_Escape) close(); else if (k >= Qt::Key_Left && k <= Qt::Key_Down) show_.panel.notice.key(1); return; }
        switch (e->key()) {
        case Qt::Key_0: show_.conductor.force(-1); break; // on its own again
        case Qt::Key_Space: show_.conductor.drop(); break;
        case Qt::Key_L: show_.panel.choices.guess = !show_.panel.choices.guess; show_.panel.touch(); if (show_.panel.changed) show_.panel.changed(); say(show_.panel.choices.guess ? "drums: heard and reckoned" : "drums: only heard"); break; // to compare the two while a song plays
        case Qt::Key_M: show_.options.quiet = !show_.options.quiet; break;
        // With pictures of one's own, the arrows go through them; following the music (no pictures), through the scenes.
        case Qt::Key_Right: if (show_.options.pictures.isEmpty()) nextScene(1); else nextPicture(1); break;
        case Qt::Key_Left: if (show_.options.pictures.isEmpty()) nextScene(-1); else nextPicture(-1); break;
        case Qt::Key_F: case Qt::Key_F11: setVisibility(visibility() == FullScreen ? Windowed : FullScreen); break;
        case Qt::Key_Down: case Qt::Key_Up: show_.panel.key(e->key() == Qt::Key_Down ? 1 : -1); break; // from beam to beam in the side bar
        case Qt::Key_Return: case Qt::Key_Enter: show_.panel.enter(); break;
        case Qt::Key_Tab: show_.panel.setOpen(!show_.panel.open()); break;
        case Qt::Key_Escape: if (show_.panel.open()) show_.panel.setOpen(false); else if (visibility() == FullScreen) setVisibility(Windowed); break;
        default: break;
        }
    }
    void mousePressEvent(QMouseEvent* e) override
    {
        if (e->button() == Qt::RightButton) show_.panel.pressRight(e->position());
        if (e->button() != Qt::LeftButton) return;
        show_.hurrySand();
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
    void mouseReleaseEvent(QMouseEvent* e) override { if (e->button() == Qt::LeftButton) show_.panel.release(); }
    void wheelEvent(QWheelEvent* e) override { if (show_.panel.wheel(e->position(), e->angleDelta().y())) return; show_.conductor.orbit(0, 0, float(std::pow(0.999, e->angleDelta().y()))); }

private:
    void init()
    {
        QRhiD3D11InitParams params;
        weigh("nothing yet");
        rhi_.reset(QRhi::create(QRhi::D3D11, &params)); weigh("the card");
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
        // Without an easter egg's files there is only that egg missing, not the picture.
        weigh("the stage"); if (!show_.stage.useFilm(filmFile(), false)) { say("easter egg film: " + show_.stage.error); show_.stage.error.clear(); }
        weigh("film"); if (!show_.stage.usePhoenix(phoenixFolder(), false)) { say("easter egg phoenix: " + show_.stage.error); show_.stage.error.clear(); }
        if (!show_.stage.useDome(false)) { say(show_.stage.error); show_.stage.error.clear(); }
        weigh("phoenix"); if (!show_.stage.useGoBack(goBackFolder(), false)) { say("easter egg go back: " + show_.stage.error); show_.stage.error.clear(); }
        show_.live = !qEnvironmentVariableIsSet("ATOM_FIXED"); // tests: just the particles of --count
        show_.want = show_.stage.count();
        show_.battery_ = onBattery();
        show_.size_ = pixels(hwnd);
        show_.remake = [this](int count) { remake(count); };
        show_.roomFor = [this](int count) { const qint64 room = cardRoom(static_cast<const QRhiD3D11NativeHandles*>(rhi_->nativeHandles())->dev); return room < 0 || room > qint64(count) * 144 * (show_.perf().mode ? 2 : 1); };
        weigh("go back"); show_.openPanel(rhi_.get(), chain_->pass()); weigh("side bar");
        startUpdates();
        if (!fit()) { say(chain_->error); show_.stage.error = chain_->error; return; }
        QDxgiVSyncService::instance()->registerWindow(this); // tells when the screen has shown a picture
        if (screens_.isEmpty()) watch(hwnd);
        if (show_.options.scene >= 0) show_.conductor.force(show_.options.scene);
        if (show_.panel.choices.sand && !show_.options.noSand && !desk_.on() && show_.options.scene < 0) { // the sand is there at once, its mark is made behind it
            show_.startSand();
            std::thread([this, count = show_.stage.count()] {
                SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST); // the wind waits for this one
                CoverData c = buildCover(placeholderCover(), nullptr, count, 0);
                QMetaObject::invokeMethod(this, [this, c = std::move(c)]() mutable { show_.use(std::move(c), {}, true); }, Qt::QueuedConnection);
            }).detach();
        } else show_.use(buildCover(placeholderCover(), nullptr, show_.stage.count(), 0)); // at once; the model loads behind
        std::thread([this] {
            show_.depth.open(modelPath());
            QMetaObject::invokeMethod(this, [this] { say(show_.depth.note()); ready_ = true;
                if (show_.options.pictures.isEmpty() && !show_.options.fake) followSong(); else nextPicture(1); }, Qt::QueuedConnection);
        }).detach();
        if (!show_.options.fake) { show_.listening = true; show_.ear.start(); }
        clock_.start();
        beat_.start();
    }
    // New versions of the program (Update.h).
    void startUpdates()
    {
        if (show_.options.hidden && !qEnvironmentVariableIsSet("ATOM_UPDATE")) return; // tests ask nobody
        update_ = std::make_unique<Update>(QCoreApplication::applicationDirPath());
        Panel& panel = show_.panel;
        panel.update = update_.get();
        auto obey = [this] { const Choices& c = show_.panel.choices; update_->skip = c.updateSkip; update_->setMode(Update::Mode(update_->own() ? std::min(c.updates, 1) : c.updates)); };
        obey();
        update_->last = panel.choices.updateLast;
        update_->changed = [this] {
            Choices& c = show_.panel.choices;
            const bool other = c.updateSkip != update_->skip || c.updateLast != update_->last;
            c.updateSkip = update_->skip;
            c.updateLast = update_->last;
            if (other && !show_.options.settings.isEmpty()) c.save(show_.options.settings);
            show_.panel.touch();
            static const char* const names[] = {"nothing known", "asking", "this is the newest", "found", "fetching", "ready", "put in place", "failed"};
            if (update_->state() != Update::Fetching || update_->part() % 25 == 0) say(QStringLiteral("update: %1 %2 %3").arg(QLatin1String(names[update_->state()]), update_->offer().version, update_->state() == Update::Failed ? update_->error() : QString()));
        };
        auto before = panel.changed;
        panel.changed = [before, obey] { if (before) before(); obey(); };
        panel.wish = [this](int what) {
            QString why;
            switch (what) {
            case Panel::Ask: update_->check(true); break;
            case Panel::Get: update_->fetch(true); break;
            case Panel::Put: if (update_->install(&why)) again(); break;
            case Panel::Back: if (update_->goBack(&why)) { update_->changed(); again(); } break;
            case Panel::Leave: update_->skip = update_->offer().version; update_->changed(); break;
            case Panel::Again: update_->skip.clear(); update_->changed(); break;
            case Panel::Page: if (!show_.options.hidden) QDesktopServices::openUrl(QUrl(QStringLiteral("https://github.com/Davizcbia/atom-player/releases"))); break;
            }
            if (!why.isEmpty()) { say("update: " + why); update_->told(why); }
        };
        say(QStringLiteral("update: version %1, %2").arg(Update::version(), update_->own() ? QStringLiteral("built by somebody") : QStringLiteral("a release")));
        update_->begin();
        QTimer::singleShot(qEnvironmentVariableIsSet("ATOM_UPDATE") ? 500 : 30000, this, [this] { if (update_) update_->tick(); }); // not while everything starts
        if (qEnvironmentVariableIsSet("ATOM_UPDATE")) { // tests: ATOM_UPDATE_DO=1,2 presses these (Panel::Wish) after 4 s, one every 3 s
            int at = 4000;
            for (const QString& one : qEnvironmentVariable("ATOM_UPDATE_DO").split(',', Qt::SkipEmptyParts)) { QTimer::singleShot(at, this, [this, w = one.toInt()] { say(QStringLiteral("update: pressed %1").arg(w)); show_.panel.wish(w); }); at += 3000; }
            qunsetenv("ATOM_UPDATE_DO"); // not again after starting again
        }
        updateTimer_.setInterval(3600 * 1000);
        QObject::connect(&updateTimer_, &QTimer::timeout, this, [this] { if (update_) update_->tick(); });
        updateTimer_.start();
        QObject::connect(qGuiApp, &QGuiApplication::commitDataRequest, this, [this] { windowsEnds_ = true; }, Qt::DirectConnection);
        QObject::connect(qGuiApp, &QCoreApplication::aboutToQuit, this, [this] { if (update_) { say("update: the program ends"); update_->leave(windowsEnds_); } });
    }
    // The program once more, from the files that are there now.
    void again()
    {
        QStringList args = QCoreApplication::arguments().mid(1);
        say("update: starting again");
        QProcess::startDetached(QCoreApplication::applicationFilePath(), args, QCoreApplication::applicationDirPath());
        closing_ = true;
        QCoreApplication::quit();
    }
    // The cover that is shown once more, with another number of particles; the picture goes on meanwhile.
    void remake(int count)
    {
        if (!show_.kept) { show_.making = false; return; }
        std::thread([this, count, was = show_.kept, seed = ++show_.covers] {
            QElapsedTimer took;
            took.start();
            const bool own = was->picture.isNull();
            CoverData c = buildCover(own ? placeholderCover() : was->picture, own ? nullptr : &show_.depth, count, seed);
            c.logos = was->logos; c.signs = was->signs; c.picture = was->picture; c.dress = was->dress; c.turns = was->turns;
            say(QStringLiteral("particles: %1 thousand made in %2 ms").arg(count / 1000).arg(took.elapsed()));
            QMetaObject::invokeMethod(this, [this, count, was, c = std::move(c)]() mutable {
                if (show_.want != count) return;                             // changed its mind meanwhile
                if (show_.kept != was) { remake(count); return; }            // another song came
                if (count / 256 * 256 == show_.stage.count()) { show_.stage.setCover(std::move(c)); show_.making = false; return; } // there was no room for more
                if (!show_.stage.setNext(std::move(c))) { say("particles: no room on the card"); show_.making = false; show_.want = show_.stage.count(); }
            }, Qt::QueuedConnection);
        }).detach();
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
        if (size != drawn_) {
            drawn_ = size;
            sized_ = 0;
            show_.stage.resize(size);
            show_.conductor.setAspect(float(size.width()) / std::max(1, size.height()));
            show_.size_ = size;
            show_.perform();
        }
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
        show_.perform();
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
                    QMetaObject::invokeMethod(this, [this, at = s.position, wall, len = s.length] { if (show_.conductor.egging() || show_.conductor.eggWaits()) show_.conductor.egg(true, at, false, wall, len); }, Qt::QueuedConnection);
                    continue;
                }
                if (!s.playing && !s.title.isEmpty()) QMetaObject::invokeMethod(this, [this, key = s.key(), len = s.length, wall] { if (key == show_.song.key) show_.nowPlays(key, len, -1, wall, false); }, Qt::QueuedConnection);
                if (s.title.isEmpty() || (!s.playing && !shown.isEmpty())) continue; // paused: what is shown stays (two players open: not over to the other one's song and back)
                if (s.artist.isEmpty() && !s.playing) continue;                      // "Not Playing"
                if (s.key() != name) { name = s.key(); seen.clear(); since.restart(); }
                if (s.artist.contains(QStringLiteral("illenium"), Qt::CaseInsensitive)) QMetaObject::invokeMethod(this, [this] { show_.stage.expectFilm(); }, Qt::QueuedConnection); // the first egg may come: its planet is made ready
                if (const int which = eggOf(s); which >= 0 || eggOn >= 0) { // the easter egg: on while that song plays, with where it is
                    eggOn = which;
                    QMetaObject::invokeMethod(this, [this, which, egg = which >= 0, at = s.position, playing = s.playing, wall, len = s.length] { if (show_.options.pictures.isEmpty() && !show_.options.fake) { if (egg) show_.conductor.eggSong(which); if (egg && !show_.conductor.egging() && !show_.conductor.eggWaits()) say(QStringLiteral("easter egg: %2, at %1 s").arg(at, 0, 'f', 1).arg(QLatin1String(eggName(which)))); show_.conductor.egg(egg, at, playing, wall, len); } }, Qt::QueuedConnection);
                }
                QMetaObject::invokeMethod(this, [this, key = s.key(), len = s.length, at = s.position, wall, playing = s.playing] { if (show_.options.pictures.isEmpty()) show_.nowPlays(key, len, at, wall, playing); }, Qt::QueuedConnection);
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
                QMetaObject::invokeMethod(this, [this, c = std::move(c), s]() mutable {
                    if (!show_.options.pictures.isEmpty()) return;
                    show_.use(std::move(c), s.genre);
                }, Qt::QueuedConnection);
                if (fresh) askLater(s.artist, s.title, song);
            }
        }).detach();
    }
    void nextPicture(int by)
    {
        if (!ready_ || busy_) return;
        const QStringList& list = show_.options.pictures;
        QString path; // empty: the program's own mark
        if (list.isEmpty()) { if (show_.picture == 0) return; show_.picture = 0; }
        else { show_.picture = int((show_.picture + by + list.size()) % list.size()); path = list[show_.picture]; }
        busy_ = true;
        show_.sinceSwap = 0;
        std::thread([this, path] {
            const QImage img = path.isEmpty() ? placeholderCover() : readPicture(path);
            CoverData c = img.isNull() ? CoverData{} : show_.make(img, show_.options.artist, show_.options.title);
            askLater(show_.options.artist, show_.options.title, ++song_);
            QMetaObject::invokeMethod(this, [this, c = std::move(c), path]() mutable {
                busy_ = false;
                if (c.homes.empty()) say("cannot read " + path); else show_.use(std::move(c));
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
        const auto* card = static_cast<const QRhiD3D11NativeHandles*>(rhi_->nativeHandles());
        work_.begin(card->dev, card->context);
        QRhiCommandBuffer* cb = nullptr;
        if (rhi_->beginOffscreenFrame(&cb) != QRhi::FrameOpSuccess) { later(50); return; }
        const double took = clock_.nsecsElapsed() / 1e9, dt = std::min(0.05, took);
        clock_.start();
        const Choices::Perf perf = show_.perf();
        // 流畅优先: every picture of the screen, every second one ... In silence at most 60 a second.
        int every = 1;
        if (perf.mode) {
            every = std::max(1, int(std::lround(show_.display.hz / show_.rate())));
            if (idle_ > 4) every = std::max(every, int(std::ceil(show_.display.hz / 61)));
        }
        if ((power_ += dt) > 2) {
            power_ = 0;
            if (const bool now = onBattery(); now != show_.battery_) { say(now ? "power: on battery" : "power: plugged in"); show_.battery_ = now; show_.panel.choices.awayByHand = false; show_.panel.touch(); show_.perform(); }
            if (!show_.options.settings.isEmpty() && (kept_ += 2) > 60) { kept_ = 0; show_.pace.save(show_.options.settings); }
        }
        sized_ += dt;
        {
            Panel::Now n;
            n.scene = int(show_.conductor.scene()); n.forced = show_.conductor.forced(); n.fps = fpsNow_;
            n.thousands = int(show_.active_); n.smooth = perf.mode ? show_.pace.smooth() : 0; n.sharp = perf.mode ? show_.pace.sharp() : perf.sharp;
            n.hz = show_.display.hz; n.battery = battery_; n.onIt = show_.onIt(); n.saving = show_.saving();
            n.lowered = perf.mode && show_.pace.lowered(); n.solid = perf.mode && show_.pace.smooth() < (perf.smooth ? perf.smooth : show_.smoothMost(perf.sharp)); n.slow = slow_;
            show_.tellPanel(n);
        }
        static const double cost = std::max(1.0, qEnvironmentVariable("ATOM_COST", "1").toDouble()); // tests: as if the card were so many times slower
        const double worked = work_.take() * cost;
        show_.keepPace(dt, worked, idle_ > 0.5 || show_.sand.on || show_.conductor.leaving() || show_.panel.dragging() || sized_ < 1);
        show_.panel.step(dt, QSizeF(size()), devicePixelRatio());
        if (!show_.options.clicks.isEmpty() && allFrames_ % 60 == 59) { const QPointF at = show_.options.clicks.takeFirst(); say(QStringLiteral("click %1,%2: %3").arg(at.x()).arg(at.y()).arg(show_.panel.press(at) ? "panel" : "picture")); show_.panel.release(); }
        static const bool steps = qgetenv("ATOM_PROBE") == "2"; if (steps) Probe::at(rhi_.get(), cb, nullptr);
        show_.step(cb, chain_->target(), dt);
        if (steps) Probe::at(rhi_.get(), cb, "last");
        rhi_->endOffscreenFrame();
        work_.end();
        chain_->present(every <= 4 ? every : 1);
        if (allFrames_ == 0) say(QStringLiteral("start: the first picture after %1 ms").arg(sinceBegin()));
        if (show_.sand.on) { if (allFrames_ && took > slowest_) { slowest_ = took; slowAt_ = show_.sand.age; } }
        else if (slowest_ > 0) { say(QStringLiteral("start: done after %1 ms, %2 pictures, the slowest %3 ms (at %4 s)").arg(sinceBegin()).arg(allFrames_).arg(slowest_ * 1000, 0, 'f', 1).arg(slowAt_, 0, 'f', 2)); slowest_ = 0; }
        show_.sinceSwap += dt;
        if (show_.options.swap > 0 && show_.sinceSwap > show_.options.swap && show_.options.pictures.size() > 1) nextPicture(1);
if (static double w = 0; (w += took) > 0.5) { w = 0; weigh(""); }
        ++frames_; ++allFrames_; total_ += dt; if (Probe::on()) { ++fiveMany_; fiveLong_ = std::max(fiveLong_, dt); if (dt > .0063) ++fiveLate_; if ((five_ += dt) > 5) { say(QStringLiteral("five: %1 a second, longest %2 ms, %3 late, %4").arg(fiveMany_ / five_, 0, 'f', 1).arg(fiveLong_ * 1000, 0, 'f', 1).arg(fiveLate_).arg(show_.pace.note())); five_ = fiveLong_ = 0; fiveMany_ = fiveLate_ = 0; if (qgetenv("ATOM_PROBE") == "2") say("five:   " + Probe::tell()); } } // tests
        if (show_.options.exitAfter > 0 && total_ > show_.options.exitAfter) { say(QStringLiteral("window: %1 frames in %2 s, %3x%4").arg(allFrames_).arg(total_, 0, 'f', 1).arg(chain_->size().width()).arg(chain_->size().height())); QCoreApplication::quit(); return; }
        if ((titleTime_ += dt) > 0.5) {
            fpsNow_ = qRound(frames_ / titleTime_);
            setTitle(QStringLiteral("Atom Player  ·  %1%2  ·  %3 fps  ·  %4k particles").arg(show_.conductor.egging() ? QString::fromLatin1(eggName(show_.conductor.eggSong())) : QLatin1String(sceneName(show_.conductor.scene())),
                     show_.conductor.dark() ? " (dark)" : "").arg(qRound(frames_ / titleTime_)).arg(int(show_.active_)));
            // 画面优先: is the rate what was asked for?
            const double goal = perf.fps > 0 ? std::min(double(perf.fps), show_.display.hz) : show_.display.hz;
            behind_ = perf.mode || idle_ > 0.5 ? 0 : fpsNow_ < goal * 0.9 ? behind_ + titleTime_ : std::max(0.0, behind_ - 2 * titleTime_);
            behind_ = std::min(behind_, 6.0);
            slow_ = behind_ > (slow_ ? 1 : 3);
            frames_ = 0; titleTime_ = 0;
        }
        // Nothing to hear: 60 pictures a second are enough. Nothing means silence (paused, between two songs, no music program),
        // about -70 dB: not a quiet part of a song. That was measured against the loudest of late, so a soft intro after a loud
        // song, or a long quiet bridge, dropped to 60 while the music went on (2026-12-20).
        if (show_.listening) if (const QString now = show_.ear.state(); now != heardFrom_) { heardFrom_ = now; say(QStringLiteral("ear: ") + now); }
        idle_ = show_.last.level > show_.sounding_ ? 0 : idle_ + dt; // 3e-4
        int cloaked = 0; // on another desktop: nobody sees it
        if (allFrames_ % 30 == 0 && !unseen_ && SUCCEEDED(DwmGetWindowAttribute(HWND(winId()), DWMWA_CLOAKED, &cloaked, sizeof cloaked)) && cloaked) { later(250); due_ = 0; return; }
        const int most = perf.fps, cap = perf.mode ? (every > 4 ? qRound(show_.display.hz / every) : 0) : idle_ <= 4 ? most : most > 0 ? std::min(most, 60) : 60;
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
                desk_.tray(true, key.isEmpty() ? Words::of("Atom Player 壁纸：点这里回到窗口") : Words::of("Atom Player 壁纸：点这里或按 %1 回到窗口").arg(key));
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
            else { show_.panel.setKeyNote(k, Words::of("%1 被别的程序占用了，换一个吧。").arg(h.name)); say(what + h.name + " is taken"); }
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
        if (!(mods & 11)) { show_.panel.setKeyNote(show_.panel.recordingFor(), Words::of("要带 Ctrl、Alt 或 Win。")); return; }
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
        if (!show_.options.settings.isEmpty() && show_.live) show_.pace.save(show_.options.settings);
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
    CardClock work_;
    double power_ = 0, kept_ = 0, sized_ = 0, behind_ = 0; // since the last look at the battery, since what was learned was written down, since the window's size changed; too slow for so long
    bool slow_ = false, battery_ = hasBattery();
    Show show_;
    Icon icon_;
    QElapsedTimer clock_, beat_;
    qint64 due_ = 0;
    int fpsNow_ = 0;
    double slowest_ = 0, slowAt_ = 0;
    QPointF last_;
    bool mine_ = false, ready_ = false, busy_ = false, unseen_ = false;
    int frames_ = 0, allFrames_ = 0; double five_ = 0, fiveLong_ = 0; int fiveMany_ = 0, fiveLate_ = 0;
    double total_ = 0;
    double titleTime_ = 0, idle_ = 0;
    QString heardFrom_;
    bool slowed_ = false;
    bool waiting_ = false;
    Desk desk_;
    std::unique_ptr<Update> update_;
    QTimer updateTimer_;
    bool windowsEnds_ = false;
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
    if (!show->stage.useFilm(filmFile(), true)) { say("easter egg film: " + show->stage.error); show->stage.error.clear(); }
    if (!show->stage.usePhoenix(phoenixFolder(), true)) { say("easter egg phoenix: " + show->stage.error); show->stage.error.clear(); }
    if (!show->stage.useDome(true)) { say(show->stage.error); show->stage.error.clear(); }
    if (!show->stage.useGoBack(goBackFolder(), true)) { say("easter egg go back: " + show->stage.error); show->stage.error.clear(); }
    show->stage.resize(o.size);
    show->conductor.setAspect(float(o.size.width()) / std::max(1, o.size.height()));
    if (!show->stage.error.isEmpty()) { say(show->stage.error); return 3; }
    show->battery_ = onBattery();
    show->openPanel(rhi.get(), pass.get());
    std::unique_ptr<Update> update; // tests: the side bar's page about new versions, as the pretended release makes it
    if (qEnvironmentVariableIsSet("ATOM_UPDATE")) {
        update = std::make_unique<Update>(QCoreApplication::applicationDirPath());
        update->mode = Update::Mode(show->panel.choices.updates);
        update->skip = show->panel.choices.updateSkip;
        show->panel.update = update.get();
        update->check(true);
        QEventLoop wait;
        QTimer::singleShot(2500, &wait, &QEventLoop::quit);
        wait.exec();
    }
    show->depth.open(modelPath());
    say(show->depth.note());
    if (o.scene >= 0) show->conductor.force(o.scene);
    std::vector<CoverData> covers;
    int eggWhich = -1;
    double eggAt = -1; // the song that plays is the easter egg's, this far into it
    if (o.pictures.isEmpty() && !o.fake) {
        std::thread([&] { winrtReady(); const Song s = currentSong(); if (o.egg <= 0 && (eggWhich = eggOf(s)) >= 0) { eggAt = std::max(s.position, 0.0); say(QStringLiteral("easter egg: %1 - %2, at %3 s").arg(s.title, s.artist).arg(s.position, 0, 'f', 1)); } QImage img = coverOf(s); if (img.isNull() && !s.artist.isEmpty()) img = writtenCover(s.title, s.artist); say(QStringLiteral("song: %1 - %2, cover %3x%4").arg(s.title, s.artist).arg(img.width()).arg(img.height())); if (!img.isNull()) covers.push_back(show->make(img, s.artist, s.title)); }).join();
    }
    std::vector<float> sound;
    size_t heardTo = 0;
    if (!o.hear.isEmpty()) {
        QFile f(o.hear);
        if (!f.open(QIODevice::ReadOnly)) { say("no " + o.hear); return 3; }
        const QByteArray b = f.readAll();
        sound.resize(size_t(b.size()) / 4);
        std::memcpy(sound.data(), b.constData(), sound.size() * 4);
        show->listening = true;
    }
    if (o.live) { show->listening = true; show->ear.start(); }
    if (covers.empty() && o.pictures.isEmpty()) covers.push_back(show->make(placeholderCover()));
    for (const QString& p : o.pictures) { const QImage img = readPicture(p); if (!img.isNull()) covers.push_back(show->make(img, o.artist, o.title)); else say("cannot read " + p); }
    if (covers.empty()) return 4;
    if (o.sand) { // the mark after 0.35 s, then what was given as if a song were playing
        show->startSand();
        for (int k = 0; k < 21; ++k) { QRhiCommandBuffer* cb = nullptr; if (rhi->beginOffscreenFrame(&cb) != QRhi::FrameOpSuccess) return 5; show->step(cb, rt.get(), 1 / 60.0); rhi->endOffscreenFrame(); }
        show->use(buildCover(placeholderCover(), nullptr, show->stage.count(), 0), {}, true);
        if (!o.pictures.isEmpty()) show->use(covers[0]);
    } else show->use(covers[0]);
    if (o.phoenix) { show->conductor.eggSong(o.eggSong ? o.eggSong : 1); show->conductor.eggTest(o.egg); }
    else if (o.egg > 0) show->conductor.eggTest(o.egg);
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
                Probe::at(rhi.get(), cb, nullptr);
                show->step(cb, rt.get(), 1 / 60.0);
                Probe::at(rhi.get(), cb, "last");
                rhi->endOffscreenFrame();
            }
            rhi->finish();
        };
        if (o.bench.first() == QLatin1String("egg")) { // --bench egg --phoenix (or --egg 640) --times ...: the easter egg at these seconds
            for (double t : o.times) {
                show->conductor.eggTest(t);
                run(Probe::on() ? 20 : 240);
                double best = 1e9;
                for (int again = 0; again < 3; ++again) { show->conductor.eggTest(t); QElapsedTimer c; c.start(); const int n = Probe::on() ? 15 : 120; run(n); best = std::min(best, c.nsecsElapsed() / 1e6 / n); }
                if (Probe::on()) say(QStringLiteral("%1 s: ").arg(t) + Probe::tell());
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
        if (o.phoenix) { // it can be drawn from any second on: straight there (--times are the recording's seconds)
            for (int k = frames ? 0 : 60; k > 0; --k) { QRhiCommandBuffer* cb = nullptr; if (rhi->beginOffscreenFrame(&cb) != QRhi::FrameOpSuccess) return 5; show->step(cb, rt.get(), dt); rhi->endOffscreenFrame(); }
            t = *todo.begin() - 2.5 * dt;
            show->conductor.eggTest(t);
        }
        while (true) {
            if (o.live) { // at the music's own pace
                while (pace.nsecsElapsed() < 8000000) Sleep(1);
                dt = std::min(0.05, pace.nsecsElapsed() / 1e9);
                pace.restart();
                if (const QString now = show->ear.state(); now != heard) { heard = now; say(QStringLiteral("%1 s: %2").arg(t, 0, 'f', 1).arg(heard)); }
            }
            want = *todo.begin();
            const bool last = t + dt >= want;
            { Panel::Now n; n.scene = int(show->conductor.scene()); n.forced = show->conductor.forced(); n.fps = 240; n.hz = show->display.hz; n.battery = hasBattery(); n.onIt = show->onIt(); n.saving = show->saving(); const Choices::Perf p = show->perf(); n.thousands = p.mode ? 1080 : p.many; n.sharp = p.sharp; show->tellPanel(n); }
            if (!o.mouse.isEmpty()) {
                int k = 0;
                while (k + 1 < o.mouse.size() && o.mouse[k + 1][0] <= t) ++k;
                const auto &a = o.mouse[k], &b = o.mouse[std::min(k + 1, int(o.mouse.size()) - 1)];
                double f = b[0] > a[0] ? std::clamp((t - a[0]) / (b[0] - a[0]), 0.0, 1.0) : 0;
                f = f * f * (3 - 2 * f);
                show->panel.move(QPointF(a[1] + (b[1] - a[1]) * f, a[2] + (b[2] - a[2]) * f));
            }
            if (o.point.x() >= 0) { show->panel.move(o.point); if (frames == 40) show->panel.wheel(o.point, o.wheel); }
            show->panel.step(dt, QSizeF(o.size) / o.ratio, o.ratio);
            if (o.grow && frames == 60) { CoverData c = buildCover(covers[at].picture.isNull() ? placeholderCover() : covers[at].picture, &show->depth, o.grow, 5); c.picture = covers[at].picture; c.logos = covers[at].logos; c.signs = covers[at].signs; show->stage.setNext(std::move(c)); }
            if (show->stage.nextReady()) { say(QStringLiteral("grown after %1 pictures").arg(frames - 60)); show->stage.takeNext(); }
            if (!show->options.clicks.isEmpty() && frames % 30 == 29) { if (const QPointF c = show->options.clicks.takeFirst(); c.x() >= 0) { show->panel.press(c); show->panel.release(); } }
            if (!sound.empty()) { // what sounded during this picture
                const size_t to = std::min(sound.size(), size_t((t + dt) * 48000));
                if (to > heardTo) show->ear.test(sound.data() + heardTo, int(to - heardTo), double(heardTo) / 48000);
                heardTo = std::max(heardTo, to);
            }
            QRhiCommandBuffer* cb = nullptr;
            if (rhi->beginOffscreenFrame(&cb) != QRhi::FrameOpSuccess) return 5;
            show->step(cb, rt.get(), dt);
            if (last) { QRhiResourceUpdateBatch* u = rhi->nextResourceUpdateBatch(); u->readBackTexture({tex.get()}, &got); cb->resourceUpdate(u); }
            rhi->endOffscreenFrame();
            t += dt; sinceSwap += dt; ++frames;
            if (o.live || !o.levels.empty() || !sound.empty()) { // how the levels went, to tune by (numbers only)
                const Features& f = show->last;
                low += f.bass; mid += f.mid; high += f.high; loud += f.loud; hit = std::max(hit, double(f.hit)); ++n;
                if (o.live && (f.hit > 0 || f.kick > 0 || f.snare > 0)) say(QStringLiteral("* %1 hit %2%3 kick %4 snare %5 bpm %6 sure %7").arg(t, 0, 'f', 3).arg(f.hit, 0, 'f', 2).arg(f.onBeat ? " on" : "").arg(f.kick, 0, 'f', 2).arg(f.snare, 0, 'f', 2).arg(f.bpm, 0, 'f', 1).arg(f.sure, 0, 'f', 2));
                if (const bool builds = show->conductor.look.build > 0.25f; builds != building) { building = builds; say(QStringLiteral("%1 %2").arg(t, 0, 'f', 2).arg(QLatin1String(builds ? "BUILD" : "build over"))); }
                const int drops = show->conductor.drops();
                if (drops > dropsSeen && !last) { dropsSeen = drops; say(QStringLiteral("%1 DROP").arg(t, 0, 'f', 2)); if (sound.empty()) for (double d : {0.12, 0.5, 1.6}) todo.insert(t + d); }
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
        if (o.shot == "-") say(QStringLiteral("beat %1").arg(show->conductor.look.beatAt, 0, 'f', 4));
        if (o.shot == "-") { // straight out as raw 8-bit RGBA, one picture after another (for a video, without filling the disk)
            for (int y = 0; y < img.height(); ++y) if (std::fwrite(img.constScanLine(y), 4, size_t(img.width()), stdout) != size_t(img.width())) return 6;
            continue;
        }
        const double S = show->conductor.eggTime();
        const QString name = QStringLiteral("%1/t%2-%3.png").arg(o.shot).arg(qRound((o.phoenix ? want + 100 : want) * 100), 6, 10, QChar('0')).arg(show->conductor.egging() ? QStringLiteral("egg%1m%2").arg(int(S) / 60).arg(S - 60 * (int(S) / 60), 4, 'f', 1, QChar('0')) : QLatin1String(sceneName(show->conductor.scene())));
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
int partsTest(const Options& o)
{
    QFile f(o.parts); if (!f.open(QIODevice::ReadOnly)) return 3;
    const QByteArray b = f.readAll(); const float* x = reinterpret_cast<const float*>(b.constData()); const qint64 N = b.size() / 4;
    Tune t; t.begin(double(N) / 48000); Ear ear; static float band[3][100]; int to = 0;
    for (qint64 s = 0; s + 12000 <= N; s += 12000) {
        ear.test(x + s, 12000, double(s) / 48000); double at = 0; for (int k = 0; k < 3; ++k) ear.lows(band[k], 50, &at, k);
        const int end = int(std::lround(at * 100)), n = std::min(50, end); for (int k = std::max(to, end - n); k < end; ++k) for (int c = 0; c < 3; ++c) t.put(c, k, band[c][50 - (end - k)]);
        t.done(to, end); to = end;
    }
    const QString file = o.parts + ".tune"; QElapsedTimer took; took.start(); t.save(file); Tune back; const bool ok = back.load(file); back.finish();
    say(QStringLiteral("parts: %1 s, known %2, kept in %3 bytes%4").arg(double(N) / 48000, 0, 'f', 1).arg(back.known(), 0, 'f', 2).arg(QFileInfo(file).size()).arg(ok ? "" : ", NOT READ BACK"));
    for (const Part& p : back.parts()) say(QStringLiteral("  %1 .. %2  %3%4%5  %6").arg(p.from, 7, 'f', 2).arg(p.to, 7, 'f', 2).arg(QLatin1String(p.kind == Part::Loud ? "LOUD" : p.kind == Part::Build ? "build" : p.kind == Part::Quiet ? "quiet" : "middle")).arg(p.alike >= 0 ? QString::number(p.alike) : QString()).arg(p.last ? "*" : "").arg(p.strong, 0, 'f', 2));
    QFile::remove(file);
    return 0;
}

int syncTest(const Options& o)
{
    QFile f(o.sync);
    if (!f.open(QIODevice::ReadOnly)) { say("no " + o.sync); return 3; }
    const QByteArray b = f.readAll();
    const float* x = reinterpret_cast<const float*>(b.constData());
    const qint64 N = b.size() / 4;
    SongSound film;
    if (o.eggSong) { if (!film.read(o.eggSong == 3 ? goBackFolder() + QStringLiteral("/song.bin") : phoenixFolder() + QStringLiteral("/song%1.bin").arg(o.eggSong))) { say("no sound file"); return 4; } }
    else { Film whole; if (!whole.load(filmFile())) { say("film: " + whole.error); return 4; } film = whole; }
    if (o.syncJumps > 0) { // played in pieces, as somebody who skips about; some with a gap of silence, as a player that has to load
        auto ear = std::make_unique<Ear>();
        static Heard h;
        std::srand(7);
        auto any = [](double a, double b) { return a + (b - a) * std::rand() / RAND_MAX; };
        const double whole = double(N) / 48000;
        double wall = 0, kept = o.syncLie, song = 0; // kept: the clock's place less the moment
        Follow follow;
        std::vector<double> took;
        int lost = 0, wrong = 0;
        QElapsedTimer cost; qint64 most = 0, all = 0; int asked = 0;
        for (int j = 0; j <= o.syncJumps; ++j) {
            const double to = j ? any(0, whole - 25) : 0, gap = j && j % 2 ? any(0.1, 0.9) : 0, len = any(14, 22);
            if (j) song = to;
            const double jumped = wall;
            double found = j ? -1 : 0;
            std::vector<float> none(4800, 0.f);
            for (double g = 0; g < gap; g += 0.1) { ear->test(none.data(), 4800, wall); wall += 0.1; }
            QString line;
            for (double t = 0; t < len; t += 0.2) {
                ear->test(x + qint64(song * 48000), 9600, wall);
                song += 0.2; wall += 0.2;
                if (ear->heard(h, 600) < 160) continue;
                const double at = h.at;
                cost.start();
                const auto s = follow.hear(film, h, j || t > 3 ? kept + at : -1);
                const qint64 us = cost.nsecsElapsed() / 1000; most = std::max(most, us); all += us; ++asked;
                if (s.moved) { kept = s.at - at; const double off = kept + wall - song; line += QStringLiteral(" [%1 s: %2 (off %3 ms) n %4 best %5 second %6 here %7]").arg(wall - jumped, 0, 'f', 1).arg(s.at, 0, 'f', 2).arg(int(std::lround(off * 1000))).arg(s.n).arg(s.best, 0, 'f', 2).arg(s.second, 0, 'f', 2).arg(s.here, 0, 'f', 2); if (std::abs(off) > 0.1) ++wrong; }
                if (found < 0 && std::abs(kept + wall - song) < 0.1) found = wall - jumped;
            }
            if (j) { if (found < 0) ++lost; else took.push_back(found); }
            say(QStringLiteral("to %1, gap %2: %3%4").arg(to, 0, 'f', 1).arg(gap, 0, 'f', 1).arg(found < 0 ? QStringLiteral("NOT FOUND") : QStringLiteral("%1 s").arg(found, 0, 'f', 1)).arg(line));
        }
        std::sort(took.begin(), took.end());
        if (!took.empty()) say(QStringLiteral("jumps: %1 found, half within %2 s, nine in ten within %3 s, the last after %4 s; %5 not in 14-22 s; %6 times put to a wrong place; %7 ms each, %8 at most").arg(took.size()).arg(took[took.size() / 2], 0, 'f', 1).arg(took[took.size() * 9 / 10], 0, 'f', 1).arg(took.back(), 0, 'f', 1).arg(lost).arg(wrong).arg(all / 1000.0 / asked, 0, 'f', 1).arg(most / 1000.0, 0, 'f', 1));
        return 0;
    }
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

// Before the process ends: every thread of it gets its turn at once. The graphics driver has some that count for little; while other programs used up all processors these got none, and the
// ended process stayed with all its memory, for more than half a minute.
static void hurryThreads()
{
    const HANDLE all = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (all == INVALID_HANDLE_VALUE) return;
    THREADENTRY32 t{};
    t.dwSize = sizeof t;
    for (BOOL ok = Thread32First(all, &t); ok; ok = Thread32Next(all, &t))
        if (t.th32OwnerProcessID == GetCurrentProcessId())
            if (const HANDLE h = OpenThread(THREAD_SET_INFORMATION, FALSE, t.th32ThreadID)) { SetThreadPriority(h, THREAD_PRIORITY_HIGHEST); CloseHandle(h); }
    CloseHandle(all);
}

int main(int argc, char** argv)
{
    QGuiApplication app(argc, argv);
    const Options o = parse(app.arguments());
    if (!o.unknown.isEmpty()) { say("unknown option " + o.unknown); return 2; }
    if (!o.shot.isEmpty() || !o.bench.isEmpty()) return shoot(o); // timing never opens a window either
    if (!o.parts.isEmpty()) return partsTest(o);
    if (!o.sync.isEmpty()) return syncTest(o);
    Window& w = *new Window(o);
    w.start();
    if (o.exitAfter > 0) QTimer::singleShot(int((o.exitAfter + 15) * 1000), &app, [] { say("window: never drawn"); QCoreApplication::exit(6); });
    const int code = app.exec();
    // Threads may still be working out a cover's depth, for some seconds. They use the window: taking it apart under them crashed the program now and then as it ended, and waiting for the
    // network's own threads could hang it. So what has to be done is done, and then the process ends at once.
    w.leave();
    std::fflush(nullptr);
    hurryThreads();
    TerminateProcess(GetCurrentProcess(), UINT(code));
    return code;
}
