#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>

// What the mouse's two side buttons do. Hyprland's own bindings carry it out
// (hl.bind on mouse:275 and mouse:276), which also stops the button's usual
// back/forward from reaching the app. Runtime bindings vanish when Hyprland
// reloads its config, so the background watcher sends them again.
class Mouse : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString front READ front NOTIFY changed)
    Q_PROPERTY(QString back READ back NOTIFY changed)
    Q_PROPERTY(QVariantList actions READ actions CONSTANT)
    Q_PROPERTY(QString error READ error NOTIFY changed)

public:
    explicit Mouse(const QString &hyprctl = {}, const QString &settingsFile = {}, QObject *parent = nullptr);

    QString front() const { return action("front"); }
    QString back() const { return action("back"); }
    QVariantList actions() const;
    QString error() const { return m_error; }

    // Picks an action for "front" or "back" and applies it right away.
    Q_INVOKABLE bool setAction(const QString &button, const QString &action);
    Q_INVOKABLE bool restoreDefaults();
    bool apply();
    Q_INVOKABLE void reload() { emit changed(); }

    // The Lua sent to Hyprland for one button; exposed for tests.
    static QString bindingFor(const QString &button, const QString &action);
    static QString buttonCode(const QString &button);
    static QString defaultFor(const QString &button);
    static bool isAction(const QString &action);

signals:
    void changed();

private:
    QString action(const QString &button) const;
    bool eval(const QString &lua);
    void setError(const QString &error);

    QString m_hyprctl;
    QString m_settingsFile;
    QString m_error;
};
