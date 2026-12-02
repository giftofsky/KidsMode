#include "updatechecker.h"

#include <QTemporaryDir>
#include <QTest>

namespace {

// A trimmed shape of the real /releases/latest response (the field names are what matter).
QByteArray releaseJson(const QString &tag,
                       const QString &url = QStringLiteral("https://objects.example/KidsMode-Setup.exe"),
                       const QString &digest = QStringLiteral("sha256:AA55"))
{
    QString asset = QString::fromLatin1(R"({"name":"KidsMode-Setup.exe","browser_download_url":"%1")");
    asset = asset.arg(url);
    if (!digest.isEmpty())
        asset += QString::fromLatin1(",\"digest\":\"%1\"").arg(digest);
    asset += QLatin1Char('}');
    const QString other = QString::fromLatin1(R"({"name":"Source code.zip","browser_download_url":"https://x/y"})");
    return QString::fromLatin1(R"({"tag_name":"%1","prerelease":false,"assets":[%2,%3]})")
        .arg(tag, asset, other)
        .toUtf8();
}
} // namespace

class TestUpdate : public QObject
{
    Q_OBJECT

private slots:
    void parsesNewerRelease();
    void missingDigestIsAccepted();
    void notNewerOffersNothing();
    void refusesInsecureUrl();
    void newerTagWithoutAssetOffersNothing();
    void malformedJsonOffersNothing();
    void roundTrip();
    void cachedOfferNotNewerIsDropped();
    void missingFileIsEmpty();
    void fileSha256();
};

void TestUpdate::parsesNewerRelease()
{
    const UpdateInfo info =
        UpdateInfo::parseReleaseJson(releaseJson(QStringLiteral("v0.6.0")),
                                     QStringLiteral("0.5.0"));
    QCOMPARE(info.availableVersion, QStringLiteral("0.6.0")); // the "v" is stripped
    QCOMPARE(info.assetUrl, QStringLiteral("https://objects.example/KidsMode-Setup.exe"));
    QCOMPARE(info.sha256, QStringLiteral("aa55")); // prefix stripped, lowercased
}

void TestUpdate::missingDigestIsAccepted()
{
    const UpdateInfo info = UpdateInfo::parseReleaseJson(
        releaseJson(QStringLiteral("v0.6.0"),
                    QStringLiteral("https://objects.example/KidsMode-Setup.exe"), {}),
        QStringLiteral("0.5.0"));
    QCOMPARE(info.availableVersion, QStringLiteral("0.6.0"));
    QVERIFY(info.sha256.isEmpty());
}

void TestUpdate::notNewerOffersNothing()
{
    const QString current = QStringLiteral("0.5.0");
    QVERIFY(UpdateInfo::parseReleaseJson(releaseJson(QStringLiteral("v0.5.0")), current)
                .availableVersion
                .isEmpty());
    QVERIFY(UpdateInfo::parseReleaseJson(releaseJson(QStringLiteral("v0.4.0")), current)
                .availableVersion
                .isEmpty());
    // QVersionNumber reads "v0.6" and "0.6.0" as equal, so a short tag never nags.
    QVERIFY(UpdateInfo::parseReleaseJson(releaseJson(QStringLiteral("v0.6")),
                                         QStringLiteral("0.6.0"))
                .availableVersion
                .isEmpty());
}

void TestUpdate::refusesInsecureUrl()
{
    const UpdateInfo info = UpdateInfo::parseReleaseJson(
        releaseJson(QStringLiteral("v0.6.0"), QStringLiteral("http://objects.example/x.exe")),
        QStringLiteral("0.5.0"));
    QVERIFY(info.availableVersion.isEmpty()); // TLS or nothing
}

void TestUpdate::newerTagWithoutAssetOffersNothing()
{
    const QByteArray json =
        R"({"tag_name":"v0.6.0","assets":[{"name":"notes.txt","browser_download_url":"https://x/n"}]})";
    QVERIFY(UpdateInfo::parseReleaseJson(json, QStringLiteral("0.5.0")).availableVersion.isEmpty());
}

void TestUpdate::malformedJsonOffersNothing()
{
    QVERIFY(UpdateInfo::parseReleaseJson("not json", QStringLiteral("0.5.0")).availableVersion
                .isEmpty());
    QVERIFY(UpdateInfo::parseReleaseJson("{}", QStringLiteral("0.5.0")).availableVersion.isEmpty());
}

void TestUpdate::roundTrip()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("update.json"));

    UpdateInfo info;
    info.lastCheckEpoch = 1795600000;
    info.availableVersion = QStringLiteral("0.6.0");
    info.assetUrl = QStringLiteral("https://objects.example/KidsMode-Setup.exe");
    info.sha256 = QStringLiteral("aa55");
    QVERIFY(info.save(path));

    const UpdateInfo loaded = UpdateInfo::load(path, QStringLiteral("0.5.0"));
    QCOMPARE(loaded.lastCheckEpoch, info.lastCheckEpoch);
    QCOMPARE(loaded.availableVersion, info.availableVersion);
    QCOMPARE(loaded.assetUrl, info.assetUrl);
    QCOMPARE(loaded.sha256, info.sha256);
}

void TestUpdate::cachedOfferNotNewerIsDropped()
{
    // The cache is trusted only for "when did we last ask", never for "is it an upgrade":
    // after a successful update (or from an edited file) an offer at or below the running
    // version must read as no offer at all.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("update.json"));

    UpdateInfo info;
    info.lastCheckEpoch = 1795600000;
    info.availableVersion = QStringLiteral("0.4.0");
    info.assetUrl = QStringLiteral("https://objects.example/KidsMode-Setup.exe");
    QVERIFY(info.save(path));
    QVERIFY(UpdateInfo::load(path, QStringLiteral("0.5.0")).availableVersion.isEmpty());

    info.availableVersion = QStringLiteral("0.5.0"); // equal is not newer either
    QVERIFY(info.save(path));
    QVERIFY(UpdateInfo::load(path, QStringLiteral("0.5.0")).availableVersion.isEmpty());
}

void TestUpdate::missingFileIsEmpty()
{
    const UpdateInfo info = UpdateInfo::load(
        QStringLiteral("Z:/definitely-not-here/update.json"), QStringLiteral("0.5.0"));
    QCOMPARE(info.lastCheckEpoch, qint64(0));
    QVERIFY(info.availableVersion.isEmpty());
}

void TestUpdate::fileSha256()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("abc.bin"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("abc");
    file.close();
    // The published test vector for the three bytes a-b-c.
    QCOMPARE(UpdateInfo::fileSha256(path),
             QStringLiteral("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    QVERIFY(UpdateInfo::fileSha256(dir.filePath(QStringLiteral("missing.bin"))).isEmpty());
}

QTEST_GUILESS_MAIN(TestUpdate)
#include "tst_update.moc"
