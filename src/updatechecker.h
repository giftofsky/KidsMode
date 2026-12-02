#pragma once

#include <QFile>
#include <QJsonObject>
#include <QObject>
#include <QString>

class QNetworkAccessManager;
class QNetworkReply;

// The record behind update.json: the last check and the offered version, so the launcher can
// show its dot from yesterday's result on a machine that is offline today. A cache, not
// evidence - every field may be stale, and the parent page re-arms the truth on the next check.
struct UpdateInfo
{
    qint64 lastCheckEpoch = 0;
    QString availableVersion; // "0.6.0" without the "v"; empty = no update known
    QString assetUrl;         // https download URL for KidsMode-Setup.exe
    QString sha256;           // lowercase hex; empty when GitHub sent no digest

    // The cache is a cache, not evidence: an offer at or below currentVersion is dropped here,
    // so a successful update clears its own dot and an edited file can never offer a downgrade.
    static UpdateInfo load(const QString &path, const QString &currentVersion);
    bool save(const QString &path) const;

    QJsonObject toJson() const;
    static UpdateInfo fromJson(const QJsonObject &object);

    static QString defaultPath();

    // The whole decision, headless: GitHub's /releases/latest JSON plus the running version in,
    // what to offer out (empty availableVersion = up to date or nothing downloadable).
    static UpdateInfo parseReleaseJson(const QByteArray &json, const QString &currentVersion);

    static QString fileSha256(const QString &path);
};

// The app's one and only network use: one anonymous GET a day, and a download that starts only
// when a parent presses the button. Failures come back as signals and go to the log - offline is
// a normal day for a kid's laptop, and the kid sees nothing either way.
class UpdateChecker : public QObject
{
    Q_OBJECT
public:
    explicit UpdateChecker(QObject *parent = nullptr);

    void check(const QString &currentVersion);
    void download(const UpdateInfo &info);
    void cancelDownload();
    QString downloadPath() const;

signals:
    void checked(const UpdateInfo &info, bool networkOk);
    void downloadProgress(int percent);
    void downloadReady(bool ok, const QString &message);

private:
    QNetworkAccessManager *m_net = nullptr;
    QNetworkReply *m_reply = nullptr;
    QFile m_file;
    QString m_sha256Expected;
    bool m_cancelled = false;
};
