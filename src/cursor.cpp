#include "cursor.h"

#include <QDir>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>

Cursor::Cursor(const QString &hyprctl, const QString &settingsFile, QObject *parent)
    : QObject(parent),
      m_hyprctl(hyprctl.isEmpty() ? QStandardPaths::findExecutable("hyprctl") : hyprctl),
      m_settingsFile(settingsFile.isEmpty() ? QDir::homePath() + "/.config/castme/castme.conf" : settingsFile) {
    reload();
}

void Cursor::reload() {
    // The session's size until the user picks one here.
    QSettings settings(m_settingsFile, QSettings::IniFormat);
    const int own = settings.value("cursorSize").toInt();
    const int stored = m_profile.isEmpty() ? own : settings.value("profiles/" + m_profile + "/cursorSize", own).toInt();
    const int session = qEnvironmentVariableIntValue("XCURSOR_SIZE");
    m_size = stored > 0 ? stored : session > 0 ? session : 24;
    emit changed();
}

void Cursor::setProfile(const QString &key) {
    if (key == m_profile)
        return;
    m_profile = key;
    reload();
}

QString Cursor::theme() const {
    for (const char *name : {"HYPRCURSOR_THEME", "XCURSOR_THEME"}) {
        const auto value = qEnvironmentVariable(name);
        if (!value.isEmpty())
            return value;
    }
    return "default";
}

int Cursor::step(int size, int direction) {
    static const int sizes[] = {16, 20, 24, 28, 32, 40, 48, 56, 64, 80, 96, 112, 128};
    if (direction > 0) {
        for (int s : sizes)
            if (s > size)
                return s;
        return 128;
    }
    for (int i = int(std::size(sizes)) - 1; i >= 0; --i)
        if (sizes[i] < size)
            return sizes[i];
    return 16;
}

bool Cursor::everPicked(const QString &settingsFile) {
    for (const auto &key : QSettings(settingsFile, QSettings::IniFormat).allKeys())
        if (key.endsWith("cursorSize"))
            return true;
    return false;
}

bool Cursor::bigger() { return setSize(step(m_size, 1)); }
bool Cursor::smaller() { return setSize(step(m_size, -1)); }

bool Cursor::setSize(int size) {
    size = qBound(minimum(), size, maximum());
    if (!send(size))
        return false;
    QSettings(m_settingsFile, QSettings::IniFormat)
        .setValue(m_profile.isEmpty() ? "cursorSize" : "profiles/" + m_profile + "/cursorSize", size);
    m_size = size;
    m_error.clear();
    emit saved();
    emit changed();
    return true;
}

bool Cursor::send(int size) {
    if (m_hyprctl.isEmpty()) {
        setError(tr("Couldn't run hyprctl. Is Hyprland installed?"));
        return false;
    }
    QProcess hyprctl;
    hyprctl.start(m_hyprctl, {"setcursor", theme(), QString::number(size)});
    if (!hyprctl.waitForFinished(5000) || hyprctl.exitCode() != 0
        || hyprctl.readAllStandardOutput().trimmed() != "ok") {
        setError(tr("Hyprland couldn't change the cursor size."));
        return false;
    }

    // GTK apps size their own cursor from here. Best effort: without GNOME's
    // settings tools, Hyprland's cursor has still changed.
    const auto gsettings = QStandardPaths::findExecutable("gsettings");
    if (!gsettings.isEmpty() && m_hyprctl.endsWith("/hyprctl") && m_settingsFile.startsWith(QDir::homePath()))
        QProcess::execute(gsettings, {"set", "org.gnome.desktop.interface", "cursor-size", QString::number(size)});

    return true;
}

void Cursor::restore() {
    // Until a size is picked somewhere, the pointer is left to the session.
    if (everPicked(m_settingsFile))
        send(m_size);
}

void Cursor::setError(const QString &error) {
    m_error = error;
    emit changed();
}
