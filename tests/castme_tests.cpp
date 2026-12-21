#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

#include "cursor.h"
#include "daemon.h"
#include "mouse.h"
#include "reset.h"
#include "displays.h"
#include "theme.h"
#include "translator.h"

static const char *twoDisplays = R"([
  {"id":0,"name":"eDP-1","description":"Laptop panel","width":2560,"height":1440,"scale":1.6,"disabled":false,"mirrorOf":"none"},
  {"id":1,"name":"HDMI-A-1","description":"TV","width":3840,"height":2160,"scale":1.6,"disabled":false,"mirrorOf":"none"}
])";

class CastmeTests : public QObject {
    Q_OBJECT

private slots:
    void parsesMonitorsAndSkipsFallback()
    {
        QByteArray json = twoDisplays;
        json.replace("\n])", ",\n{\"id\":2,\"name\":\"FALLBACK\",\"disabled\":false,\"mirrorOf\":\"none\"}])");
        const auto monitors = Displays::parse(json);
        QCOMPARE(monitors.size(), 2);
        QVERIFY(monitors[0].internal);
        QVERIFY(!monitors[1].internal);
        QVERIFY(monitors[1].mirrorOf.isEmpty());
    }

    void detectsEachArrangement()
    {
        auto monitors = Displays::parse(twoDisplays);
        QCOMPARE(Displays::detectMode(monitors), QString("extend"));
        monitors[1].mirrorOf = "0";
        QCOMPARE(Displays::detectMode(monitors), QString("mirror"));
        monitors[1].mirrorOf.clear();
        monitors[1].disabled = true;
        QCOMPARE(Displays::detectMode(monitors), QString("internal"));
        monitors[1].disabled = false;
        monitors[0].disabled = true;
        QCOMPARE(Displays::detectMode(monitors), QString("external"));
        QCOMPARE(Displays::detectMode(monitors.mid(0, 1)), QString("single"));
    }

    void connectModeDefaultsToMirror()
    {
        QTemporaryDir dir;
        Displays displays("/nonexistent", dir.filePath("castme.conf"));
        QCOMPARE(displays.connectMode(), QString("mirror"));
        displays.setConnectMode("extend");
        QCOMPARE(Displays(QString("/nonexistent"), dir.filePath("castme.conf")).connectMode(), QString("extend"));
        displays.setConnectMode("nonsense");
        QCOMPARE(displays.connectMode(), QString("extend"));
    }

    void appliesRulesInSafeOrder()
    {
        QTemporaryDir dir;
        const auto hyprctl = fakeHyprctl(dir, twoDisplays);
        Displays displays(hyprctl, dir.filePath("castme.conf"));
        displays.refresh();
        QVERIFY(displays.hasExternal());

        const auto mirror = displays.rulesFor("mirror", "right");
        QCOMPARE(mirror.size(), 2);
        QVERIFY(mirror[1].contains("output = \"HDMI-A-1\""));
        QVERIFY(mirror[1].contains("mirror = \"eDP-1\""));
        QVERIFY(mirror[1].contains("disabled = false"));

        const auto extend = displays.rulesFor("extend", "left");
        QVERIFY(extend[1].contains("position = \"auto-left\""));
        QVERIFY(extend[1].contains("mirror = \"\""));

        // The TV goes on before the laptop goes off.
        const auto external = displays.rulesFor("external", "right");
        QVERIFY(external[0].contains("HDMI-A-1") && external[0].contains("disabled = false"));
        QVERIFY(external[1].contains("eDP-1") && external[1].contains("disabled = true"));

        QVERIFY(displays.apply("external"));
        const auto log = readLog(dir);
        QVERIFY(log.indexOf("output = \"HDMI-A-1\"") < log.indexOf("eDP-1\", disabled = true"));
        QVERIFY(log.contains("scale = 1.6"));
    }

    void refusesToBlankEveryScreen()
    {
        // A TV that stays off after being asked to turn on must not lead to the
        // laptop being turned off too.
        QTemporaryDir dir;
        QByteArray json = twoDisplays;
        json.replace("\"TV\",\"width\":3840,\"height\":2160,\"scale\":1.6,\"disabled\":false",
                     "\"TV\",\"width\":3840,\"height\":2160,\"scale\":1.6,\"disabled\":true");
        Displays displays(fakeHyprctl(dir, json), dir.filePath("castme.conf"));
        QVERIFY(!displays.apply("external"));
        QVERIFY(!displays.error().isEmpty());
        QVERIFY(!readLog(dir).contains("disabled = true"));
    }

    void needsTwoDisplays()
    {
        QTemporaryDir dir;
        QByteArray json = R"([{"id":0,"name":"eDP-1","width":2560,"height":1440,"scale":1.6,"disabled":false,"mirrorOf":"none"}])";
        Displays displays(fakeHyprctl(dir, json), dir.filePath("castme.conf"));
        QVERIFY(!displays.apply("mirror"));
        QVERIFY(!displays.error().isEmpty());
    }

    void newDisplayGetsItsOwnProfile()
    {
        QTemporaryDir dir;
        const auto conf = dir.filePath("castme.conf");
        const auto hyprctl = fakeHyprctl(dir, twoDisplays);
        Displays displays(hyprctl, conf);
        QVERIFY(displays.applyProfile()); // First plug-in: the mirror default.
        QVERIFY(readLog(dir).contains("mirror = \"eDP-1\""));
        QVERIFY(displays.extendTo("left"));
        QVERIFY(displays.setScale("HDMI-A-1", 2.0));

        // Another display on the same port starts fresh.
        QByteArray other = twoDisplays;
        other.replace("\"TV\"", "\"Projector\"");
        fakeHyprctl(dir, other);
        QFile::remove(dir.filePath("log"));
        QVERIFY(displays.applyProfile());
        auto log = readLog(dir);
        QVERIFY(log.contains("mirror = \"eDP-1\""));
        QVERIFY(!log.contains("scale = 2.0"));
        QCOMPARE(displays.profiles().size(), 2);

        // The TV back on another port gets what was picked for it.
        QByteArray moved = twoDisplays;
        moved.replace("HDMI-A-1", "DP-3");
        fakeHyprctl(dir, moved);
        QFile::remove(dir.filePath("log"));
        Displays later(hyprctl, conf);
        QVERIFY(later.applyProfile());
        log = readLog(dir);
        QVERIFY(log.contains("output = \"DP-3\", mode = \"preferred\", position = \"auto-left\", scale = 2.0"));
        QCOMPARE(later.profiles().size(), 2);

        later.forgetProfile(later.profileKey());
        QCOMPARE(later.profiles().size(), 1);
    }

    void profileCarriesOverEarlierSettings()
    {
        QTemporaryDir dir;
        const auto conf = dir.filePath("castme.conf");
        write(conf, "[General]\ncursorSize=32\nextendSide=left\n\n[chosenScale]\nHDMI-A-1=1.500000\n");
        Displays displays(fakeHyprctl(dir, twoDisplays), conf);
        displays.refresh();
        displays.ensureProfile();
        const auto profile = displays.profiles().value(0).toMap();
        QCOMPARE(profile["mode"].toString(), QString("extend")); // As it is now.
        QCOMPARE(profile["side"].toString(), QString("left"));
        QCOMPARE(profile["scale"].toDouble(), 1.5);
    }

    void unpluggingReturnsToTheLaptop()
    {
        QTemporaryDir dir;
        const auto conf = dir.filePath("castme.conf");
        const auto hyprctl = fakeHyprctl(dir, twoDisplays);
        Displays displays(hyprctl, conf);
        Mouse mouse(hyprctl, conf);
        Cursor cursor(hyprctl, conf);
        QVERIFY(cursor.setSize(28));
        Daemon daemon(&displays, &mouse, &cursor, false);
        QVERIFY(displays.setScale("eDP-1", 2.0)); // Only while the TV is there.
        QVERIFY(cursor.setSize(64));

        // Unplugged in "external only": the laptop screen is off.
        fakeHyprctl(dir, R"([{"id":0,"name":"eDP-1","description":"Laptop panel","width":2560,"height":1440,"scale":2,"disabled":true,"mirrorOf":"none"}])");
        QFile::remove(dir.filePath("log"));
        daemon.settle();
        auto log = readLog(dir);
        QVERIFY(log.contains("output = \"eDP-1\", mode = \"preferred\", position = \"0x0\", scale = 1.6"));
        QVERIFY(log.contains("disabled = false"));
        QVERIFY(log.contains("setcursor") && log.contains(" 28"));

        fakeHyprctl(dir, twoDisplays);
        QFile::remove(dir.filePath("log"));
        daemon.settle();
        log = readLog(dir);
        QVERIFY(log.contains("scale = 2.0"));
        QVERIFY(log.contains(" 64"));

        // Nothing changed, so nothing is sent.
        QFile::remove(dir.filePath("log"));
        daemon.settle();
        QVERIFY(readLog(dir).isEmpty());
    }

    void offersOnlyCleanScales()
    {
        auto values = [](const QVariantList &options) {
            QList<double> list;
            for (const auto &o : options)
                list.append(o.toMap().value("value").toDouble());
            return list;
        };
        const auto laptop = values(Displays::scaleOptions(2560, 1440, 1.6));
        QVERIFY(laptop.contains(1.0) && laptop.contains(1.25) && laptop.contains(1.6) && laptop.contains(2.0));
        QVERIFY(!laptop.contains(1.5)); // 2560 / 1.5 isn't whole.
        const auto tv = values(Displays::scaleOptions(3840, 2160, 1.6));
        QVERIFY(tv.contains(1.5) && tv.contains(3.0));
        QVERIFY(values(Displays::scaleOptions(2560, 1440, 1.5)).contains(1.5)); // The current one stays.
    }

    void setScaleRemembersAndResends()
    {
        QTemporaryDir dir;
        Displays displays(fakeHyprctl(dir, twoDisplays), dir.filePath("castme.conf"));
        QVERIFY(displays.setScale("eDP-1", 1.25));
        const auto log = readLog(dir);
        QVERIFY(log.contains("output = \"eDP-1\", mode = \"preferred\", position = \"0x0\", scale = 1.250000"));
        QVERIFY(log.contains("output = \"HDMI-A-1\"")); // The layout is sent again.
        QVERIFY(!displays.setScale("DP-9", 1.25));
    }

    void cursorStepsAndPersists()
    {
        QCOMPARE(Cursor::step(24, 1), 28);
        QCOMPARE(Cursor::step(24, -1), 20);
        QCOMPARE(Cursor::step(128, 1), 128);
        QCOMPARE(Cursor::step(16, -1), 16);

        QTemporaryDir dir;
        const auto hyprctl = fakeHyprctl(dir, twoDisplays);
        Cursor cursor(hyprctl, dir.filePath("castme.conf"));
        QVERIFY(cursor.setSize(48));
        QVERIFY(readLog(dir).contains("setcursor"));
        QVERIFY(readLog(dir).contains(" 48"));
        QCOMPARE(Cursor(hyprctl, dir.filePath("castme.conf")).size(), 48);
        QVERIFY(cursor.setSize(999));
        QCOMPARE(cursor.size(), 128);
    }

    void sideButtonsDefaultToWorkspaces()
    {
        QTemporaryDir dir;
        Mouse mouse(fakeHyprctl(dir, twoDisplays), dir.filePath("castme.conf"));
        QCOMPARE(mouse.front(), QString("workspace-next"));
        QCOMPARE(mouse.back(), QString("workspace-prev"));
        QVERIFY(mouse.apply());
        const auto log = readLog(dir);
        QVERIFY(log.contains("hl.unbind(\"mouse:276\")"));
        QVERIFY(log.contains("hl.bind(\"mouse:276\", hl.dsp.focus({ workspace = \"r+1\" })"));
        QVERIFY(log.contains("hl.bind(\"mouse:275\", hl.dsp.focus({ workspace = \"r-1\" })"));
    }

    void sideButtonsCanBeChanged()
    {
        QTemporaryDir dir;
        const auto hyprctl = fakeHyprctl(dir, twoDisplays);
        Mouse mouse(hyprctl, dir.filePath("castme.conf"));
        QVERIFY(mouse.setAction("front", "display-cycle"));
        QVERIFY(mouse.setAction("back", "default"));
        QCOMPARE(Mouse(hyprctl, dir.filePath("castme.conf")).front(), QString("display-cycle"));
        QVERIFY(Mouse::bindingFor("back", "default").isEmpty()); // Back stays back.
        QVERIFY(!mouse.setAction("front", "nonsense"));
        QVERIFY(mouse.restoreDefaults());
        QCOMPARE(mouse.front(), QString("workspace-next"));
    }

    void resetForgetsEverything()
    {
        QTemporaryDir dir;
        const auto hyprctl = fakeHyprctl(dir, twoDisplays);
        const QString settings = dir.filePath("config/castme");
        QDir().mkpath(settings);
        Cursor(hyprctl, settings + "/castme.conf").setSize(48);
        QVERIFY(QFile::exists(settings + "/castme.conf"));

        QString error;
        QVERIFY(Reset::everything(&error, hyprctl, settings));
        QVERIFY(!QDir(settings).exists());
        const auto log = readLog(dir);
        QVERIFY(log.contains("reload"));
        QVERIFY(log.contains("hl.unbind(\"mouse:275\")"));
        QVERIFY(log.contains("setcursor"));
    }

    void themeFallsBack()
    {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QString("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QString("black"));
    }

    void translatorFallsBackToEnglish()
    {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Mirror").isNull());
    }

private:
    // A stand-in hyprctl that reports the given monitors and logs every rule.
    static QString fakeHyprctl(QTemporaryDir &dir, const QByteArray &monitors)
    {
        write(dir.filePath("monitors.json"), monitors);
        const QString script = dir.filePath("hyprctl");
        write(script, "#!/bin/sh\n"
                      "if [ \"$1\" = -j ]; then cat '" + dir.filePath("monitors.json").toUtf8() + "'; exit 0; fi\n"
                      "printf '%s\\n' \"$*\" >> '" + dir.filePath("log").toUtf8() + "'\n"
                      "echo ok\n");
        QFile::setPermissions(script, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        return script;
    }

    static QString readLog(QTemporaryDir &dir)
    {
        QFile file(dir.filePath("log"));
        return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
    }

    static void write(const QString &path, const QByteArray &contents)
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(contents);
    }
};

QTEST_MAIN(CastmeTests)
#include "castme_tests.moc"
