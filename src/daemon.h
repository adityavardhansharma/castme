#pragma once

#include <QObject>
#include <QTimer>

#include "cursor.h"
#include "displays.h"
#include "hyprevents.h"
#include "mouse.h"

// Runs in the background from login (castme daemon). When a display is plugged
// in it applies that display's profile, creating one the first time, and when
// it is unplugged it goes back to the laptop's own scale and pointer size and
// makes sure the laptop screen is on.
class Daemon : public QObject {
    Q_OBJECT

public:
    explicit Daemon(Displays *displays, Mouse *mouse, Cursor *cursor, bool atLogin, QObject *parent = nullptr);

    // Looks at which displays are connected and, if that changed since last
    // time, applies their profile.
    void settle();

private:
    void handle(const QString &name, const QString &data);
    void checkInstalled();

    Displays *m_displays;
    Mouse *m_mouse;
    Cursor *m_cursor;
    QString m_binary;
    int m_missing = 0;
    QTimer m_installedTimer;
    HyprEvents m_events;
    QString m_profile;
    QTimer m_settleTimer;
};
