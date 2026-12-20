#include "mouse.h"

#include <QDir>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>

namespace {
struct Action {
    const char *id;
    const char *label;
    const char *lua; // Hyprland dispatcher, empty for the button's own behavior.
};

// Workspace steps use "r", the next workspace on this monitor whether or not
// it has windows yet, which is where a three-finger swipe goes too.
const Action kActions[] = {
    {"workspace-next", QT_TRANSLATE_NOOP("Mouse", "Next workspace (right)"), R"(hl.dsp.focus({ workspace = "r+1" }))"},
    {"workspace-prev", QT_TRANSLATE_NOOP("Mouse", "Previous workspace (left)"), R"(hl.dsp.focus({ workspace = "r-1" }))"},
    {"display-cycle", QT_TRANSLATE_NOOP("Mouse", "Cycle display mode"), R"(hl.dsp.exec_cmd("castme cycle"))"},
    {"display-mirror", QT_TRANSLATE_NOOP("Mouse", "Mirror displays"), R"(hl.dsp.exec_cmd("castme mirror"))"},
    {"display-extend", QT_TRANSLATE_NOOP("Mouse", "Extend displays"), R"(hl.dsp.exec_cmd("castme extend"))"},
    {"volume-up", QT_TRANSLATE_NOOP("Mouse", "Volume up"), R"(hl.dsp.exec_cmd("omarchy-audio-output-volume raise || wpctl set-volume -l 1 @DEFAULT_AUDIO_SINK@ 5%+"))"},
    {"volume-down", QT_TRANSLATE_NOOP("Mouse", "Volume down"), R"(hl.dsp.exec_cmd("omarchy-audio-output-volume lower || wpctl set-volume @DEFAULT_AUDIO_SINK@ 5%-"))"},
    {"screenshot", QT_TRANSLATE_NOOP("Mouse", "Screenshot"), R"(hl.dsp.exec_cmd("omarchy-capture-screenshot"))"},
    {"cursor-bigger", QT_TRANSLATE_NOOP("Mouse", "Bigger cursor"), R"(hl.dsp.exec_cmd("castme cursor bigger"))"},
    {"cursor-smaller", QT_TRANSLATE_NOOP("Mouse", "Smaller cursor"), R"(hl.dsp.exec_cmd("castme cursor smaller"))"},
    {"default", QT_TRANSLATE_NOOP("Mouse", "Normal (back / forward)"), ""},
};

const Action *find(const QString &id) {
    for (const auto &a : kActions)
        if (id == QLatin1String(a.id))
            return &a;
    return nullptr;
}
} // namespace

Mouse::Mouse(const QString &hyprctl, const QString &settingsFile, QObject *parent)
    : QObject(parent),
      m_hyprctl(hyprctl.isEmpty() ? QStandardPaths::findExecutable("hyprctl") : hyprctl),
      m_settingsFile(settingsFile.isEmpty() ? QDir::homePath() + "/.config/castme/castme.conf" : settingsFile) {}

bool Mouse::isAction(const QString &action) { return find(action) != nullptr; }

// The front side button (nearer the tip, "forward") moves right, the back one
// moves left, like swiping between workspaces.
QString Mouse::defaultFor(const QString &button) {
    return button == "front" ? "workspace-next" : "workspace-prev";
}

QString Mouse::buttonCode(const QString &button) {
    return button == "front" ? "mouse:276" : "mouse:275";
}

QString Mouse::action(const QString &button) const {
    const auto value = QSettings(m_settingsFile, QSettings::IniFormat).value("mouse/" + button).toString();
    return isAction(value) ? value : defaultFor(button);
}

QVariantList Mouse::actions() const {
    QVariantList list;
    for (const auto &a : kActions)
        list.append(QVariantMap{{"value", a.id}, {"label", tr(a.label)}});
    return list;
}

QString Mouse::bindingFor(const QString &button, const QString &action) {
    const auto *a = find(action);
    if (!a || !*a->lua)
        return {};
    return QString("hl.bind(\"%1\", %2, { description = \"CastME: %3 side button\" })")
        .arg(buttonCode(button), QString::fromUtf8(a->lua), button);
}

bool Mouse::setAction(const QString &button, const QString &action) {
    if ((button != "front" && button != "back") || !isAction(action))
        return false;
    QSettings(m_settingsFile, QSettings::IniFormat).setValue("mouse/" + button, action);
    const bool ok = apply();
    emit changed();
    return ok;
}

bool Mouse::restoreDefaults() {
    QSettings settings(m_settingsFile, QSettings::IniFormat);
    settings.remove("mouse");
    settings.sync();
    const bool ok = apply();
    emit changed();
    return ok;
}

bool Mouse::apply() {
    if (m_hyprctl.isEmpty()) {
        setError(tr("Couldn't run hyprctl. Is Hyprland installed?"));
        return false;
    }
    // Unbinding first means a changed pick replaces the old one rather than
    // adding a second action to the same button.
    for (const QString button : {"front", "back"}) {
        if (!eval(QString("hl.unbind(\"%1\")").arg(buttonCode(button))))
            return false;
        const auto binding = bindingFor(button, action(button));
        if (!binding.isEmpty() && !eval(binding))
            return false;
    }
    if (!m_error.isEmpty()) {
        m_error.clear();
        emit changed();
    }
    return true;
}

bool Mouse::eval(const QString &lua) {
    QProcess process;
    process.start(m_hyprctl, {"eval", lua});
    if (!process.waitForFinished(5000) || process.exitCode() != 0) {
        setError(tr("Hyprland didn't take the mouse button change."));
        return false;
    }
    const auto reply = process.readAllStandardOutput().trimmed();
    if (reply != "ok") {
        setError(tr("Hyprland refused the mouse button change: %1").arg(QString::fromUtf8(reply)));
        return false;
    }
    return true;
}

void Mouse::setError(const QString &error) {
    m_error = error;
    emit changed();
}
