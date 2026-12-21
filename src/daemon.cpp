#include "daemon.h"

#include <QCoreApplication>
#include <QFile>
#include <QTextStream>

#include "reset.h"

Daemon::Daemon(Displays *displays, Mouse *mouse, Cursor *cursor, bool atLogin, QObject *parent)
    : QObject(parent), m_displays(displays), m_mouse(mouse), m_cursor(cursor) {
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

    // Hyprland sends a burst of events while an output comes up or goes away;
    // wait for it to finish before rearranging.
    m_settleTimer.setSingleShot(true);
    m_settleTimer.setInterval(700);
    connect(&m_settleTimer, &QTimer::timeout, this, &Daemon::settle);
    connect(&m_events, &HyprEvents::received, this, &Daemon::handle);

    // At login Hyprland has just started from its config, so everything is put
    // back. Started any other time (by the window, or after installing), the
    // displays stay as they are and that becomes the profile if there is none.
    if (atLogin) {
        m_profile = "login"; // Matches no profile, so settle() applies one.
        m_settleTimer.start();
        return;
    }
    m_displays->refresh();
    m_displays->ensureProfile();
    m_profile = m_displays->profileKey();
    m_cursor->setProfile(m_profile);
}

void Daemon::handle(const QString &name, const QString &) {
    if (name == "configreloaded")
        m_mouse->apply();
    else if (name.startsWith("monitoradded") || name.startsWith("monitorremoved"))
        m_settleTimer.start();
}

void Daemon::settle() {
    m_displays->refresh();
    if (m_displays->error().isEmpty()) {
        // A display CastME turned off is still listed by Hyprland, so only
        // real plugs and unplugs change the profile.
        const auto profile = m_displays->profileKey();
        if (profile == m_profile)
            return;
        m_profile = profile;
        m_displays->applyProfile();
        m_cursor->setProfile(profile);
        m_cursor->reload(); // The window may have saved a new size since.
        m_cursor->restore();
    }
    if (!m_displays->error().isEmpty())
        QTextStream(stderr) << "castme: " << m_displays->error() << Qt::endl;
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
