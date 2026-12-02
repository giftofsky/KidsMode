#include "updatechecker.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>
#include <QVersionNumber>

namespace {

// The other end of this URL is release.ps1: the same repo, the same asset name. "latest" skips
// drafts and prereleases, so marking an rc as a prerelease is a built-in opt-out channel.
const char kReleaseApi[] = "https://api.github.com/repos/giftofsky/KidsMode/releases/latest";
const char kAssetName[] = "KidsMode-Setup.exe";

QString stripped(const QString &value, const QString &prefix)
{
    QString copy = value;
    if (copy.startsWith(prefix))
        copy.remove(0, prefix.size());
    return copy;
}

} // namespace

QString UpdateInfo::defaultPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/update.json");
}

QJsonObject UpdateInfo::toJson() const
{
    return QJsonObject{
        {QStringLiteral("lastCheckEpoch"), static_cast<double>(lastCheckEpoch)},
        {QStringLiteral("availableVersion"), availableVersion},
        {QStringLiteral("assetUrl"), assetUrl},
        {QStringLiteral("sha256"), sha256},
    };
}

UpdateInfo UpdateInfo::fromJson(const QJsonObject &object)
{
    UpdateInfo info;
    info.lastCheckEpoch =
        static_cast<qint64>(object.value(QStringLiteral("lastCheckEpoch")).toDouble());
    info.availableVersion = object.value(QStringLiteral("availableVersion")).toString();
    info.assetUrl = object.value(QStringLiteral("assetUrl")).toString();
    info.sha256 = object.value(QStringLiteral("sha256")).toString();
    return info;
}

UpdateInfo UpdateInfo::load(const QString &path, const QString &currentVersion)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    if (!document.isObject())
        return {};
    UpdateInfo info = fromJson(document.object());
    // Same rule parseReleaseJson applies to a live answer, applied to the cache: not newer
    // (or unparseable) is no offer. This is what clears the dot right after an update,
    // instead of leaving it up to the next check up to 20 h later.
    if (!info.availableVersion.isEmpty()
        && QVersionNumber::fromString(info.availableVersion)
               <= QVersionNumber::fromString(currentVersion))
        return {};
    return info;
}

bool UpdateInfo::save(const QString &path) const
{
    QDir().mkpath(QFileInfo(path).absolutePath());

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    file.write(QJsonDocument(toJson()).toJson(QJsonDocument::Indented));
    return file.commit();
}

UpdateInfo UpdateInfo::parseReleaseJson(const QByteArray &json, const QString &currentVersion)
{
    UpdateInfo info;

    const QJsonDocument document = QJsonDocument::fromJson(json);
    if (!document.isObject())
        return info;
    const QJsonObject root = document.object();

    // GitHub tags releases "v0.6.0"; QVersionNumber wants the plain number. A version we cannot
    // parse is never "newer", so a weird tag can never push a bad update or a downgrade.
    const QVersionNumber latest =
        QVersionNumber::fromString(stripped(root.value(QStringLiteral("tag_name")).toString(),
                                            QStringLiteral("v")));
    if (latest.isNull() || latest <= QVersionNumber::fromString(currentVersion))
        return info;

    for (const QJsonValue &value : root.value(QStringLiteral("assets")).toArray()) {
        const QJsonObject asset = value.toObject();
        if (asset.value(QStringLiteral("name")).toString().compare(
                QLatin1String(kAssetName), Qt::CaseInsensitive)
            != 0)
            continue;
        const QString url = asset.value(QStringLiteral("browser_download_url")).toString();
        if (!url.startsWith(QLatin1String("https:")))
            return info; // TLS or nothing
        info.availableVersion = latest.toString();
        info.assetUrl = url;
        // The API has carried the asset's own digest since 2025, as "sha256:<hex>". An empty
        // digest is accepted (TLS still authenticates the server) and goes to the log.
        info.sha256 =
            stripped(asset.value(QStringLiteral("digest")).toString(), QStringLiteral("sha256:"))
                .toLower();
        return info;
    }
    return info; // a newer tag without a downloadable setup offers nothing
}

QString UpdateInfo::fileSha256(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&file))
        return {};
    return QString::fromLatin1(hash.result().toHex());
}

UpdateChecker::UpdateChecker(QObject *parent)
    : QObject(parent)
    , m_net(new QNetworkAccessManager(this))
{
}

void UpdateChecker::check(const QString &currentVersion)
{
    if (m_reply)
        return; // one request at a time; the UI cannot overlap a check and a download anyway

    QNetworkRequest request{QUrl(QLatin1String(kReleaseApi))};
    // GitHub's API answers 403 to a request without a User-Agent. Anonymous: 60 hits/hour/IP,
    // and this is one per day. No token ever ships inside the app.
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("KidsMode"));
    request.setTransferTimeout(3000); // the launcher must never wait on a slow network

    m_reply = m_net->get(request);
    connect(m_reply, &QNetworkReply::finished, this, [this, currentVersion] {
        QNetworkReply *reply = m_reply;
        m_reply = nullptr;
        reply->deleteLater();

        const bool ok = reply->error() == QNetworkReply::NoError;
        emit checked(ok ? UpdateInfo::parseReleaseJson(reply->readAll(), currentVersion)
                        : UpdateInfo{},
                     ok);
    });
}

void UpdateChecker::download(const UpdateInfo &info)
{
    if (m_reply || info.assetUrl.isEmpty() || !info.assetUrl.startsWith(QLatin1String("https:")))
        return;

    m_sha256Expected = info.sha256;
    m_cancelled = false;
    m_file.setFileName(QDir::temp().filePath(
        QStringLiteral("KidsMode-Setup-%1.exe").arg(info.availableVersion)));
    if (!m_file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        emit downloadReady(false, tr("Could not write the download."));
        return;
    }

    QNetworkRequest request{QUrl(info.assetUrl)};
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("KidsMode"));
    request.setTransferTimeout(30000); // stall timeout: a slow line may take minutes, a dead one not

    m_reply = m_net->get(request);
    connect(m_reply, &QNetworkReply::readyRead, this, [this] {
        m_file.write(m_reply->readAll());
    });
    connect(m_reply, &QNetworkReply::downloadProgress, this,
            [this](qint64 done, qint64 total) {
                if (total > 0)
                    emit downloadProgress(static_cast<int>(done * 100 / total));
            });
    connect(m_reply, &QNetworkReply::finished, this, [this] {
        QNetworkReply *reply = m_reply;
        m_reply = nullptr;
        reply->deleteLater();
        m_file.close();

        const QString path = m_file.fileName();
        if (reply->error() != QNetworkReply::NoError) {
            m_file.remove();
            emit downloadReady(false, m_cancelled ? tr("Update cancelled.")
                                                  : tr("The download failed. Try again later."));
            return;
        }
        if (!m_sha256Expected.isEmpty() && UpdateInfo::fileSha256(path) != m_sha256Expected) {
            m_file.remove(); // truncated, corrupted, or not what the release page promised
            emit downloadReady(false, tr("The download did not match its checksum."));
            return;
        }
        emit downloadReady(true, path);
    });
}

void UpdateChecker::cancelDownload()
{
    if (!m_reply)
        return;
    m_cancelled = true;
    m_reply->abort();
}

QString UpdateChecker::downloadPath() const
{
    return m_file.fileName();
}
