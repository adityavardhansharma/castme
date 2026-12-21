// castme — pick how a connected display is used: mirror, extend, or one only.

#include <QCoreApplication>
#include <QDir>
#include <QGuiApplication>
#include <QIcon>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QStandardPaths>
#include <QTextStream>
#include <QTimer>
#include <QUrl>

#include "cursor.h"
#include "daemon.h"
#include "displays.h"
#include "hyprevents.h"
#include "mouse.h"
#include "reset.h"
#include "theme.h"
#include "translator.h"

static const char *usage =
    "Usage: castme [command]\n"
    "\n"
    "  (none) | open             Open the window\n"
    "  mirror                    Show the same picture on every display\n"
    "  extend [right|left|up|down]  Use the external display as a second screen\n"
    "  external                  External display only (laptop screen off)\n"
    "  laptop                    Laptop screen only (external display off)\n"
    "  scale <display> <scale>   Set a display's scale, e.g. castme scale eDP-1 1.25\n"
    "  cursor <size|bigger|smaller>  Set the pointer size in pixels\n"
    "  cycle                     Switch to the next arrangement: mirror, extend, laptop\n"
    "  button <front|back> <action>  Set what a mouse side button does\n"
    "  profiles [forget <number>]  List the remembered displays, or forget one\n"
    "  reset                     Undo every change CastME made and forget its settings\n"
    "  status [--json]           Show the displays and the current arrangement\n"
    "  daemon [--login]          Apply a display's profile whenever it connects\n";

static QString lockPath() {
    auto runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    return (runtime.isEmpty() ? QDir::tempPath() : runtime) + "/castme-daemon.lock";
}

static int runCli(const QStringList &args) {
    QTextStream out(stdout), err(stderr);
    const QString command = args.value(0);
    Displays displays;

    if (command == "daemon") {
        QLockFile lock(lockPath());
        if (!lock.tryLock(0))
            return 0; // Already running.
        Mouse mouse;
        Cursor cursor;
        Daemon daemon(&displays, &mouse, &cursor, args.contains("--login"));
        return QCoreApplication::exec();
    }

    if (command == "cycle") {
        displays.refresh();
        const auto current = displays.mode();
        const QString next = current == "mirror" ? "extend" : current == "extend" ? "internal" : "mirror";
        if (!displays.apply(next)) {
            err << displays.error() << Qt::endl;
            return 1;
        }
        return 0;
    }

    if (command == "button") {
        Mouse mouse;
        if (args.size() != 3 || (args[1] != "front" && args[1] != "back") || !Mouse::isAction(args[2])) {
            err << usage << "\nActions:";
            for (const auto &a : mouse.actions())
                err << " " << a.toMap().value("value").toString();
            err << Qt::endl;
            return 1;
        }
        if (!mouse.setAction(args[1], args[2])) {
            err << mouse.error() << Qt::endl;
            return 1;
        }
        return 0;
    }

    if (command == "reset") {
        QString error;
        if (!Reset::everything(&error)) {
            err << error << Qt::endl;
            return 1;
        }
        return 0;
    }

    if (command == "scale") {
        bool ok = false;
        const double scale = args.value(2).toDouble(&ok);
        if (args.size() != 3 || !ok) {
            err << usage;
            return 1;
        }
        if (!displays.setScale(args[1], scale)) {
            err << displays.error() << Qt::endl;
            return 1;
        }
        return 0;
    }

    if (command == "cursor") {
        Cursor cursor;
        displays.refresh();
        cursor.setProfile(displays.profileKey());
        QObject::connect(&cursor, &Cursor::saved, [&] { displays.ensureProfile(); });
        const auto value = args.value(1);
        bool ok = false;
        const int size = value.toInt(&ok);
        const bool done = value == "bigger" ? cursor.bigger()
                        : value == "smaller" ? cursor.smaller()
                        : ok ? cursor.setSize(size) : (err << usage, false);
        if (!done && !cursor.error().isEmpty())
            err << cursor.error() << Qt::endl;
        if (done)
            out << cursor.size() << Qt::endl;
        return done ? 0 : 1;
    }

    if (command == "profiles") {
        displays.refresh();
        const auto profiles = displays.profiles();
        if (args.value(1) == "forget") {
            const int number = args.value(2).toInt();
            if (number < 1 || number > profiles.size()) {
                err << usage;
                return 1;
            }
            displays.forgetProfile(profiles[number - 1].toMap().value("key").toString());
            return 0;
        }
        for (int i = 0; i < profiles.size(); ++i) {
            const auto p = profiles[i].toMap();
            const auto mode = p["mode"].toString();
            out << i + 1 << "  " << p["name"].toString() << "  " << (mode.isEmpty() ? "unchanged" : mode);
            if (p["scale"].toDouble() > 0)
                out << "  @" << p["scale"].toDouble();
            if (p["cursorSize"].toInt() > 0)
                out << "  cursor: " << p["cursorSize"].toInt() << "px";
            out << (p["connected"].toBool() ? "  [connected]" : "") << Qt::endl;
        }
        return 0;
    }

    if (command == "status") {
        displays.refresh();
        Cursor cursor;
        cursor.setProfile(displays.profileKey());
        if (!displays.error().isEmpty()) {
            err << displays.error() << Qt::endl;
            return 1;
        }
        if (args.contains("--json")) {
            QJsonArray list;
            for (const auto &d : displays.displays())
                list.append(QJsonObject::fromVariantMap(d.toMap()));
            out << QJsonDocument(QJsonObject{{"mode", displays.mode()},
                                             {"connectMode", displays.connectMode()},
                                             {"profile", displays.profileName()},
                                             {"cursorSize", cursor.size()},
                                             {"displays", list}}).toJson(QJsonDocument::Compact)
                << Qt::endl;
        } else {
            out << "mode: " << displays.mode() << "  (new displays: " << displays.connectMode() << ")"
                << "  cursor: " << cursor.size() << "px" << Qt::endl;
            for (const auto &m : displays.monitors())
                out << "  " << m.name << "  " << m.width << "x" << m.height << "  " << m.description
                    << "  @" << m.scale << (m.disabled ? "  [off]" : "") << (m.mirrorOf.isEmpty() ? "" : "  [mirrors " + m.mirrorOf + "]")
                    << Qt::endl;
        }
        return 0;
    }

    QString mode = command == "laptop" ? "internal" : command;
    if (!Displays::isMode(mode)) {
        err << usage;
        return 1;
    }
    if (mode == "extend" && args.size() > 1) {
        const auto side = args[1];
        if (side != "right" && side != "left" && side != "up" && side != "down") {
            err << usage;
            return 1;
        }
        if (!displays.extendTo(side)) {
            err << displays.error() << Qt::endl;
            return 1;
        }
        return 0;
    }
    if (!displays.apply(mode)) {
        err << displays.error() << Qt::endl;
        return 1;
    }
    return 0;
}

int main(int argc, char *argv[]) {
    QStringList args;
    for (int i = 1; i < argc; ++i)
        args << QString::fromLocal8Bit(argv[i]);

    if (!args.isEmpty() && args[0] != "open") {
        if (args[0] == "-h" || args[0] == "--help" || args[0] == "help") {
            QTextStream(stdout) << usage;
            return 0;
        }
        QCoreApplication app(argc, argv);
        app.setApplicationName("castme");
        return runCli(args);
    }

    QGuiApplication app(argc, argv);
    app.setApplicationName("castme");
    app.setApplicationVersion("0.1.0");

    // Matches the window to castme.desktop, so the compositor (Wayland app_id)
    // and the launcher pick up the installed icon.
    app.setDesktopFileName("castme");
    app.setWindowIcon(QIcon::fromTheme("castme"));

    QQuickStyle::setStyle("Material");

    Translator translator;
    app.installTranslator(&translator);

    Theme theme;
    Displays displays;
    displays.refresh();
    Cursor cursor;
    cursor.setProfile(displays.profileKey());
    QObject::connect(&displays, &Displays::changed, &cursor, [&] { cursor.setProfile(displays.profileKey()); });
    QObject::connect(&cursor, &Cursor::saved, &displays, [&] { displays.ensureProfile(); });
    Mouse mouse;

    // The window follows plugs and unplugs live.
    HyprEvents events;
    QTimer refreshSoon;
    refreshSoon.setSingleShot(true);
    refreshSoon.setInterval(300);
    QObject::connect(&refreshSoon, &QTimer::timeout, &displays, &Displays::refresh);
    // And once more when the watcher has made or applied the profile.
    QTimer refreshLater;
    refreshLater.setSingleShot(true);
    refreshLater.setInterval(1800);
    QObject::connect(&refreshLater, &QTimer::timeout, &displays, &Displays::refresh);
    refreshLater.start();
    QObject::connect(&events, &HyprEvents::received, [&](const QString &name, const QString &) {
        if (name.startsWith("monitor")) {
            refreshSoon.start();
            refreshLater.start();
        }
    });

    // Make sure the plug-in watcher runs even before the next login, so the
    // mirror default works right after installing. It exits if one already runs.
    QProcess::startDetached(QCoreApplication::applicationFilePath(), {"daemon"});

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("displays", &displays);
    engine.rootContext()->setContextProperty("cursor", &cursor);
    engine.rootContext()->setContextProperty("mouse", &mouse);
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    return app.exec();
}
