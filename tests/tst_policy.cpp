#include "policy.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

class TestPolicy : public QObject
{
    Q_OBJECT

private slots:
    void roundTrip();
    void breakDefaults();
    void missingFileIsNotOk();
    void malformedFileIsNotOk();
    void startMenuParsing();
    void friendlyNames();
    void shownNameOverride();
};

void TestPolicy::roundTrip()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("policy.json"));

    Policy policy;
    policy.budgetSeconds = 2700;
    policy.breakEverySeconds = 1200;
    policy.breakSeconds = 240;
    policy.pinSalt = QByteArray(16, '\x01');
    policy.pinHash = QByteArray(32, '\x02');
    policy.pinIterations = 100000;
    policy.apps = {AppTile{QStringLiteral("Game"), QStringLiteral("C:/Games/game.exe"),
                           QStringLiteral("-fullscreen")}};

    QVERIFY(policy.save(path));

    bool ok = false;
    const Policy loaded = Policy::load(path, &ok);
    QVERIFY(ok);
    QCOMPARE(loaded.budgetSeconds, 2700);
    QCOMPARE(loaded.breakEverySeconds, 1200);
    QCOMPARE(loaded.breakSeconds, 240);
    QCOMPARE(loaded.pinSalt, policy.pinSalt);
    QCOMPARE(loaded.pinHash, policy.pinHash);
    QCOMPARE(loaded.pinIterations, 100000);
    QCOMPARE(loaded.apps.size(), 1);
    QCOMPARE(loaded.apps.at(0).name, QStringLiteral("Game"));
    QCOMPARE(loaded.apps.at(0).exePath, QStringLiteral("C:/Games/game.exe"));
    QCOMPARE(loaded.apps.at(0).args, QStringLiteral("-fullscreen"));
}

// An older policy.json has no break keys, so the child gets the wellbeing default rather than no
// breaks. A parent who switched breaks off stays off, and a hand-edited file cannot make a break
// so short the page flashes past.
void TestPolicy::breakDefaults()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("policy.json"));

    // QVERIFY cannot be used inside a lambda that returns a value, so the parse flag is kept and
    // checked at each call: a file that failed to parse would hand back the defaults and the
    // "missing keys" asserts below would pass for the wrong reason.
    bool ok = false;
    auto loadText = [&](const QByteArray &json) {
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly))
            return Policy{};
        file.write(json);
        file.close();
        return Policy::load(path, &ok);
    };

    const Policy fresh = loadText(R"({"budgetSeconds":600})");
    QVERIFY(ok);
    QCOMPARE(fresh.breakEverySeconds, 1800);
    QCOMPARE(fresh.breakSeconds, 300);

    QCOMPARE(loadText(R"({"breakEverySeconds":0,"breakSeconds":300})").breakEverySeconds, 0);
    QVERIFY(ok);
    QCOMPARE(loadText(R"({"breakEverySeconds":1800,"breakSeconds":0})").breakSeconds, 300);
    QVERIFY(ok);
    QCOMPARE(loadText(R"({"breakEverySeconds":-5})").breakEverySeconds, 0);
    QVERIFY(ok);
}

void TestPolicy::missingFileIsNotOk()
{
    QTemporaryDir dir;
    bool ok = true;
    Policy::load(dir.filePath(QStringLiteral("nope.json")), &ok);
    QVERIFY(!ok);
}

void TestPolicy::malformedFileIsNotOk()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("broken.json"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("{not json");
    file.close();

    bool ok = true;
    Policy::load(path, &ok);
    QVERIFY(!ok);
}

void TestPolicy::startMenuParsing()
{
    const QString output = QStringLiteral(
        "Coloring Games\tRVAppStudios.Coloring_f5kf90dqd2yjg!App\n"
        "Paint.NET\tD:\\Program Files\\Paint.NET\\paintdotnet.exe\n"
        "Google Chrome\tChrome\n"
        "Control Panel\tMicrosoft.Windows.ControlPanel\n"
        "Uninstall Old App\tC:\\Old\\uninstall.exe\n"
        "Paint\tC:\\Program Files\\Paint\\mspaint.exe\n"
        "broken line without tab\n");

    const QList<AppTile> apps = parseStartMenuApps(output);
    QCOMPARE(apps.size(), 3);
    QCOMPARE(apps.at(0).name, QStringLiteral("Coloring Games"));
    QCOMPARE(apps.at(0).exePath, QStringLiteral("C:\\Windows\\explorer.exe"));
    QCOMPARE(apps.at(0).args,
             QStringLiteral("shell:AppsFolder\\RVAppStudios.Coloring_f5kf90dqd2yjg!App"));
    QCOMPARE(apps.at(1).name, QStringLiteral("Paint"));
    QCOMPARE(apps.at(1).exePath, QDir::toNativeSeparators(QStringLiteral("C:\\Program Files\\Paint\\mspaint.exe")));
    QVERIFY(apps.at(1).args.isEmpty());
    QCOMPARE(apps.at(2).name, QStringLiteral("Paint.NET"));
}

void TestPolicy::friendlyNames()
{
    QCOMPARE(friendlyName(QStringLiteral("Math Kids: Math Games For Kids")),
             QStringLiteral("Math Kids"));
    QCOMPARE(friendlyName(QStringLiteral("Coloring Games: Coloring Book & Painting")),
             QStringLiteral("Coloring Games"));
    QCOMPARE(friendlyName(QStringLiteral("Candy Swipe for Kids Free")),
             QStringLiteral("Candy Swipe"));
    QCOMPARE(friendlyName(QStringLiteral("Solitaire \u2013 Casual Card Games")),
             QStringLiteral("Solitaire"));
    QCOMPARE(friendlyName(QStringLiteral("  Wild   Spaces  here ")),
             QStringLiteral("Wild Spaces here"));
    // nothing to take away, and a one-word name is never eaten by the boilerplate strip
    QCOMPARE(friendlyName(QStringLiteral("Minecraft Education Edition")),
             QStringLiteral("Minecraft Education Edition"));
    QCOMPARE(friendlyName(QStringLiteral("Free")), QStringLiteral("Free"));
    // an all-lower-case name is a shortcut, not a label; anything already cased is untouched
    QCOMPARE(friendlyName(QStringLiteral("chrome")), QStringLiteral("Chrome"));
    QCOMPARE(friendlyName(QStringLiteral("paint net")), QStringLiteral("Paint Net"));
    QCOMPARE(friendlyName(QStringLiteral("iPhone Games")), QStringLiteral("iPhone Games"));
    QCOMPARE(friendlyName(QStringLiteral("Paint.NET")), QStringLiteral("Paint.NET"));
    QVERIFY(friendlyName(QString()).isEmpty());
}

void TestPolicy::shownNameOverride()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("policy.json"));

    Policy policy;
    policy.pinHash = QByteArray(32, '\x02');
    policy.apps = {
        AppTile{QStringLiteral("Coloring Games: Coloring Book & Painting"),
                QStringLiteral("C:/a.exe"), QString(), QStringLiteral("Coloring & Painting")},
        AppTile{QStringLiteral("Math Kids: Math Games For Kids"), QStringLiteral("C:/b.exe")},
    };
    QVERIFY(policy.save(path));

    const Policy loaded = Policy::load(path);
    QCOMPARE(loaded.apps.size(), 2);
    QCOMPARE(loaded.apps.at(0).label(), QStringLiteral("Coloring & Painting"));
    QCOMPARE(loaded.apps.at(1).shownName, QString());
    QCOMPARE(loaded.apps.at(1).label(), QStringLiteral("Math Kids"));
}

QTEST_GUILESS_MAIN(TestPolicy)
#include "tst_policy.moc"
