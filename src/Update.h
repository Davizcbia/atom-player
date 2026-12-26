#pragma once
#include <QByteArray>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <functional>
#include <memory>

class QNetworkAccessManager;
class QNetworkReply;

// New versions of the program. What there is stands in update.json at the newest release on GitHub: the version, the package, its size
// and its SHA-256. Both come over HTTPS, and a package that is not exactly that one is thrown away; like the launcher's updates it is
// not signed, so whoever holds the GitHub account holds the updates. By itself it only tells; it can also fetch the
// package and put it in place when the program ends. Turned off it never touches the network: only the button still asks.
//
// Files are put in place by renaming: Windows lets that be done to files in use. What was there goes to update/previous and can be
// brought back. Only a copy made as a release (release.txt beside the program, with the program's own fingerprint) may be changed:
// one that somebody built is only told about.
class Update : public QObject {
public:
    enum Mode { Off, Tell, Fetch, Install };
    enum State { Idle, Asking, Newest, Found, Fetching, Ready, Installed, Failed };
    struct Offer { QString version, date, page, package, sha; QStringList zh, en; qint64 size = 0; bool whole = true; }; // whole: the small package will do for this copy
    explicit Update(const QString& folder);
    ~Update() override;

    Mode mode = Tell;
    QString skip;                      // this version is not wanted
    qint64 last = 0;                   // when it was last asked (seconds since 1970)
    std::function<void()> changed;     // something to show, or skip or last are others
    void begin();                      // at once when the program starts: undoes an update that was broken off, remembers what was found last time. No network
    void setMode(Mode m);              // turned off: what is under way by itself is broken off
    void tick();                       // now and then: once a day it asks
    void check(bool byHand);
    void fetch(bool byHand = false);
    void leave(bool windowsEnds);      // the program ends: puts in place what is ready, if that is wished
    bool install(QString* why = nullptr);
    bool goBack(QString* why = nullptr);
    void told(const QString& why) { error_ = why; set(Failed); } // it could not be put in place
    bool canGoBack() const;
    QString previous() const;          // which version that would be
    bool own() const { return own_; }  // built by somebody, not a release
    bool news() const { return (state_ == Found || state_ == Fetching || state_ == Ready) && mode != Off && offer_.version != skip; }
    State state() const { return state_; }
    int part() const { return part_; } // per cent fetched
    const Offer& offer() const { return offer_; }
    const QString& error() const { return error_; }
    const QString& came() const { return came_; } // the version this one replaced, right after an update
    static QString version();
    static bool newer(const QString& a, const QString& b);

private:
    void fail(const QString& why, bool quiet = false);
    void take(const QByteArray& list, bool kept = false); // kept: from the disk, not from the net
    void quiet() { set(offer_.version.isEmpty() ? Idle : Found); } // nothing new: what was found before stays found
    bool whole(QString* why);          // no install stands half done, or it could be undone now
    bool ready(const QString& file, QString* why);
    bool unpack(const QString& file, QString* why);
    bool undo(const QString& journal);
    bool alone() const;
    void set(State s) { state_ = s; if (changed) changed(); }
    QString folder_, at_;              // the program's; update/ in it
    QString from_;                     // where the newest release is
    std::unique_ptr<QNetworkAccessManager> net_;
    QNetworkReply* reply_ = nullptr;
    bool own_ = true, byHand_ = false, fetchByHand_ = false; // byHand_: somebody waits for the answer
    State state_ = Idle;
    int part_ = 0;
    Offer offer_;
    QString error_, came_;
};
