#include "displays.h"

#include <QDir>

#include "reset.h"

#include <algorithm>
#include <cmath>
#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QSet>
#include <QThread>
#include <QTimer>

Displays::Displays(const QString &hyprctl, const QString &settingsFile, QObject *parent)
    : QObject(parent),
      m_hyprctl(hyprctl.isEmpty() ? QStandardPaths::findExecutable("hyprctl") : hyprctl),
      m_settingsFile(settingsFile.isEmpty() ? QDir::homePath() + "/.config/castme/castme.conf" : settingsFile) {}

bool Displays::isInternalName(const QString &name) {
    static const QRegularExpression internal("^(eDP|LVDS|DSI)", QRegularExpression::CaseInsensitiveOption);
    return internal.match(name).hasMatch();
}

bool Displays::isMode(const QString &mode) {
    return mode == "mirror" || mode == "extend" || mode == "external" || mode == "internal";
}

QList<Monitor> Displays::parse(const QByteArray &json) {
    QList<Monitor> monitors;
    for (const auto &value : QJsonDocument::fromJson(json).array()) {
        const auto object = value.toObject();
        Monitor m;
        m.id = object.value("id").toInt();
        m.name = object.value("name").toString();
        m.description = object.value("description").toString();
        // "Dell Inc." + "DELL U2720Q" reads better without the maker twice.
        const auto make = object.value("make").toString().simplified();
        const auto model = object.value("model").toString().simplified();
        m.label = model.startsWith(make.section(' ', 0, 0), Qt::CaseInsensitive) ? model : make + " " + model;
        if (model.isEmpty())
            m.label = m.description.isEmpty() ? m.name : m.description;
        m.width = object.value("width").toInt();
        m.height = object.value("height").toInt();
        m.scale = object.value("scale").toDouble(1.0);
        m.disabled = object.value("disabled").toBool();
        m.mirrorOf = object.value("mirrorOf").toString();
        if (m.mirrorOf == "none")
            m.mirrorOf.clear();
        m.internal = isInternalName(m.name);
        // Hyprland adds a placeholder output when every real one is off.
        if (!m.name.isEmpty() && m.name != "FALLBACK" && !m.name.startsWith("HEADLESS"))
            monitors.append(m);
    }
    return monitors;
}

// Which arrangement the displays are in now, so the window can highlight it.
// With one display there is nothing to arrange.
QString Displays::detectMode(const QList<Monitor> &monitors) {
    if (monitors.size() < 2)
        return "single";
    int primary = 0;
    for (int i = 0; i < monitors.size(); ++i)
        if (monitors[i].internal) { primary = i; break; }

    bool anyExternalOn = false, anyMirror = false;
    for (int i = 0; i < monitors.size(); ++i) {
        if (i == primary)
            continue;
        if (!monitors[i].disabled)
            anyExternalOn = true;
        if (!monitors[i].mirrorOf.isEmpty())
            anyMirror = true;
    }
    if (monitors[primary].disabled)
        return "external";
    if (!anyExternalOn)
        return "internal";
    return anyMirror ? "mirror" : "extend";
}

int Displays::primaryIndex() const {
    for (int i = 0; i < m_monitors.size(); ++i)
        if (m_monitors[i].internal)
            return i;
    return m_monitors.isEmpty() ? -1 : 0;
}

QVariantList Displays::displays() const {
    QVariantList list;
    const int primary = primaryIndex();
    for (int i = 0; i < m_monitors.size(); ++i) {
        const auto &m = m_monitors[i];
        list.append(QVariantMap{
            {"name", m.name},
            {"description", m.description},
            {"label", m.label},
            {"width", m.width},
            {"height", m.height},
            {"disabled", m.disabled},
            {"mirrorOf", m.mirrorOf},
            {"internal", m.internal},
            {"primary", i == primary},
            {"scale", m.scale},
            {"scales", scaleOptions(m.width, m.height, m.scale)},
        });
    }
    return list;
}

bool Displays::hasExternal() const { return m_monitors.size() > 1; }

bool Displays::hasLaptop() const {
    for (const auto &m : m_monitors)
        if (m.internal)
            return true;
    return false;
}

QString Displays::connectMode() const {
    const auto mode = QSettings(m_settingsFile, QSettings::IniFormat).value("connectMode", "mirror").toString();
    return isMode(mode) || mode == "keep" ? mode : "mirror";
}

void Displays::setConnectMode(const QString &mode) {
    if (!(isMode(mode) || mode == "keep") || mode == connectMode())
        return;
    QSettings(m_settingsFile, QSettings::IniFormat).setValue("connectMode", mode);
    emit settingsChanged();
}

QString Displays::extendSide() const {
    auto side = setting(profileGroup() + "side").toString();
    if (side.isEmpty())
        side = setting("extendSide", "right").toString();
    return side == "left" || side == "right" || side == "up" || side == "down" ? side : "right";
}

void Displays::setExtendSide(const QString &side) {
    if (!(side == "left" || side == "right" || side == "up" || side == "down") || side == extendSide())
        return;
    if (profileKey().isEmpty()) {
        setSetting("extendSide", side);
    } else {
        ensureProfile();
        setSetting(profileGroup() + "side", side);
    }
    emit settingsChanged();
}

QVariant Displays::setting(const QString &key, const QVariant &fallback) const {
    return QSettings(m_settingsFile, QSettings::IniFormat).value(key, fallback);
}

void Displays::setSetting(const QString &key, const QVariant &value) {
    QSettings settings(m_settingsFile, QSettings::IniFormat);
    if (settings.value(key) != value)
        settings.setValue(key, value);
}

QList<Monitor> Displays::externals() const {
    QList<Monitor> list;
    const int primary = primaryIndex();
    for (int i = 0; i < m_monitors.size(); ++i)
        if (i != primary)
            list.append(m_monitors[i]);
    return list;
}

bool Displays::isPrimary(const Monitor &monitor) const {
    const int primary = primaryIndex();
    return primary >= 0 && m_monitors[primary].name == monitor.name;
}

// The description holds the maker, model, and serial. It is hashed because it
// can contain characters that settings keys can't.
QString Displays::identity(const Monitor &monitor) {
    QString text = monitor.description;
    text.remove(" (" + monitor.name + ")"); // Older Hyprland adds the port.
    if (text.isEmpty())
        text = monitor.name;
    return QCryptographicHash::hash(text.toUtf8(), QCryptographicHash::Sha1).toHex().left(12);
}

QString Displays::profileKey() const {
    QStringList ids;
    for (const auto &e : externals())
        ids.append(identity(e));
    ids.sort();
    return ids.join('-');
}

QString Displays::profileGroup() const { return "profiles/" + profileKey() + "/"; }

QString Displays::profileName() const {
    QStringList names;
    for (const auto &e : externals())
        names.append(e.label);
    names.sort();
    return names.join(" + ");
}

QVariantList Displays::profiles() const {
    QVariantList list;
    QSettings settings(m_settingsFile, QSettings::IniFormat);
    settings.beginGroup("profiles");
    for (const auto &key : settings.childGroups()) {
        const auto name = settings.value(key + "/name").toString();
        if (name.isEmpty())
            continue;
        // One scale to show; a set of several displays has no single one.
        const double scale = settings.value(key + "/scale/" + key).toDouble();
        list.append(QVariantMap{
            {"key", key},
            {"name", name},
            {"mode", settings.value(key + "/mode").toString()},
            {"side", settings.value(key + "/side", "right").toString()},
            {"scale", scale},
            {"cursorSize", settings.value(key + "/cursorSize").toInt()},
            {"connected", key == profileKey()},
        });
    }
    std::sort(list.begin(), list.end(), [](const QVariant &a, const QVariant &b) {
        const auto x = a.toMap(), y = b.toMap();
        if (x["connected"].toBool() != y["connected"].toBool())
            return x["connected"].toBool();
        return x["name"].toString().localeAwareCompare(y["name"].toString()) < 0;
    });
    return list;
}

void Displays::ensureProfile(const QString &initialMode) {
    if (profileKey().isEmpty() || !setting(profileGroup() + "name").toString().isEmpty())
        return;
    const QString mode = initialMode.isEmpty() ? this->mode() : initialMode;
    const QString side = extendSide();
    setSetting(profileGroup() + "name", profileName());
    setSetting(profileGroup() + "side", side);
    if (isMode(mode)) // "keep" leaves the arrangement to Hyprland's config.
        setSetting(profileGroup() + "mode", mode);

    // Before profiles, scales were kept per port. The first display seen on
    // that port since then is the one they were picked for.
    for (const auto &e : externals()) {
        const QString old = "chosenScale/" + e.name;
        if (!setting(old).toString().isEmpty())
            setSetting(profileGroup() + "scale/" + identity(e), setting(old));
        QSettings(m_settingsFile, QSettings::IniFormat).remove(old);
    }
    emit changed();
}

void Displays::forgetProfile(const QString &key) {
    if (key.isEmpty() || key.contains('/'))
        return;
    QSettings(m_settingsFile, QSettings::IniFormat).remove("profiles/" + key);
    emit changed();
    emit settingsChanged();
}

bool Displays::applyProfile() {
    refresh();
    if (!m_error.isEmpty())
        return false;
    if (profileKey().isEmpty()) {
        // The external display went away while the laptop screen was off.
        const Monitor &only = m_monitors.first();
        if (only.disabled)
            return send({only.name, false, "0x0", scaleFor(only), {}});
        return restoreScales();
    }
    ensureProfile(connectMode());
    const auto mode = setting(profileGroup() + "mode").toString();
    return isMode(mode) ? arrange(mode) : restoreScales();
}

// The scale picked for a display: in the profile, or the laptop's own.
QString Displays::chosenScale(const Monitor &monitor) const {
    const auto inProfile = setting(profileGroup() + "scale/" + identity(monitor)).toString();
    if (!inProfile.isEmpty() || !isPrimary(monitor))
        return inProfile;
    return setting("chosenScale/" + monitor.name).toString();
}

// Without a pick, a display keeps the scale it had when it was last on and
// unmirrored (Omarchy's 1.6 on a laptop), so turning it back on restores it.
QString Displays::scaleFor(const Monitor &monitor) const {
    const auto chosen = chosenScale(monitor);
    return chosen.isEmpty() ? setting("seenScale/" + identity(monitor), "auto").toString() : chosen;
}

void Displays::refresh() {
    if (m_hyprctl.isEmpty()) {
        setError(tr("Hyprland isn't running, so there are no displays to switch."));
        return;
    }
    QByteArray output;
    if (!run({"-j", "monitors", "all"}, &output))
        return;
    const auto monitors = parse(output);
    if (monitors.isEmpty()) {
        setError(tr("Hyprland didn't report any displays."));
        return;
    }

    for (const auto &m : monitors)
        if (!m.disabled && m.mirrorOf.isEmpty() && m.scale > 0)
            setSetting("seenScale/" + identity(m), QString::number(m.scale, 'g', 6));

    m_monitors = monitors;
    m_error.clear();
    emit changed();
}

QList<Displays::Rule> Displays::rulesListFor(const QString &mode, const QString &side) const {
    QList<Rule> rules;
    const int primary = primaryIndex();
    if (primary < 0 || m_monitors.size() < 2)
        return rules;
    const Monitor &p = m_monitors[primary];
    const auto externals = this->externals();

    // Displays are always turned on before others are turned off, so there is
    // never a moment with no screen at all.
    if (mode == "mirror") {
        rules.append({p.name, false, "0x0", scaleFor(p), {}});
        for (const auto &e : externals)
            rules.append({e.name, false, "auto", scaleFor(e), p.name});
    } else if (mode == "extend") {
        rules.append({p.name, false, "0x0", scaleFor(p), {}});
        for (const auto &e : externals)
            rules.append({e.name, false, "auto-" + side, scaleFor(e), {}});
    } else if (mode == "external") {
        bool first = true;
        for (const auto &e : externals) {
            rules.append({e.name, false, first ? "0x0" : "auto-right", scaleFor(e), {}});
            first = false;
        }
        rules.append({p.name, true, {}, {}, {}});
    } else if (mode == "internal") {
        rules.append({p.name, false, "0x0", scaleFor(p), {}});
        for (const auto &e : externals)
            rules.append({e.name, true, {}, {}, {}});
    }
    return rules;
}

QString Displays::toLua(const Rule &rule) {
    if (rule.disabled)
        return QString("hl.monitor({ output = \"%1\", disabled = true })").arg(rule.output);
    // Hyprland merges a new rule into the output's earlier one, so turning a
    // display back on and ending a mirror both have to be said explicitly.
    const QString scale = rule.scale == "auto" ? "\"auto\"" : rule.scale;
    return QString("hl.monitor({ output = \"%1\", mode = \"preferred\", position = \"%2\", scale = %3, "
                   "disabled = false, mirror = \"%4\" })")
        .arg(rule.output, rule.position, scale, rule.mirror);
}

QString Displays::toKeyword(const Rule &rule) {
    if (rule.disabled)
        return rule.output + ",disable";
    QString keyword = QString("%1,preferred,%2,%3").arg(rule.output, rule.position, rule.scale);
    if (!rule.mirror.isEmpty())
        keyword += ",mirror," + rule.mirror;
    return keyword;
}

QStringList Displays::rulesFor(const QString &mode, const QString &side) const {
    QStringList lua;
    for (const auto &rule : rulesListFor(mode, side))
        lua.append(toLua(rule));
    return lua;
}

QVariantList Displays::scaleOptions(int width, int height, double current) {
    static const double candidates[] = {1.0, 1.125, 1.2, 1.25, 4.0 / 3, 1.5, 1.6, 5.0 / 3, 1.75, 1.8,
                                        2.0, 2.25, 2.4, 2.5, 8.0 / 3, 3.0};
    auto whole = [](double v) { return std::abs(v - std::round(v)) < 0.01; };
    QVariantList options;
    bool hasCurrent = false;
    for (double scale : candidates) {
        const bool isCurrent = std::abs(scale - current) < 0.01;
        if (!isCurrent && (width <= 0 || height <= 0 || !whole(width / scale) || !whole(height / scale)))
            continue;
        hasCurrent = hasCurrent || isCurrent;
        options.append(QVariantMap{{"value", scale}, {"label", QString("%1%").arg(qRound(scale * 100))}});
    }
    if (!hasCurrent && current > 0)
        options.append(QVariantMap{{"value", current}, {"label", QString("%1%").arg(qRound(current * 100))}});
    std::sort(options.begin(), options.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value("value").toDouble() < b.toMap().value("value").toDouble();
    });
    return options;
}

bool Displays::setScale(const QString &name, double scale) {
    if (scale < 0.5 || scale > 4.0) {
        setError(tr("%1 isn't a usable scale.").arg(scale));
        return false;
    }
    refresh();
    if (!m_error.isEmpty())
        return false;
    const Monitor *monitor = nullptr;
    for (const auto &m : m_monitors)
        if (m.name == name)
            monitor = &m;
    if (!monitor) {
        setError(tr("There's no display called %1.").arg(name));
        return false;
    }

    const QString value = QString::number(scale, 'f', 6);
    if (profileKey().isEmpty()) {
        setSetting("chosenScale/" + name, value);
    } else {
        // Remember the laptop's usual scale before a profile changes it, so
        // unplugging can go back to it.
        if (isPrimary(*monitor) && setting("chosenScale/" + name).toString().isEmpty() && !monitor->disabled)
            setSetting("chosenScale/" + name, QString::number(monitor->scale, 'f', 6));
        ensureProfile();
        setSetting(profileGroup() + "scale/" + identity(*monitor), value);
    }
    if (monitor->disabled)
        return true; // Used when it's turned on again.

    // A new scale changes the display's size in the layout, so the whole
    // arrangement is sent again to keep the screens side by side.
    const QString current = mode();
    if (isMode(current))
        return arrange(current);
    if (!send({name, false, "0x0", value, {}}))
        return false;
    QTimer::singleShot(400, this, &Displays::refresh);
    return true;
}

bool Displays::restoreScales() {
    for (const auto &m : m_monitors) {
        const auto chosen = chosenScale(m);
        if (m.disabled || !m.mirrorOf.isEmpty() || chosen.isEmpty() || std::abs(chosen.toDouble() - m.scale) < 0.01)
            continue;
        // One pass re-sends every display's rule.
        return isMode(mode()) ? arrange(mode()) : send({m.name, false, "0x0", chosen, {}});
    }
    return true;
}

bool Displays::resetAll() {
    QString error;
    const bool ok = Reset::everything(&error);
    QTimer::singleShot(600, this, &Displays::refresh);
    if (!ok)
        setError(error);
    emit settingsChanged();
    return ok;
}

bool Displays::extendTo(const QString &side) {
    refresh(); // The side belongs to whichever display is connected now.
    setExtendSide(side);
    return apply("extend");
}

bool Displays::apply(const QString &mode) {
    if (!arrange(mode))
        return false;
    ensureProfile(mode);
    setSetting(profileGroup() + "mode", mode);
    emit settingsChanged();
    return true;
}

bool Displays::arrange(const QString &mode) {
    if (!isMode(mode))
        return false;
    refresh();
    if (!m_error.isEmpty())
        return false;
    if (m_monitors.size() < 2) {
        setError(tr("Connect a second display first."));
        return false;
    }

    // Names go into Lua strings, so anything unusual is refused rather than
    // escaped.
    static const QRegularExpression safe("^[A-Za-z0-9_.:-]+$");
    for (const auto &m : m_monitors)
        if (!safe.match(m.name).hasMatch()) {
            setError(tr("Can't handle the display name %1.").arg(m.name));
            return false;
        }

    const auto rules = rulesListFor(mode, extendSide());
    bool checkedLit = false;
    for (const auto &rule : rules) {
        // Turning a display off comes last. Before the first one, make sure a
        // display that stays on really is on, or the user would be left with
        // no screen at all.
        if (rule.disabled && !checkedLit) {
            checkedLit = true;
            if (!waitForLit(rules)) {
                setError(tr("The other display didn't turn on, so nothing was turned off."));
                return false;
            }
        }
        if (!send(rule))
            return false;
    }

    // Hyprland reconfigures the outputs asynchronously; look again once it has.
    QTimer::singleShot(400, this, &Displays::refresh);
    return true;
}

bool Displays::send(const Rule &rule) {
    QByteArray output;
    if (!m_useKeyword) {
        if (!run({"eval", toLua(rule)}, &output))
            return false;
        // Hyprland before the Lua config answers "unknown request"; from then
        // on use the monitor keyword it understands.
        if (output.trimmed().contains("unknown request"))
            m_useKeyword = true;
        else if (output.trimmed() != "ok") {
            setError(tr("Hyprland refused the change: %1").arg(QString::fromUtf8(output.trimmed())));
            return false;
        }
    }
    if (m_useKeyword) {
        if (!run({"keyword", "monitor", toKeyword(rule)}, &output))
            return false;
        if (output.trimmed() != "ok") {
            setError(tr("Hyprland refused the change: %1").arg(QString::fromUtf8(output.trimmed())));
            return false;
        }
    }
    return true;
}

bool Displays::waitForLit(const QList<Rule> &rules) {
    QSet<QString> staying;
    for (const auto &rule : rules)
        if (!rule.disabled)
            staying.insert(rule.output);
    for (int attempt = 0; attempt < 15; ++attempt) {
        QByteArray output;
        if (!run({"-j", "monitors", "all"}, &output))
            return false;
        for (const auto &m : parse(output))
            if (staying.contains(m.name) && !m.disabled)
                return true;
        QThread::msleep(100);
    }
    return false;
}

bool Displays::run(const QStringList &arguments, QByteArray *output) {
    QProcess process;
    process.start(m_hyprctl, arguments);
    if (!process.waitForStarted(2000)) {
        setError(tr("Couldn't run hyprctl. Is Hyprland installed?"));
        return false;
    }
    if (!process.waitForFinished(5000)) {
        process.kill();
        setError(tr("hyprctl didn't answer."));
        return false;
    }
    *output = process.readAllStandardOutput();
    if (process.exitCode() != 0) {
        const auto message = QString::fromUtf8(process.readAllStandardError() + *output).trimmed();
        setError(tr("hyprctl failed: %1").arg(message));
        return false;
    }
    return true;
}

void Displays::setError(const QString &error) {
    if (error == m_error)
        return;
    m_error = error;
    emit changed();
}
