#pragma once

#include <QObject>
#include <QSet>
#include <QTimer>

#include "displays.h"
#include "hyprevents.h"
#include "mouse.h"

// Runs in the background from login (castme daemon). When a new display is
// plugged in it applies the arrangement picked under "When a display is
// plugged in", which is mirror unless changed, and when the last lit display
// goes away it turns the laptop screen back on so nothing is left dark.
class Daemon : public QObject {
    Q_OBJECT

public:
    explicit Daemon(Displays *displays, Mouse *mouse, bool atLogin, QObject *parent = nullptr);

    // Decides what an event means, given the displays known before it. Pure,
    // so the hotplug rules can be tested without Hyprland.
    static bool isNewExternal(const QString &event, const QString &data, const QSet<QString> &known);

private:
    void handle(const QString &name, const QString &data);
    void applyConnectMode();
    void checkNothingLit();
    void remember();
    void checkInstalled();

    Displays *m_displays;
    Mouse *m_mouse;
    QString m_binary;
    int m_missing = 0;
    QTimer m_installedTimer;
    HyprEvents m_events;
    QSet<QString> m_known;
    QTimer m_applyTimer;
};
