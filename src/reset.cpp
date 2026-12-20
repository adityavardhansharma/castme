#include "reset.h"

#include <QDir>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>

#include "cursor.h"
#include "mouse.h"

namespace {
bool run(const QString &program, const QStringList &arguments, QString *error) {
    QProcess process;
    process.start(program, arguments);
    if (!process.waitForFinished(5000) || process.exitCode() != 0) {
        if (error)
            *error = QString("%1 %2 failed").arg(program, arguments.value(0));
        return false;
    }
    return true;
}
} // namespace

bool Reset::everything(QString *error, const QString &hyprctlPath, const QString &settingsDirectory) {
    const QString directory = settingsDirectory.isEmpty() ? QDir::homePath() + "/.config/castme" : settingsDirectory;
    const QString hyprctl = hyprctlPath.isEmpty() ? QStandardPaths::findExecutable("hyprctl") : hyprctlPath;
    const bool changedCursor = QSettings(directory + "/castme.conf", QSettings::IniFormat).contains("cursorSize");
    bool ok = true;

    if (!hyprctl.isEmpty()) {
        for (const QString button : {"front", "back"})
            ok &= run(hyprctl, {"eval", QString("hl.unbind(\"%1\")").arg(Mouse::buttonCode(button))}, error);
        ok &= run(hyprctl, {"reload"}, error);
        if (changedCursor) {
            const int session = qEnvironmentVariableIntValue("XCURSOR_SIZE");
            ok &= run(hyprctl, {"setcursor", Cursor(hyprctl, directory + "/castme.conf").theme(),
                                QString::number(session > 0 ? session : 24)}, error);
        }
    }
    if (changedCursor && hyprctlPath.isEmpty()) {
        const auto gsettings = QStandardPaths::findExecutable("gsettings");
        if (!gsettings.isEmpty())
            QProcess::execute(gsettings, {"reset", "org.gnome.desktop.interface", "cursor-size"});
    }

    if (QDir(directory).exists() && !QDir(directory).removeRecursively()) {
        if (error)
            *error = QString("Couldn't delete %1").arg(directory);
        ok = false;
    }
    return ok;
}
