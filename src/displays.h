#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

struct Monitor {
    int id = 0;
    QString name;
    QString description;
    int width = 0;
    int height = 0;
    double scale = 1.0;
    bool disabled = false;
    QString mirrorOf;
    bool internal = false;
};

// Reads the connected displays from Hyprland and switches between the four
// arrangements: mirror, extend, external only, and laptop only. Changes are
// runtime monitor rules sent through hyprctl, so the user's config files are
// never touched and a Hyprland reload returns to them.
class Displays : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList displays READ displays NOTIFY changed)
    Q_PROPERTY(bool hasExternal READ hasExternal NOTIFY changed)
    Q_PROPERTY(bool hasLaptop READ hasLaptop NOTIFY changed)
    Q_PROPERTY(QString mode READ mode NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QString connectMode READ connectMode WRITE setConnectMode NOTIFY settingsChanged)
    Q_PROPERTY(QString extendSide READ extendSide WRITE setExtendSide NOTIFY settingsChanged)

public:
    explicit Displays(const QString &hyprctl = {}, const QString &settingsFile = {}, QObject *parent = nullptr);

    QVariantList displays() const;
    bool hasExternal() const;
    bool hasLaptop() const;
    QString mode() const { return detectMode(m_monitors); }
    QString error() const { return m_error; }
    QList<Monitor> monitors() const { return m_monitors; }

    QString connectMode() const;
    void setConnectMode(const QString &mode);
    QString extendSide() const;
    void setExtendSide(const QString &side);

    Q_INVOKABLE void refresh();
    Q_INVOKABLE bool apply(const QString &mode);
    Q_INVOKABLE bool extendTo(const QString &side);
    Q_INVOKABLE bool setScale(const QString &name, double scale);
    Q_INVOKABLE bool resetAll();

    // Puts back the scale the user picked for each display, at login, since
    // Hyprland starts from its config again.
    void restoreScales();

    // The scales offered for a display: only ones that divide its resolution
    // into whole pixels, which Hyprland needs, plus the one in use now.
    static QVariantList scaleOptions(int width, int height, double current);

    // The rules apply() sends, as Lua for Hyprland's hl.monitor(); exposed for
    // tests and for falling back to the older keyword syntax.
    QStringList rulesFor(const QString &mode, const QString &side) const;

    static QList<Monitor> parse(const QByteArray &json);
    static QString detectMode(const QList<Monitor> &monitors);
    static bool isInternalName(const QString &name);
    static bool isMode(const QString &mode);

signals:
    void changed();
    void settingsChanged();

private:
    struct Rule {
        QString output;
        bool disabled = false;
        QString position;
        QString scale;
        QString mirror;
    };

    QList<Rule> rulesListFor(const QString &mode, const QString &side) const;
    static QString toLua(const Rule &rule);
    static QString toKeyword(const Rule &rule);
    bool send(const Rule &rule);
    bool waitForLit(const QList<Rule> &rules);
    bool run(const QStringList &arguments, QByteArray *output);
    QString scaleFor(const Monitor &monitor) const;
    QString chosenScale(const QString &name) const;
    int primaryIndex() const;
    void setError(const QString &error);

    QString m_hyprctl;
    QString m_settingsFile;
    QList<Monitor> m_monitors;
    QString m_error;
    bool m_useKeyword = false;
};
