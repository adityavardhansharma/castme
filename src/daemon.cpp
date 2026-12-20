#include "daemon.h"

#include <QCoreApplication>
#include <QFile>
#include <QTextStream>

#include "reset.h"

Daemon::Daemon(Displays *displays, Mouse *mouse, bool atLogin, QObject *parent)
    : QObject(parent), m_displays(displays), m_mouse(mouse) {
    // The side buttons are runtime bindings, so they are sent whenever the
    // watcher starts and again after every config reload.
    m_mouse->apply();

    // Uninstalling CastME deletes its binary; when it stays gone, undo what
    // CastME changed and stop. An upgrade only replaces the file briefly, so
    // it has to be missing on two checks in a row. Builds run from a project
    // folder aren't watched.
    const QString binary = QCoreApplication::applicationFilePath();
    if (binary.startsWith("/usr/")) {
        m_binary = binary;
        m_installedTimer.setInterval(3000);
        connect(&m_installedTimer, &QTimer::timeout, this, &Daemon::checkInstalled);
        m_installedTimer.start();
    }

    // Hyprland sends a burst of events while an output comes up; wait for it
    // to settle before rearranging.
    m_applyTimer.setSingleShot(true);
    m_applyTimer.setInterval(700);
    connect(&m_applyTimer, &QTimer::timeout, this, &Daemon::applyConnectMode);
    connect(&m_events, &HyprEvents::received, this, &Daemon::handle);

    m_displays->refresh();
    remember();
    // A display already plugged in at login counts as connecting. Started any
    // other time (by the window, or after installing), it leaves the current
    // arrangement alone.
    if (atLogin && m_displays->hasExternal())
        m_applyTimer.start();
}

bool Daemon::isNewExternal(const QString &event, const QString &data, const QSet<QString> &known) {
    QString name;
    if (event == "monitoraddedv2")
        name = data.section(',', 1, 1);
    else if (event == "monitoradded")
        name = data;
    else
        return false;
    // A display CastME turned off and on again is still listed by Hyprland, so
    // only a name it hasn't seen is a real plug-in.
    return !name.isEmpty() && !known.contains(name) && !Displays::isInternalName(name);
}

void Daemon::handle(const QString &name, const QString &data) {
    if (name == "configreloaded") {
        m_mouse->apply();
        return;
    }
    if (isNewExternal(name, data, m_known)) {
        m_known.insert(name == "monitoraddedv2" ? data.section(',', 1, 1) : data);
        m_applyTimer.start();
        return;
    }
    if (name == "monitorremoved" || name == "monitorremovedv2")
        QTimer::singleShot(500, this, &Daemon::checkNothingLit);
}

void Daemon::applyConnectMode() {
    const auto mode = m_displays->connectMode();
    if (mode != "keep" && Displays::isMode(mode))
        m_displays->apply(mode);
    else
        m_displays->refresh();
    if (!m_displays->error().isEmpty())
        QTextStream(stderr) << "castme: " << m_displays->error() << Qt::endl;
    remember();
}

// Unplugging the TV while in "external only" would leave every screen off.
void Daemon::checkNothingLit() {
    m_displays->refresh();
    bool lit = false;
    for (const auto &m : m_displays->monitors())
        if (!m.disabled)
            lit = true;
    if (!lit && !m_displays->monitors().isEmpty()) {
        if (m_displays->monitors().size() > 1)
            m_displays->apply("internal");
        else
            QTextStream(stderr) << "castme: no display is on" << Qt::endl;
    }
    remember();
}

void Daemon::remember() {
    m_known.clear();
    for (const auto &m : m_displays->monitors())
        m_known.insert(m.name);
}

void Daemon::checkInstalled() {
    if (QFile::exists(m_binary)) {
        m_missing = 0;
        return;
    }
    if (++m_missing < 2)
        return;
    m_installedTimer.stop();
    QString error;
    if (!Reset::everything(&error))
        QTextStream(stderr) << "castme: " << error << Qt::endl;
    QCoreApplication::quit();
}
