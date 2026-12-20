#pragma once

#include <QString>

// Undoes everything CastME has changed and forgets its settings: the side
// buttons go back to back/forward, Hyprland reloads its own config (which puts
// the displays, their scale, and their arrangement back as the config says),
// the pointer returns to the session's size, and ~/.config/castme is deleted.
// Used by "Reset everything" and when the package is uninstalled.
namespace Reset {
bool everything(QString *error, const QString &hyprctl = {}, const QString &settingsDirectory = {});
}
