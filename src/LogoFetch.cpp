#include "LogoFetch.h"

#include <QBuffer>
#include <QColorSpace>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QHostAddress>
#include <QImage>
#include <QImageReader>
#include <QImageWriter>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSet>
#include <QThread>
#include <QUrl>
#include <QUrlQuery>
#include <algorithm>
#include <cmath>
#include <mutex>
#include "Players.h"

QString plainName(const QString& artist)
{
    QString out;
    for (const QChar c : artist.toLower()) if (c.isLetterOrNumber()) out += c;
    return out;
}

QStringList artistsOf(const QString& told)
{
    const QString artist = told.section(QStringLiteral(" \u2014 "), 0, 0); // Apple Music says "artist — album" where the artist belongs
    static const QRegularExpression between(QStringLiteral("\\s*[,&\u3001\uff0c\uff06]\\s*|\\s*/\\s*|\\s+(x|vs\\.?|feat\\.?|ft\\.?|with|and)\\s+"), QRegularExpression::CaseInsensitiveOption);
    QStringList out{artist.trimmed()};
    for (const QString& part : artist.split(between, Qt::SkipEmptyParts)) if (!out.contains(part.trimmed())) out << part.trimmed();
    out.removeAll(QString());
    return out;
}

QStringList peopleOf(const QString& told, const QString& title)
{
    QStringList all = artistsOf(told);
    if (all.size() > 1) {
        if (!logosOf(all.first()).isEmpty()) return {all.first()}; // "Above & Beyond" is one
        all.removeFirst();
    }
    // Who remixed it, and the guests, stand in the title.
    static const QRegularExpression remix(QStringLiteral("[\\(\\[]([^\\(\\)\\[\\]]+?)(?:['\u2019]s)?(?:\\s+(?:19|20)\\d\\d)?\\s+(?:remix|flip|bootleg|rework|edit)\\b"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression guest(QStringLiteral("[\\(\\[]\\s*(?:feat\\.?|ft\\.?|with)\\s+([^\\(\\)\\[\\]]+)"), QRegularExpression::CaseInsensitiveOption);
    static const QSet<QString> nobody{"radio", "extended", "club", "original", "short", "single", "album", "festival", "vip", "official"};
    for (const QRegularExpression& where : {remix, guest})
        if (const auto m = where.match(title); m.hasMatch())
            for (const QString& who : artistsOf(m.captured(1)).mid(artistsOf(m.captured(1)).size() > 1 ? 1 : 0)) if (!nobody.contains(who.toLower())) all << who;
    QStringList out, names;
    for (const QString& who : all) if (const QString n = plainName(who); n.size() > 1 && !names.contains(n)) { names << n; out << who; }
    return out.mid(0, 4);
}

QStringList logosOf(const QString& who)
{
    QStringList out;
    const QString name = plainName(who);
    if (name.isEmpty()) return out;
    for (const QString& dir : {QCoreApplication::applicationDirPath() + "/logos", logosFolder()}) {
        for (int k = 1; k <= 9; ++k)
            for (const char* ext : {"png", "webp", "jpg"})
                if (const QString f = dir + '/' + name + (k > 1 ? '~' + QString::number(k) : QString()) + '.' + QLatin1String(ext); QFileInfo::exists(f)) { out << f; break; }
        if (!out.isEmpty()) break;
    }
    return out;
}

QString logosFolder()
{
    if (const QString test = qEnvironmentVariable("ATOM_LOGOS"); !test.isEmpty()) return test;
    const QString source = QStringLiteral(ATOM_ROOT "/logos");
    return QFileInfo(source).isDir() ? source : QCoreApplication::applicationDirPath() + "/logos";
}

namespace {

constexpr qint64 kMost = 30 << 20;  // all fetched logos together; the ones not used for longest go first
constexpr char kMark[] = "Source";  // written into a fetched picture: where it came from. Pictures without it are the user's own

std::mutex oneAtATime;
constexpr int kEach = 4;            // so many of one artist
constexpr char kAsked[] = "3 ";     // in a .none or .seen: all places were asked. Other numbers: by an older version, that knew fewer places

qint64 nowMs() { return QDateTime::currentMSecsSinceEpoch(); }

struct Net {
    QNetworkAccessManager net;
    bool trouble = false; // something did not answer: not the same as "there is none"
    static QHash<QString, qint64>& resting() { static QHash<QString, qint64> until; return until; } // a place that failed is left alone for a minute; the others are not

    // One answer, waited for. gap: at least this long between two questions to the same place.
    QByteArray get(const QUrl& url, int ms, qint64 most, int gap, QUrl* where = nullptr)
    {
        if (url.scheme() != QLatin1String("https") || !url.host().contains('.') || !QHostAddress(url.host()).isNull()) return {};
        static std::mutex gate; // logos and covers may be looked up at the same time
        { std::lock_guard<std::mutex> g(gate); if (nowMs() < resting().value(url.host(), 0)) { trouble = true; return {}; } }
        for (int attempt = 0; attempt < 5; ++attempt) {
            static QHash<QString, qint64> asked;
            qint64 since;
            { std::lock_guard<std::mutex> g(gate); since = nowMs() - asked.value(url.host(), 0); asked[url.host()] = nowMs() + std::max<qint64>(0, gap - since); }
            if (since < gap) QThread::msleep(ulong(gap - since));
            QNetworkRequest ask(url);
            ask.setHeader(QNetworkRequest::UserAgentHeader, QByteArrayLiteral("AtomPlayer/1.0"));
            ask.setTransferTimeout(ms);
            ask.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
            ask.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
            ask.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
            ask.setMaximumRedirectsAllowed(5);
            QNetworkReply* reply = net.get(ask);
            QEventLoop wait;
            QObject::connect(reply, &QNetworkReply::finished, &wait, &QEventLoop::quit);
            QObject::connect(reply, &QNetworkReply::downloadProgress, reply, [reply, most](qint64 got, qint64) { if (got > most) reply->abort(); });
            wait.exec();
            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const bool ok = reply->error() == QNetworkReply::NoError;
            const QByteArray data = ok ? reply->readAll() : QByteArray();
            if (where) *where = reply->url();
            reply->deleteLater();
            if (ok) return data;
            if (status == 429 || status == 503) if (attempt < 4) { QThread::msleep(1500 + 1500 * attempt); continue; } // too many at once there: nobody waits for this, so later
            const bool known = url.host() == QLatin1String("itunes.apple.com") || url.host() == QLatin1String("api.deezer.com") || url.host().endsWith(QLatin1String("theaudiodb.com")) || url.host().endsWith(QLatin1String("wikipedia.org")) || url.host().endsWith(QLatin1String("wikimedia.org")) || url.host().endsWith(QLatin1String("musicbrainz.org")) || url.host().endsWith(QLatin1String("fandom.com"));
            if (known && (status == 0 || status == 429 || status >= 500)) { trouble = true; std::lock_guard<std::mutex> g(gate); resting()[url.host()] = nowMs() + 60000; } // an artist's site that is gone is no trouble of ours
            return {};
        }
        return {};
    }
    QJsonObject json(const QString& base, const QList<QPair<QString, QString>>& query, int gap, int ms = 7000)
    {
        QUrl url(base);
        QUrlQuery q;
        for (const auto& [k, v] : query) q.addQueryItem(k, QString::fromUtf8(QUrl::toPercentEncoding(v)));
        url.setQuery(q);
        return QJsonDocument::fromJson(get(url, ms, 4 << 20, gap)).object();
    }
};

// The mark alone, cut out and no larger than needed; nothing if this picture is not a mark by itself (a photograph, a filled square).
QImage onlyTheMark(const QByteArray& data)
{
    QBuffer from;
    from.setData(data);
    from.open(QIODevice::ReadOnly);
    QImageReader reader(&from);
    const QByteArray kind = reader.format();
    if (kind != "png" && kind != "webp" && kind != "jpeg" && kind != "gif") return {};
    const QSize size = reader.size();
    if (!size.isValid() || size.width() < 64 || size.height() < 16 || qint64(size.width()) * size.height() > 40'000'000) return {};
    if (std::max(size.width(), size.height()) > 1600) reader.setScaledSize(size.scaled(1600, 1600, Qt::KeepAspectRatio));
    QImage img = reader.read().convertToFormat(QImage::Format_RGBA8888);
    const int W = img.width(), H = img.height();
    if (img.isNull()) return {};
    int clear = 0, rim = 0, off = 0;
    double mean[3] = {0, 0, 0};
    auto border = [&](int x, int y) { return x == 0 || y == 0 || x == W - 1 || y == H - 1; };
    for (int y = 0; y < H; ++y) {
        const uchar* row = img.constScanLine(y);
        for (int x = 0; x < W; ++x) {
            clear += row[x * 4 + 3] < 128;
            if (border(x, y)) { ++rim; for (int k = 0; k < 3; ++k) mean[k] += row[x * 4 + k]; }
        }
    }
    for (double& v : mean) v /= rim;
    if (clear < W * H / 25) { // nothing is see-through: then it must stand on one plain colour, which is taken away
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) if (border(x, y)) {
            const uchar* p = img.constScanLine(y) + x * 4;
            off += std::max({std::abs(p[0] - mean[0]), std::abs(p[1] - mean[1]), std::abs(p[2] - mean[2])}) > 24;
        }
        if (off > rim / 50) return {};
        for (int y = 0; y < H; ++y) {
            uchar* row = img.scanLine(y);
            for (int x = 0; x < W; ++x) {
                double far = 0;
                for (int k = 0; k < 3; ++k) far = std::max(far, std::abs(row[x * 4 + k] - mean[k]));
                row[x * 4 + 3] = uchar(std::clamp((far - 30) / 60, 0.0, 1.0) * 255);
            }
        }
    }
    int x0 = W, y0 = H, x1 = -1, y1 = -1;
    qint64 full = 0;
    for (int y = 0; y < H; ++y) {
        const uchar* row = img.constScanLine(y);
        for (int x = 0; x < W; ++x) if (row[x * 4 + 3] >= 128) { ++full; x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); }
    }
    const int w = x1 - x0 + 1, h = y1 - y0 + 1;
    if (w < 60 || h < 14 || w > 16 * h || h > 4 * w) return {};
    const double filled = double(full) / (double(w) * h);
    if (filled < 0.03 || filled > 0.9) return {};
    img = img.copy(std::max(0, x0 - 4), std::max(0, y0 - 4), std::min(W - 1, x1 + 4) - std::max(0, x0 - 4) + 1, std::min(H - 1, y1 + 4) - std::max(0, y0 - 4) + 1);
    if (std::max(img.width(), img.height()) > 720) img = img.scaled(720, 720, Qt::KeepAspectRatio, Qt::SmoothTransformation); // buildLogo uses no more
    return img;
}

struct Found { QImage img; QString source; };
struct Shape { float wide = 1; std::vector<float> ink, body; }; // what it covers, and the same with its holes filled; 32 x 32 over its box

Shape shapeOf(const QImage& picture)
{
    Shape out;
    const QImage img = picture.convertToFormat(QImage::Format_RGBA8888);
    const int W = img.width(), H = img.height();
    int x0 = W, y0 = H, x1 = -1, y1 = -1;
    auto in = [&](int x, int y) { return img.constScanLine(y)[x * 4 + 3] >= 128; };
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) if (in(x, y)) { x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); }
    if (x1 < x0) return out;
    out.wide = float(x1 - x0 + 1) / (y1 - y0 + 1);
    // Small enough that thin gaps in an outline close.
    constexpr int n = 96, m = 32;
    std::vector<uchar> a(n * n, 0);
    for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) if (in(x, y)) a[(y - y0) * n / (y1 - y0 + 1) * n + (x - x0) * n / (x1 - x0 + 1)] = 1;
    std::vector<uchar> b(n * n, 1);
    std::vector<int> todo;
    auto out_ = [&](int x, int y) { if (x >= 0 && y >= 0 && x < n && y < n && !a[y * n + x] && b[y * n + x]) { b[y * n + x] = 0; todo.push_back(y * n + x); } };
    for (int k = 0; k < n; ++k) { out_(k, 0); out_(k, n - 1); out_(0, k); out_(n - 1, k); }
    while (!todo.empty()) { const int p = todo.back(); todo.pop_back(); out_(p % n + 1, p / n); out_(p % n - 1, p / n); out_(p % n, p / n + 1); out_(p % n, p / n - 1); }
    out.ink.assign(m * m, 0);
    out.body.assign(m * m, 0);
    for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) { out.ink[y / 3 * m + x / 3] += a[y * n + x] / 9.f; out.body[y / 3 * m + x / 3] += b[y * n + x] / 9.f; }
    return out;
}
float alike(const std::vector<float>& a, const std::vector<float>& b)
{
    if (a.empty() || a.size() != b.size()) return 0;
    double ma = 0, mb = 0, ab = 0, aa = 0, bb = 0;
    for (size_t i = 0; i < a.size(); ++i) { ma += a[i]; mb += b[i]; }
    ma /= a.size(); mb /= b.size();
    for (size_t i = 0; i < a.size(); ++i) { ab += (a[i] - ma) * (b[i] - mb); aa += (a[i] - ma) * (a[i] - ma); bb += (b[i] - mb) * (b[i] - mb); }
    return aa < 1e-6 || bb < 1e-6 ? 0.f : float(ab / std::sqrt(aa * bb));
}
bool same(const Shape& a, const Shape& b) { return std::max(a.wide / b.wide, b.wide / a.wide) < 1.35f && (alike(a.ink, b.ink) > 0.62f || alike(a.body, b.body) > 0.85f); }

// The marks of one artist, each kept once.
struct Set {
    QList<Found> list;
    std::vector<Shape> shapes; // of those that were there before too
    bool full() const { return shapes.size() >= size_t(kEach); }
    bool add(const QImage& img, const QString& source)
    {
        if (img.isNull() || full()) return false;
        const Shape s = shapeOf(img);
        for (const Shape& k : shapes) if (same(k, s)) return false;
        shapes.push_back(s);
        list.append({img, source});
        return true;
    }
};

QStringList wordsOf(QString s)
{
    static const QRegularExpression hump(QStringLiteral("([a-z])([A-Z])")), other(QStringLiteral("[^a-z0-9]+"));
    return s.replace(hump, QStringLiteral("\\1 \\2")).toLower().split(other, Qt::SkipEmptyParts);
}

// A file name with two more words of its own is the mark of something else: of an album, of a festival the artist holds.
bool ofSomethingElse(const QString& file, const QString& name)
{
    static const QSet<QString> plain{"logo", "logos", "logotype", "wordmark", "icon", "favicon", "emblem", "symbol", "black", "white", "light", "dark", "yellow", "gold", "silver", "header", "footer", "site", "main", "final", "finals",
        "official", "music", "text", "textlogo", "previous", "transparent", "full", "copy", "large", "small", "image", "file", "stacked", "horizontal", "vertical", "primary", "secondary", "version", "jpeg", "webp", "artist", "band", "producer"};
    static const QRegularExpression letters(QStringLiteral("^[a-z]{4,}$"));
    int more = 0;
    for (const QString& x : wordsOf(file)) more += letters.match(x).hasMatch() && !plain.contains(x) && !name.contains(x);
    return more >= 2;
}

bool aboutMusic(const QString& s)
{
    static const QRegularExpression words(QStringLiteral("\\b(djs?|musicians?|musical|music|bands?|duo|trio|rappers?|singers?|songwriters?|producers?|dubstep|electronic|house|techno|edm|hip hop|rock|metal|pop)\\b"), QRegularExpression::CaseInsensitiveOption);
    return words.match(s).hasMatch();
}

// --- TheAudioDB ---------------------------------------------------------------------------------------------------------
void fromAudioDb(Net& net, const QString& who, const QString& name, Set& to)
{
    const QJsonArray found = net.json(QStringLiteral("https://www.theaudiodb.com/api/v1/json/123/search.php"), {{QStringLiteral("s"), who}}, 2100).value(QStringLiteral("artists")).toArray(); // their limit: 30 a minute
    if (found.isEmpty()) return;
    const QJsonObject first = found.first().toObject();
    const QUrl picture(first.value(QStringLiteral("strArtistLogo")).toString());
    if (plainName(first.value(QStringLiteral("strArtist")).toString()) != name || !picture.host().endsWith(QLatin1String("theaudiodb.com"))) return;
    to.add(onlyTheMark(net.get(picture, 8000, 6 << 20, 300)), picture.toString());
}

// --- Wikipedia and its picture library ----------------------------------------------------------------------------------
void fromWiki(Net& net, const QString& who, const QString& name, Set& to)
{
    QStringList files;
    auto isLogo = [&](const QString& title) { const QString t = plainName(title); return t.contains(name) && (t.contains(QLatin1String("logo")) || t.contains(QLatin1String("wordmark"))); };
    const QString wiki = QStringLiteral("https://en.wikipedia.org/w/api.php"), commons = QStringLiteral("https://commons.wikimedia.org/w/api.php");
    QStringList titles{who};
    for (const char* kind : {"DJ", "musician", "band", "group", "duo", "singer", "rapper", "producer", "music producer"}) titles << who + QStringLiteral(" (%1)").arg(QLatin1String(kind));
    const QJsonObject pages = net.json(wiki, {{"action", "query"}, {"format", "json"}, {"redirects", "1"}, {"prop", "images|description"}, {"imlimit", "max"}, {"titles", titles.join('|')}}, 200)
                                  .value(QStringLiteral("query")).toObject().value(QStringLiteral("pages")).toObject();
    for (const QJsonValue& v : pages) {
        const QJsonObject page = v.toObject();
        if (plainName(page.value(QStringLiteral("title")).toString().section(QStringLiteral(" ("), 0, 0)) != name || !aboutMusic(page.value(QStringLiteral("description")).toString())) continue;
        for (const QJsonValue& f : page.value(QStringLiteral("images")).toArray()) if (const QString t = f.toObject().value(QStringLiteral("title")).toString(); isLogo(t) && !files.contains(t)) files << t;
    }
    const QList<QPair<QString, QString>> facts{{"action", "query"}, {"format", "json"}, {"prop", "imageinfo"}, {"iiprop", "url|mime|extmetadata"}, {"iiurlwidth", "800"}};
    auto pictures = [&](const QString& where, QList<QPair<QString, QString>> more, bool check) {
        more = facts + more;
        const QJsonObject all = net.json(where, more, 200).value(QStringLiteral("query")).toObject().value(QStringLiteral("pages")).toObject();
        for (const QJsonValue& v : all) {
            const QJsonObject page = v.toObject(), info = page.value(QStringLiteral("imageinfo")).toArray().first().toObject(), meta = info.value(QStringLiteral("extmetadata")).toObject();
            const QString title = page.value(QStringLiteral("title")).toString();
            if (!isLogo(title) || (!to.shapes.empty() && ofSomethingElse(title.section(':', 1), name))) continue;
            if (check && !aboutMusic(meta.value(QStringLiteral("ImageDescription")).toObject().value(QStringLiteral("value")).toString() + ' ' + meta.value(QStringLiteral("Categories")).toObject().value(QStringLiteral("value")).toString().replace('|', ' '))) continue;
            const QUrl picture(info.value(QStringLiteral("thumburl")).toString()); // a drawing comes as a picture
            if (!picture.host().endsWith(QLatin1String("wikimedia.org"))) continue;
            if (to.full()) return;
            to.add(onlyTheMark(net.get(picture, 8000, 6 << 20, 200)), picture.toString());
        }
    };
    if (!files.isEmpty()) pictures(wiki, {{"titles", files.mid(0, 5).join('|')}}, false);
    pictures(commons, {{"generator", "search"}, {"gsrnamespace", "6"}, {"gsrlimit", "6"}, {"gsrsearch", '"' + who + "\" logo"}}, true);
}

// --- Monstercat's wiki: it keeps the marks of most artists of bass music, also of those on other labels ---------------------
void fromLabelWiki(Net& net, const QString& who, const QString& name, Set& to)
{
    const QJsonObject all = net.json(QStringLiteral("https://monstercat.fandom.com/api.php"), {{"action", "query"}, {"format", "json"}, {"redirects", "1"}, {"generator", "images"}, {"gimlimit", "100"},
        {"prop", "imageinfo"}, {"iiprop", "url|size"}, {"iiurlwidth", "800"}, {"titles", who}}, 500).value(QStringLiteral("query")).toObject().value(QStringLiteral("pages")).toObject();
    struct Pick { int rank; QUrl url; };
    QList<Pick> picks;
    for (const QJsonValue& v : all) {
        const QJsonObject page = v.toObject(), info = page.value(QStringLiteral("imageinfo")).toArray().first().toObject();
        const QString title = page.value(QStringLiteral("title")).toString(), t = plainName(title);
        if (!t.contains(name) || !t.contains(QLatin1String("logo")) || (!to.shapes.empty() && ofSomethingElse(title.section(':', 1), name))) continue;
        const QUrl url(info.value(QStringLiteral("thumburl")).toString());
        if (!url.host().endsWith(QLatin1String(".nocookie.net")) && !url.host().endsWith(QLatin1String(".fandom.com"))) continue;
        static const QRegularExpression past(QStringLiteral("\\b(old|previous|former)\\b"), QRegularExpression::CaseInsensitiveOption);
        picks.append({past.match(title).hasMatch() ? 9 : t.contains(QLatin1String("new")) ? 0 : 1, url});
    }
    std::stable_sort(picks.begin(), picks.end(), [](const Pick& a, const Pick& b) { return a.rank < b.rank; });
    int kept = 0;
    for (const Pick& p : picks.mid(0, 5)) if (p.rank < 9 || !kept) kept += to.add(onlyTheMark(net.get(p.url, 8000, 6 << 20, 200)), p.url.toString());
}

// --- the artist's own site (its address, and the artist's other pages, from MusicBrainz) ------------------------------------
struct Pages { QStringList sites, guesses, handles; QString why; }; // handles: "instagram.com/dabinmusic"
Pages pagesOf(Net& net, const QString& who, const QString& name)
{
    Pages out;
    const QString base = QStringLiteral("https://musicbrainz.org/ws/2/artist/");
    const QJsonArray all = net.json(base, {{"query", "artist:\"" + QString(who).remove('"') + '"'}, {"fmt", "json"}, {"limit", "8"}}, 1100).value(QStringLiteral("artists")).toArray(); // their limit: one a second
    QString id;
    int best = -1, next = -1;
    for (const QJsonValue& v : all) {
        const QJsonObject a = v.toObject();
        if (plainName(a.value(QStringLiteral("name")).toString()) != name) continue;
        const int score = a.value(QStringLiteral("score")).toInt();
        if (best < 0) { best = score; id = a.value(QStringLiteral("id")).toString(); } else next = std::max(next, score);
    }
    if (id.isEmpty()) { out.why = QStringLiteral("not in MusicBrainz"); return out; }
    if (next > best - 5) { out.why = QStringLiteral("several artists have this name"); return out; }
    for (const QJsonValue& v : net.json(base + id, {{"inc", "url-rels"}, {"fmt", "json"}}, 1100).value(QStringLiteral("relations")).toArray()) {
        const QJsonObject r = v.toObject();
        if (r.value(QStringLiteral("ended")).toBool()) continue;
        const QUrl url(r.value(QStringLiteral("url")).toObject().value(QStringLiteral("resource")).toString());
        QString host = url.host().toLower();
        if (host.startsWith(QLatin1String("www."))) host.remove(0, 4);
        if (r.value(QStringLiteral("type")).toString() == QLatin1String("official homepage")) {
            const QString path = url.path() == QLatin1String("/") ? QString() : url.path();
            for (const QString& h : {url.host().toLower(), host, "www." + host}) if (const QString full = "https://" + h + path; !out.sites.contains(full)) out.sites << full; // some answer only with, others only without "www."
        } else if (QSet<QString>{"instagram.com", "twitter.com", "facebook.com", "soundcloud.com", "open.spotify.com"}.contains(host) && url.path().size() > 4)
            out.handles << host + (url.path().endsWith('/') ? url.path().chopped(1) : url.path()).toLower();
    }
    if (!out.handles.isEmpty()) for (const char* more : {"music", "official", ""}) out.guesses << "https://" + name + QLatin1String(more) + ".com"; // MusicBrainz knows no site of many: where it usually is
    out.why = QStringLiteral("no site known");
    return out;
}


// Which picture on the page is the mark? What its file, its description and its place on the page are called tells.
// must: a guessed address counts only if the page leads to one of the artist's known pages. False: there is no such site.
bool fromSite(Net& net, const QUrl& site, const QString& name, const QStringList& must, Set& to)
{
    QUrl at;
    const QString page = QString::fromUtf8(net.get(site, 9000, 3 << 20, 200, &at));
    if (page.isEmpty()) return false;
    if (!must.isEmpty() && std::none_of(must.begin(), must.end(), [&](const QString& h) { return page.contains(h, Qt::CaseInsensitive) || (h.startsWith(QLatin1String("twitter.com")) && page.contains(QString(h).replace(0, 11, QStringLiteral("//x.com")), Qt::CaseInsensitive)); })) return false;
    static const QRegularExpression tags(QStringLiteral("<(img|meta|link)\\b[^>]*>"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression parts(QStringLiteral("([\\w:-]+)\\s*=\\s*(?:\"([^\"]*)\"|'([^']*)')"));
    static const QSet<QString> goods{"jersey", "shirt", "tshirt", "tee", "tees", "hoodie", "hat", "beanie", "cap", "merch", "product", "products", "vinyl", "poster", "pillow", "pashmina", "flag", "sticker", "pin", "shorts",
        "jacket", "mockup", "spotify", "youtube", "instagram", "tiktok", "facebook", "twitter", "soundcloud", "apple", "bandsintown", "discord", "paypal", "visa", "shopify", "laylo", "records", "recordings", "label", "presents", "tour", "festival"};
    static const QSet<QString> plain{"logo", "logos", "wordmark", "black", "white", "light", "dark", "header", "site", "main", "final", "new", "web", "png", "webp", "jpg", "jpeg", "gif", "transparent", "full", "copy", "nav", "large", "small", "img", "image", "alt"};
    struct Pick { int score; QUrl url; bool own; };
    QList<Pick> picks;
    QList<QUrl> unnamed; // pictures that say nothing about themselves: only to find a better copy of the icon
    QUrl shown;          // what the page shows of itself to others
    for (auto it = tags.globalMatch(page); it.hasNext();) {
        const auto tag = it.next();
        QHash<QString, QString> a;
        for (auto p = parts.globalMatch(tag.captured(0)); p.hasNext();) { const auto m = p.next(); a[m.captured(1).toLower()] = (m.captured(2) + m.captured(3)).replace(QLatin1String("&amp;"), QLatin1String("&")); }
        const QString kind = tag.captured(1).toLower();
        QString src;
        int score = 0;
        if (kind == QLatin1String("img")) {
            for (const char* k : {"src", "data-src", "srcset", "data-srcset"}) if (src.isEmpty() || src.startsWith(QLatin1String("data:"))) src = a.value(QLatin1String(k)).trimmed().section(' ', 0, 0);
        } else if (kind == QLatin1String("meta") && a.value("property") == QLatin1String("og:image")) src = a.value("content");
        else if (kind == QLatin1String("link") && a.value("rel").startsWith(QLatin1String("apple-touch-icon"))) { src = a.value("href"); score = 1; }
        else if (kind == QLatin1String("link") && a.value("rel").contains(QLatin1String("icon"), Qt::CaseInsensitive) && a.value("href").section('?', 0, 0).endsWith(QLatin1String(".png"), Qt::CaseInsensitive)) { src = a.value("href"); score = 1; }
        if (src.isEmpty() || src.startsWith(QLatin1String("data:"))) continue;
        src.replace(QLatin1String("{width}"), QLatin1String("800"));
        QUrl url = at.resolved(QUrl(src));
        url.setScheme(QStringLiteral("https"));
        const QString file = QUrl::fromPercentEncoding(url.fileName().toUtf8()), alt = a.value("alt");
        if (file.endsWith(QLatin1String(".svg"), Qt::CaseInsensitive)) continue; // Qt's reader for drawings is not made for files from strangers
        const QStringList fileWords = wordsOf(file), altWords = wordsOf(alt);
        bool sold = false, own = plainName(file).contains(name) || plainName(alt).contains(name), general = true;
        for (const QString& w : fileWords + altWords) sold = sold || goods.contains(w);
        for (const QString& w : fileWords) { bool number; w.toInt(&number); general = general && (number || plain.contains(w)); }
        if (kind == QLatin1String("meta")) shown = url;
        if (sold || (!to.shapes.empty() && own && ofSomethingElse(file, name))) continue;
        const bool named = fileWords.contains("logo") || fileWords.contains("wordmark") || fileWords.contains("logos"), placed = (a.value("class") + ' ' + a.value("id")).contains(QLatin1String("logo"), Qt::CaseInsensitive);
        if (score == 0) {
            if (named) score += 4;
            if (plainName(file).contains(name)) score += 3;
            if (plainName(alt) == name || plainName(alt) == name + "logo") score += 3;
            if (placed) score += 3;
            if (url == shown && kind == QLatin1String("img") && own && plainName(alt).contains(name)) score += 2; // the name stands at the top of the page and stands for it
            if (score < 4 || !(own || placed || (named && general))) {
                if (kind == QLatin1String("img") && alt.isEmpty() && file.endsWith(QLatin1String(".png"), Qt::CaseInsensitive) && !unnamed.contains(url)) unnamed << url;
                continue;
            }
        }
        if (QUrlQuery q(url); q.hasQueryItem("width") || q.hasQueryItem("height")) { // a shop sends any size asked for
            for (const char* k : {"width", "height", "crop"}) q.removeAllQueryItems(QLatin1String(k));
            q.addQueryItem("width", "800");
            url.setQuery(q);
        }
        bool known = false;
        for (Pick& p : picks) if (p.url == url) { known = true; p.score = std::max(p.score, score); }
        if (!known) picks.append({score, url, own});
    }
    // Some put it there with a style sheet: url(…/wordmark.png).
    if (picks.isEmpty() || picks.first().score < 4) {
        static const QRegularExpression sheet(QStringLiteral("<link\\b[^>]*stylesheet[^>]*>"), QRegularExpression::CaseInsensitiveOption), href(QStringLiteral("href\\s*=\\s*[\"']([^\"']+)")), address(QStringLiteral("url\\(\\s*[\"']?([^\"')]+\\.(?:png|webp|jpe?g)[^\"')]*)"), QRegularExpression::CaseInsensitiveOption);
        QList<QPair<QUrl, QString>> sheets{{at, page}};
        int read = 0;
        for (auto it = sheet.globalMatch(page); it.hasNext() && read < 3;) {
            const QUrl css = at.resolved(QUrl(href.match(it.next().captured(0)).captured(1).replace(QLatin1String("&amp;"), QLatin1String("&"))));
            if (css.host() != at.host()) continue;
            ++read;
            sheets.append({css, QString::fromUtf8(net.get(css, 6000, 2 << 20, 100))});
        }
        for (const auto& [where, text] : sheets) for (auto it = address.globalMatch(text); it.hasNext();) {
            const QUrl url = where.resolved(QUrl(it.next().captured(1)));
            const QStringList w = wordsOf(QUrl::fromPercentEncoding(url.fileName().toUtf8()));
            bool sold = false, general = true;
            for (const QString& x : w) { bool number; x.toInt(&number); sold = sold || goods.contains(x); general = general && (number || plain.contains(x)); }
            if (!sold && (w.contains("logo") || w.contains("wordmark")) && (general || plainName(url.fileName()).contains(name))) picks.append({5, url, true});
        }
    }
    std::stable_sort(picks.begin(), picks.end(), [](const Pick& a, const Pick& b) { return a.score > b.score; });
    int kept = 0, icons = 0;
    for (const Pick& p : picks.mid(0, 8)) {
        if (to.full()) break;
        if (p.score > 1) { if (!kept || p.own) kept += to.add(onlyTheMark(net.get(p.url, 8000, 6 << 20, 200)), p.url.toString()); continue; } // after the first only what bears the name
        if (icons) continue;
        QImage icon = onlyTheMark(net.get(p.url, 8000, 6 << 20, 200));
        if (icon.isNull() || std::max(icon.width(), icon.height()) < 120) continue;
        ++icons;
        // Icons are often drawn thinner than the mark: is the same shape somewhere on the page, full?
        const Shape is = shapeOf(icon);
        QString source = p.url.toString();
        for (const QUrl& u : unnamed.mid(0, 6)) {
            const QImage other = onlyTheMark(net.get(u, 8000, 6 << 20, 200));
            if (other.isNull()) continue;
            const Shape o = shapeOf(other);
            if (std::max(o.wide / is.wide, is.wide / o.wide) < 1.2f && alike(o.body, is.body) > 0.85f) { icon = other; source = u.toString(); break; }
        }
        to.add(icon, source);
    }
    return true;
}

// Keeps the folder small: old "nothing found" notes go, and beyond kMost the fetched pictures not used for longest.
void tidy(const QString& folder)
{
    QDir dir(folder);
    const QDateTime now = QDateTime::currentDateTime();
    for (const QFileInfo& f : dir.entryInfoList({"*.none", "*.seen"}, QDir::Files)) if (f.lastModified().daysTo(now) >= 30) QFile::remove(f.filePath());
    QFileInfoList ours;
    qint64 sum = 0;
    for (const QFileInfo& f : dir.entryInfoList({"*.png"}, QDir::Files, QDir::Time | QDir::Reversed)) if (logoIsFetched(f.filePath())) { ours << f; sum += f.size(); }
    for (const QFileInfo& f : ours) { if (sum <= kMost) break; sum -= f.size(); QFile::remove(f.filePath()); }
}

} // namespace

bool logoIsFetched(const QString& file) { return !QImageReader(file).text(QLatin1String(kMark)).isEmpty(); }

void logoWasUsed(const QString& file)
{
    QFile f(file);
    if (logoIsFetched(file) && f.open(QIODevice::ReadWrite)) f.setFileTime(QDateTime::currentDateTime(), QFileDevice::FileModificationTime);
}

bool logosAsked(const QString& who)
{
    for (const char* end : {".none", ".seen"}) {
        const QString file = logosFolder() + '/' + plainName(who) + QLatin1String(end);
        if (QFile f(file); f.open(QIODevice::ReadOnly) && f.read(2) == kAsked && QFileInfo(file).lastModified().daysTo(QDateTime::currentDateTime()) < 30) return true;
    }
    return false;
}

int fetchLogos(const QString& who, QString* note, bool quick)
{
    auto say = [note](const QString& s) { if (note) *note = s; };
    const QString folder = logosFolder(), name = plainName(who);
    std::lock_guard<std::mutex> lock(oneAtATime);
    if (name.size() < 2 || logosAsked(who)) return 0;
    Net net;
    Set set;
    for (const QString& f : logosOf(who)) set.shapes.push_back(shapeOf(QImage(f)));
    const size_t before = set.shapes.size();
    fromAudioDb(net, who, name, set);
    if (!set.full()) fromWiki(net, who, name, set);
    if (!set.full() && !quick) fromLabelWiki(net, who, name, set);
    QString why = QStringLiteral("nothing found");
    if (!set.full() && !quick) {
        const Pages pages = pagesOf(net, who, name);
        why = pages.why;
        if (net.trouble) why = QStringLiteral("nothing found so far");
        bool there = false;
        for (const QString& site : pages.sites) if (!there) there = fromSite(net, QUrl(site), name, {}, set);
        for (const QString& site : pages.guesses) if (!there) there = fromSite(net, QUrl(site), name, pages.handles, set);
        if (there) why = QStringLiteral("nothing on its site");
    }
    QDir().mkpath(folder);
    QStringList from;
    int number = 1;
    for (Found& f : set.list) {
        QString file;
        do { file = folder + '/' + name + (number > 1 ? '~' + QString::number(number) : QString()) + ".png"; ++number; }
        while (QFileInfo::exists(file) || QFileInfo::exists(QString(file).replace(".png", ".jpg")) || QFileInfo::exists(QString(file).replace(".png", ".webp")));
        for (const QString& k : f.img.textKeys()) f.img.setText(k, QString()); // only the picture and where it came from
        f.img.setColorSpace(QColorSpace());
        f.img.setText(QLatin1String(kMark), f.source);
        QImageWriter out(file, "png");
        out.setCompression(90);
        if (!out.write(f.img)) { say(QStringLiteral("cannot write ") + file); return int(from.size()); }
        from << QStringLiteral("%1 (%2x%3)").arg(QUrl(f.source).host()).arg(f.img.width()).arg(f.img.height());
    }
    const bool any = before + set.list.size() > 0;
    if (!net.trouble || set.full()) { // remembered; if something did not answer, it is asked again another time
        if (any) QFile::remove(folder + '/' + name + ".none");
        if (QFile f(folder + '/' + name + (any ? ".seen" : ".none")); f.open(QIODevice::WriteOnly)) f.write(kAsked + why.toUtf8());
    }
    tidy(folder);
    if (!from.isEmpty()) say(QStringLiteral("%1: %2").arg(who, from.join(QStringLiteral(", "))));
    else say(who + (any ? QStringLiteral(": no more than before") : ": none (" + why + ')') + (net.trouble ? QStringLiteral("; not all places answered") : QString()));
    return int(from.size());
}

// ---- Covers, for songs whose program shows none (the user agreed on 2026-12-20) ----
namespace {
// "Song (feat. X) [Remix]" -> "song"; only what both sides surely share is compared.
QString bareTitle(QString t)
{
    static const QRegularExpression extra(QStringLiteral("\\s*[\\(\\[\uff08\u3010].*$|\\s+-\\s+.*$"));
    t.remove(extra);
    return plainName(t);
}
bool sameSong(const QString& title0, const QString& artist0, const QString& theirTitle0, const QString& theirArtist0)
{
    const QString title = simplifiedChinese(title0), artist = simplifiedChinese(artist0), theirTitle = simplifiedChinese(theirTitle0), theirArtist = simplifiedChinese(theirArtist0);
    const QString a = bareTitle(title), b = bareTitle(theirTitle);
    if (a.isEmpty() || b.isEmpty() || (a != b && !(a.size() >= 4 && b.startsWith(a)) && !(b.size() >= 4 && a.startsWith(b)))) return false;
    const QString them = plainName(theirArtist);
    for (const QString& who : artistsOf(artist)) {
        const QString w = plainName(who);
        if (w.size() >= 2 && (them.contains(w) || (them.size() >= 2 && w.contains(them)))) return true;
    }
    return false;
}
bool hasHan(const QString& s) { for (const QChar c : s) if (c.unicode() >= 0x3040 && c.unicode() <= 0x9fff) return true; return false; }
}

QByteArray fetchCover(const QString& title, const QString& artist, QString* note)
{
    static std::mutex m;
    static QHash<QString, QByteArray> known; // this run only: nothing is kept on the disk
    const QString key = title + QLatin1Char('\n') + artist;
    { std::lock_guard<std::mutex> g(m); if (known.contains(key)) { if (note) *note = QStringLiteral("cover: asked before"); return known.value(key); } }
    Net net;
    QByteArray found;
    QString from;
    // Apple's shop search: the one the most songs are in (the Chinese shop too, for Chinese names). No key, no account.
    QStringList shops{QStringLiteral("us")};
    if (hasHan(title + artist)) shops = QStringList{QStringLiteral("tw"), QStringLiteral("hk"), QStringLiteral("us")}; // its Chinese shop gives no answers to this search
    for (const QString& shop : shops) {
        const QJsonObject o = net.json(QStringLiteral("https://itunes.apple.com/search"), {{"term", artist.section(QStringLiteral(" \u2014 "), 0, 0) + QLatin1Char(' ') + title}, {"media", "music"}, {"entity", "song"}, {"limit", "15"}, {"country", shop}}, 3000, 5000);
        for (const auto v : o.value(QLatin1String("results")).toArray()) {
            const QJsonObject r = v.toObject();
            if (!sameSong(title, artist, r.value(QLatin1String("trackName")).toString(), r.value(QLatin1String("artistName")).toString())) continue;
            QString art = r.value(QLatin1String("artworkUrl100")).toString();
            if (art.isEmpty()) continue;
            art.replace(QLatin1String("100x100bb"), QLatin1String("1000x1000bb"));
            found = net.get(QUrl(art), 8000, 8 << 20, 0);
            if (!found.isEmpty()) { from = QStringLiteral("Apple (%1)").arg(shop); break; }
        }
        if (!found.isEmpty()) break;
    }
    // Deezer's open search, no key either.
    if (found.isEmpty()) {
        const QJsonObject o = net.json(QStringLiteral("https://api.deezer.com/search"), {{"q", QStringLiteral("artist:\"%1\" track:\"%2\"").arg(artistsOf(artist).value(artistsOf(artist).size() > 1 ? 1 : 0), title)}, {"limit", "15"}}, 1000, 5000);
        for (const auto v : o.value(QLatin1String("data")).toArray()) {
            const QJsonObject r = v.toObject();
            if (!sameSong(title, artist, r.value(QLatin1String("title")).toString(), r.value(QLatin1String("artist")).toObject().value(QLatin1String("name")).toString())) continue;
            const QString art = r.value(QLatin1String("album")).toObject().value(QLatin1String("cover_xl")).toString();
            if (art.isEmpty()) continue;
            found = net.get(QUrl(art), 8000, 8 << 20, 0);
            if (!found.isEmpty()) { from = QStringLiteral("Deezer"); break; }
        }
    }
    if (!found.isEmpty() && QImage::fromData(found).isNull()) found.clear();
    if (note) *note = found.isEmpty() ? (net.trouble ? QStringLiteral("cover: no answer") : QStringLiteral("cover: none found")) : QStringLiteral("cover: from ") + from;
    if (!net.trouble || !found.isEmpty()) { std::lock_guard<std::mutex> g(m); known.insert(key, found); }
    return found;
}
