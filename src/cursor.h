#pragma once

#include <QObject>
#include <QString>

// The pointer's size, everywhere: Hyprland draws it (hyprctl setcursor) and
// GTK apps read it from GNOME's interface settings. The size picked is
// remembered for the connected display's profile, or for the laptop alone, and
// put back at login and when that display is connected again.
class Cursor : public QObject {
    Q_OBJECT
    Q_PROPERTY(int size READ size NOTIFY changed)
    Q_PROPERTY(int minimum READ minimum CONSTANT)
    Q_PROPERTY(int maximum READ maximum CONSTANT)
    Q_PROPERTY(QString error READ error NOTIFY changed)

public:
    explicit Cursor(const QString &hyprctl = {}, const QString &settingsFile = {}, QObject *parent = nullptr);

    int size() const { return m_size; }
    int minimum() const { return 16; }
    int maximum() const { return 128; }
    QString error() const { return m_error; }
    QString theme() const;

    Q_INVOKABLE bool setSize(int size);
    Q_INVOKABLE bool bigger();
    Q_INVOKABLE bool smaller();
    // Switches to a profile's size (empty for the laptop's own) without
    // changing the pointer yet; restore() does that.
    void setProfile(const QString &key);
    void restore();
    Q_INVOKABLE void reload();

    // The next step up or down; steps grow with the size so a few presses go
    // from small to huge.
    static int step(int size, int direction);

    // Whether a size was ever picked, for the laptop or in any profile.
    static bool everPicked(const QString &settingsFile);

signals:
    void changed();
    void saved();

private:
    bool send(int size);
    void setError(const QString &error);

    QString m_hyprctl;
    QString m_settingsFile;
    QString m_profile;
    int m_size = 24;
    QString m_error;
};
