#include "Update.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QUrl>
#include <windows.h>
#include <io.h>
#include <tlhelp32.h>
#include <vector>

namespace {
constexpr char kFrom[] = "https://github.com/Davizcbia/atom-player/releases/latest/download/";
constexpr char kPages[] = "https://github.com/Davizcbia/atom-player/releases";
constexpr qint64 kMostPackage = 400ll << 20, kMostFile = 300ll << 20;
constexpr char kMagic[] = "ATOMUPD1";

QString shaOf(const QString& file)
{
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) return {};
    QCryptographicHash h(QCryptographicHash::Sha256);
    return h.addData(&f) ? QString::fromLatin1(h.result().toHex()) : QString();
}
// Where a file of a package may go: under the program's folder, and never onto what is the person's own.
bool allowed(const QString& p)
{
    static const QRegularExpression plain(QStringLiteral("^[A-Za-z0-9_][A-Za-z0-9_. +-]*(/[A-Za-z0-9_][A-Za-z0-9_. +-]*)*$"));
    if (p.size() > 200 || !plain.match(p).hasMatch() || p.contains(QLatin1String(".."))) return false;
    for (const QString& one : p.split('/')) if (one.endsWith('.') || one.endsWith(' ')) return false; // Windows would drop it
    const QString first = p.section('/', 0, 0).toLower();
    return first != QLatin1String("settings.ini") && first != QLatin1String("logos") && first != QLatin1String("update") && first != QLatin1String("songs") && !first.endsWith(QLatin1String(".log"));
}
bool putAway(const QString& from, const QString& to)
{
    QDir().mkpath(QFileInfo(to).path());
    if (QFileInfo::exists(to) && !QFile::remove(to)) return false;
    return MoveFileExW(reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(from).utf16()), reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(to).utf16()), MOVEFILE_WRITE_THROUGH);
}
bool write(const QString& file, const QByteArray& what)
{
    QFile f(file);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate) || f.write(what) != what.size() || !f.flush()) return false;
    return FlushFileBuffers(HANDLE(_get_osfhandle(f.handle()))) || true;
}
QString zh(const char* s) { return QString::fromUtf8(s); } // put into English where it is shown (Words)
}

QString Update::version() { return QStringLiteral(ATOM_VERSION); }

bool Update::newer(const QString& a, const QString& b)
{
    const QStringList x = a.split('.'), y = b.split('.');
    for (int k = 0; k < std::max(x.size(), y.size()); ++k) {
        const int m = k < x.size() ? x[k].toInt() : 0, n = k < y.size() ? y[k].toInt() : 0;
        if (m != n) return m > n;
    }
    return false;
}

Update::Update(const QString& folder) : folder_(folder), at_(folder + QStringLiteral("/update")), from_(QLatin1String(kFrom))
{
    // Tests: a pretended release on this computer. Anywhere else it is not taken.
    if (const QUrl trial(qEnvironmentVariable("ATOM_UPDATE")); trial.isValid() && trial.host() == QLatin1String("127.0.0.1")) {
        from_ = trial.toString();
        if (!from_.endsWith('/')) from_ += '/';
    }
    QFile mark(folder_ + QStringLiteral("/release.txt")); // "0.2.0 <sha256 of AtomPlayer.exe>"
    if (mark.open(QIODevice::ReadOnly)) {
        const QStringList w = QString::fromLatin1(mark.read(300)).simplified().split(' ');
        own_ = w.size() < 2 || w[0] != version() || w[1] != shaOf(QCoreApplication::applicationFilePath());
    }
}
Update::~Update() { if (reply_) { reply_->disconnect(); reply_->abort(); reply_->deleteLater(); } }

void Update::fail(const QString& why, bool quietly)
{
    error_ = why;
    part_ = 0;
    if (quietly) quiet(); else set(Failed);
}

void Update::begin()
{
    // An update that was broken off (the power went): what was there comes back.
    const QString journal = at_ + QStringLiteral("/journal.json");
    if (QFile f(journal); f.open(QIODevice::ReadOnly)) {
        const QJsonObject j = QJsonDocument::fromJson(f.readAll()).object();
        f.close();
        if (j["done"].toBool()) {
            if (j["to"].toString() == version()) { came_ = j["back"].toBool() ? QString() : j["from"].toString(); QFile::remove(journal); }
        } else undo(journal);
    }
    QDir(at_ + QStringLiteral("/new")).removeRecursively();
    QFile::remove(at_ + QStringLiteral("/package.part"));
    // What was found the last time is still there; it is checked as if it had just come.
    if (mode == Off) return;
    if (QFile list(at_ + QStringLiteral("/offer.json")); list.open(QIODevice::ReadOnly)) take(list.read(200000), true);
}

void Update::setMode(Mode m)
{
    if (m == mode) return;
    mode = m;
    if (m == Off && reply_ && !(state_ == Fetching ? fetchByHand_ : byHand_)) {
        reply_->disconnect();
        reply_->abort();
        reply_->deleteLater();
        reply_ = nullptr;
        part_ = 0;
        quiet();
    }
}

void Update::tick()
{
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    if (state_ == Found && mode >= Fetch && !own_ && offer_.whole && offer_.version != skip && last <= now && now - last < 24 * 3600) { fetch(); return; } // found the last time, not fetched yet
    if (mode == Off || reply_ || state_ == Ready || state_ == Installed || (last <= now && now - last < 24 * 3600)) return;
    check(false);
}

void Update::check(bool byHand)
{
    if (reply_ && state_ != Fetching && byHand && !byHand_) { byHand_ = true; set(Asking); return; } // it is being asked already
    if (reply_ || state_ == Ready || state_ == Installed || (!byHand && mode == Off)) return;
    byHand_ = byHand;
    if (!net_) net_ = std::make_unique<QNetworkAccessManager>();
    if (byHand) set(Asking);
    last = QDateTime::currentSecsSinceEpoch();
    auto ask = [this](const QString& name) {
        QNetworkRequest r(QUrl(from_ + name));
        r.setHeader(QNetworkRequest::UserAgentHeader, QByteArrayLiteral("AtomPlayer")); // nothing about this computer or the person
        r.setTransferTimeout(20000);
        r.setMaximumRedirectsAllowed(5);
        r.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        r.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
        r.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
        r.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
        return net_->get(r);
    };
    reply_ = ask(QStringLiteral("update.json"));
    connect(reply_, &QNetworkReply::downloadProgress, reply_, [r = reply_](qint64 got, qint64) { if (got > 200000) r->abort(); });
    connect(reply_, &QNetworkReply::finished, this, [this] {
        const QByteArray list = reply_->readAll();
        const int status = reply_->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const bool ok = reply_->error() == QNetworkReply::NoError && status == 200;
        reply_->deleteLater();
        reply_ = nullptr;
        if (status == 404) { if (byHand_) set(Newest); else quiet(); byHand_ = false; return; } // that release has no list: one from before there were updates
        if (!ok) { fail(zh("连不上更新服务器，过会儿再试。"), !byHand_); return; }
        take(list);
    });
}

void Update::take(const QByteArray& list, bool kept)
{
    const bool byHand = byHand_;
    byHand_ = false;
    const QJsonObject j = QJsonDocument::fromJson(list).object();
    static const QRegularExpression number(QStringLiteral("^\\d{1,4}(\\.\\d{1,4}){1,3}$")), file(QStringLiteral("^[A-Za-z0-9_][A-Za-z0-9_.-]{0,99}$")), sha(QStringLiteral("^[0-9a-f]{64}$"));
    Offer o;
    o.version = j["version"].toString();
    if (!number.match(o.version).hasMatch()) { fail(zh("更新信息读不懂，没有采用。"), !byHand); return; }
    if (!newer(o.version, version())) {
        offer_ = {};
        for (const char* one : {"/offer.json", "/package.bin"}) QFile::remove(at_ + QLatin1String(one));
        set(byHand ? Newest : Idle);
        return;
    }
    if (!kept) { // for the next start
        QDir().mkpath(at_);
        write(at_ + QStringLiteral("/offer.json"), list);
    }
    o.date = j["date"].toString().left(10);
    for (const QJsonValue& v : j["zh"].toArray()) if (o.zh.size() < 8) o.zh << v.toString().left(80);
    for (const QJsonValue& v : j["en"].toArray()) if (o.en.size() < 8) o.en << v.toString().left(160);
    o.page = QLatin1String(kPages);
    o.package = j["package"].toString();
    o.sha = j["sha256"].toString();
    o.size = qint64(j["size"].toDouble());
    const QString least = j["least"].toString();
    o.whole = file.match(o.package).hasMatch() && sha.match(o.sha).hasMatch() && o.size > 0 && o.size < kMostPackage && !newer(least, version());
    offer_ = o;
    set(Found);
    if (!byHand && o.version == skip) return;
    if (kept && !QFileInfo::exists(at_ + QStringLiteral("/package.bin"))) return; // tick() sees to it
    if (mode >= Fetch && !own_ && o.whole && o.version != skip) fetch();
}

// The package is here and it is the right one: unpacked, it can be put in place.
bool Update::ready(const QString& file, QString* why)
{
    if (QFileInfo(file).size() != offer_.size || shaOf(file) != offer_.sha) { *why = zh("下载的文件不对，已经删掉。"); return false; }
    return unpack(file, why);
}

void Update::fetch(bool byHand)
{
    if (reply_ || own_ || !offer_.whole || (state_ != Found && state_ != Failed)) return;
    fetchByHand_ = byHand;
    const QString have = at_ + QStringLiteral("/package.bin"); // from the last time
    if (QFileInfo::exists(have)) {
        QString why;
        if (ready(have, &why)) { part_ = 100; set(Ready); return; }
        QFile::remove(have);
    }
    if (!net_) net_ = std::make_unique<QNetworkAccessManager>();
    QDir().mkpath(at_);
    auto part = std::make_shared<QFile>(at_ + QStringLiteral("/package.part"));
    if (!part->open(QIODevice::WriteOnly | QIODevice::Truncate)) { fail(zh("写不进程序所在的文件夹，请到下载页手动更新。")); return; }
    QNetworkRequest r(QUrl(from_ + offer_.package));
    r.setHeader(QNetworkRequest::UserAgentHeader, QByteArrayLiteral("AtomPlayer"));
    r.setTransferTimeout(60000);
    r.setMaximumRedirectsAllowed(5);
    r.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    r.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    r.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    reply_ = net_->get(r);
    part_ = 0;
    set(Fetching);
    connect(reply_, &QNetworkReply::readyRead, this, [this, part] {
        const QByteArray b = reply_->readAll();
        if (part->write(b) != b.size() || part->size() > offer_.size) { reply_->abort(); return; }
        const int p = int(part->size() * 100 / std::max<qint64>(1, offer_.size));
        if (p != part_) { part_ = p; if (changed) changed(); }
    });
    connect(reply_, &QNetworkReply::finished, this, [this, part] {
        part->write(reply_->readAll());
        const bool ok = reply_->error() == QNetworkReply::NoError && part->size() == offer_.size;
        reply_->deleteLater();
        reply_ = nullptr;
        part->close();
        const QString file = part->fileName();
        QString why;
        if (!ok) why = zh("没有下载完，过会儿再试。"); else ready(file, &why);
        if (!why.isEmpty() || !putAway(file, at_ + QStringLiteral("/package.bin"))) QFile::remove(file);
        if (!why.isEmpty()) { QDir(at_ + QStringLiteral("/new")).removeRecursively(); fail(why); return; }
        part_ = 100;
        set(Ready);
    });
}

// A package: "ATOMUPD1", the length of the list (4 bytes, the low one first), the list (JSON: path, size, sha256, how long packed), then one file after the other as qCompress makes them.
bool Update::unpack(const QString& file, QString* why)
{
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly) || f.read(8) != QByteArray(kMagic, 8)) { *why = zh("更新包读不懂。"); return false; }
    const QByteArray n = f.read(4);
    const quint32 length = n.size() == 4 ? quint32(uchar(n[0]) | uchar(n[1]) << 8 | uchar(n[2]) << 16 | uchar(n[3]) << 24) : 0;
    if (!length || length > 2000000) { *why = zh("更新包读不懂。"); return false; }
    const QJsonArray all = QJsonDocument::fromJson(f.read(length)).array();
    const QString into = at_ + QStringLiteral("/new");
    QDir(into).removeRecursively();
    bool program = false;
    for (const QJsonValue& v : all) {
        const QJsonObject o = v.toObject();
        const QString path = o["path"].toString();
        const qint64 size = qint64(o["size"].toDouble()), packed = qint64(o["packed"].toDouble());
        if (!allowed(path) || size < 0 || size > kMostFile || packed <= 0 || packed > kMostFile) { *why = zh("更新包里有不该有的文件，没有采用。"); return false; }
        const QByteArray b = qUncompress(f.read(packed));
        if (b.size() != size || QString::fromLatin1(QCryptographicHash::hash(b, QCryptographicHash::Sha256).toHex()) != o["sha256"].toString()) { *why = zh("更新包坏了。"); return false; }
        const QString to = into + '/' + path;
        QDir().mkpath(QFileInfo(to).path());
        if (!write(to, b)) { *why = zh("磁盘写不下更新。"); return false; }
        program |= path == QLatin1String("AtomPlayer.exe");
    }
    if (!program) { *why = zh("更新包里没有程序。"); return false; }
    return true;
}

// Is this the only one running from this folder?
bool Update::alone() const
{
    const QString mine = QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
    const DWORD me = GetCurrentProcessId();
    bool only = true;
    const HANDLE all = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (all == INVALID_HANDLE_VALUE) return true;
    PROCESSENTRY32W p{};
    p.dwSize = sizeof p;
    for (BOOL ok = Process32FirstW(all, &p); ok && only; ok = Process32NextW(all, &p)) {
        if (p.th32ProcessID == me || QString::fromWCharArray(p.szExeFile).compare(QFileInfo(mine).fileName(), Qt::CaseInsensitive)) continue;
        if (const HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, p.th32ProcessID)) {
            wchar_t path[1024];
            DWORD n = 1024;
            if (QueryFullProcessImageNameW(h, 0, path, &n) && QString::fromWCharArray(path, int(n)).compare(mine, Qt::CaseInsensitive) == 0) only = false;
            CloseHandle(h);
        }
    }
    CloseHandle(all);
    return only;
}

namespace {
const QByteArray kRestore("@echo off\r\nrem Puts the files of this folder back where they were. Close Atom Player first.\r\nrobocopy \"%~dp0.\" \"%~dp0..\\..\" /E /XF restore.cmd version.txt >nul\r\necho Done. You can start Atom Player again.\r\npause\r\n");
// The program itself last: as long as it is the old one, an install that is broken off can still be undone by it.
QStringList lastTheProgram(QStringList files)
{
    for (const char* one : {"release.txt", "AtomPlayer.exe"}) if (files.removeAll(QLatin1String(one))) files << QLatin1String(one);
    return files;
}
QStringList filesIn(const QString& root)
{
    QStringList out;
    std::function<void(const QString&)> look = [&](const QString& sub) {
        for (const QFileInfo& i : QDir(root + '/' + sub).entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden)) {
            const QString p = sub.isEmpty() ? i.fileName() : sub + '/' + i.fileName();
            if (i.isDir()) look(p); else out << p;
        }
    };
    look({});
    return out;
}
}

// Never go on from a half done install: its old files are the only ones there are.
bool Update::whole(QString* why)
{
    const QString journal = at_ + QStringLiteral("/journal.json");
    QFile f(journal);
    if (!f.open(QIODevice::ReadOnly)) return true;
    const bool done = QJsonDocument::fromJson(f.readAll()).object()["done"].toBool();
    f.close();
    if (done || undo(journal)) return true;
    *why = zh("上一次更新没有装完，也还没能恢复。关掉程序再开一次。");
    return false;
}

// Every step stands in the journal before anything is moved, so it can be taken back, also at the next start.
bool Update::undo(const QString& journal)
{
    QFile f(journal);
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QJsonObject j = QJsonDocument::fromJson(f.readAll()).object();
    f.close();
    const QString kept = at_ + '/' + j["kept"].toString(), aside = at_ + (j["back"].toBool() ? QStringLiteral("/previous/") : QStringLiteral("/broken/"));
    bool good = true;
    for (const QJsonValue& v : j["files"].toArray()) {
        const QString p = v.toString(), here = folder_ + '/' + p, was = kept + '/' + p;
        if (!allowed(p)) continue;
        if (QFileInfo::exists(was)) {
            if (QFileInfo::exists(here) && !putAway(here, aside + p)) { good = false; continue; }
            good &= putAway(was, here);
        } else if (j["fresh"].toArray().contains(p) && QFileInfo::exists(here)) good &= putAway(here, aside + p); // there was none before
    }
    if (good) { QFile::remove(journal); QDir(at_ + QStringLiteral("/broken")).removeRecursively(); } // (what is still in use goes the next time)
    return good;
}

bool Update::install(QString* why)
{
    QString own;
    QString& said = why ? *why : own;
    const QString fresh = at_ + QStringLiteral("/new"), journal = at_ + QStringLiteral("/journal.json"), previous = at_ + QStringLiteral("/previous");
    if (state_ != Ready || own_) { said = zh("没有准备好的更新。"); return false; }
    if (!alone()) { said = zh("还有另一个 Atom Player 开着，关掉它再装。"); return false; }
    if (!whole(&said)) return false;
    const QStringList files = lastTheProgram(filesIn(fresh));
    if (files.isEmpty()) { said = zh("没有准备好的更新。"); return false; }
    QDir(previous).removeRecursively();
    if (QDir(previous).exists()) { said = zh("旧版本的备份删不掉，没有装。"); return false; }
    QJsonArray list, added;
    for (const QString& p : files) { list << p; if (!QFileInfo::exists(folder_ + '/' + p)) added << p; }
    QJsonObject j{{"from", version()}, {"to", offer_.version}, {"kept", "previous"}, {"files", list}, {"fresh", added}, {"done", false}};
    if (!write(journal, QJsonDocument(j).toJson())) { said = zh("写不进程序所在的文件夹，请到下载页手动更新。"); return false; }
    // By hand, should the program not start any more: there before anything is moved.
    QDir().mkpath(previous);
    if (!write(previous + QStringLiteral("/restore.cmd"), kRestore) || !write(previous + QStringLiteral("/version.txt"), version().toLatin1())) { QFile::remove(journal); said = zh("写不进程序所在的文件夹，请到下载页手动更新。"); return false; }
    for (const QString& p : files) {
        const QString here = folder_ + '/' + p;
        if ((QFileInfo::exists(here) && !putAway(here, previous + '/' + p)) || !putAway(fresh + '/' + p, here)) {
            said = undo(journal) ? zh("有文件换不了，已经恢复原样。") : zh("有文件换不了，也没能全部恢复。关掉程序再开一次；打不开的话，运行 update\\previous\\restore.cmd。");
            return false;
        }
    }
    j["done"] = true;
    write(journal, QJsonDocument(j).toJson());
    QDir(fresh).removeRecursively();
    for (const char* one : {"/offer.json", "/package.bin"}) QFile::remove(at_ + QLatin1String(one));
    set(Installed);
    return true;
}

QString Update::previous() const
{
    QFile f(at_ + QStringLiteral("/previous/version.txt"));
    return f.open(QIODevice::ReadOnly) ? QString::fromLatin1(f.read(20)).trimmed() : QString();
}
bool Update::canGoBack() const { return !own_ && state_ != Installed && !previous().isEmpty() && QFileInfo::exists(at_ + QStringLiteral("/previous/AtomPlayer.exe")); }

bool Update::goBack(QString* why)
{
    QString own;
    QString& said = why ? *why : own;
    const QString before = previous(), kept = at_ + QStringLiteral("/previous"), aside = at_ + QStringLiteral("/newer"), journal = at_ + QStringLiteral("/journal.json");
    if (!canGoBack()) { said = zh("没有上一个版本。"); return false; }
    if (!alone()) { said = zh("还有另一个 Atom Player 开着，先关掉它。"); return false; }
    if (!whole(&said)) return false;
    QDir(aside).removeRecursively();
    QStringList files = lastTheProgram(filesIn(kept));
    files.removeAll(QStringLiteral("restore.cmd"));
    files.removeAll(QStringLiteral("version.txt"));
    QJsonArray list;
    for (const QString& p : files) list << p;
    QJsonObject j{{"from", version()}, {"to", before}, {"kept", "newer"}, {"files", list}, {"fresh", QJsonArray()}, {"done", false}, {"back", true}};
    if (!write(journal, QJsonDocument(j).toJson())) { said = zh("写不进程序所在的文件夹。"); return false; }
    QDir().mkpath(aside);
    write(aside + QStringLiteral("/restore.cmd"), kRestore);
    for (const QString& p : files) {
        const QString here = folder_ + '/' + p;
        if ((QFileInfo::exists(here) && !putAway(here, aside + '/' + p)) || !putAway(kept + '/' + p, here)) { said = undo(journal) ? zh("有文件换不了，已经恢复原样。") : zh("有文件换不了，也没能全部恢复。关掉程序再开一次；打不开的话，运行 update\\newer\\restore.cmd。"); return false; }
    }
    j["done"] = true;
    write(journal, QJsonDocument(j).toJson());
    QDir(kept).removeRecursively();
    skip = version(); // whoever goes back does not want this one
    set(Installed);
    return true;
}

void Update::leave(bool windowsEnds)
{
    if (reply_) { reply_->disconnect(); reply_->abort(); reply_->deleteLater(); reply_ = nullptr; }
    if (mode == Install && state_ == Ready && !windowsEnds && offer_.version != skip) install();
}
