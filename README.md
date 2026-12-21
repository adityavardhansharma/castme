# CastME

![CastME](docs/screenshot.png)

Pick how a connected TV, monitor, or projector is used on Hyprland: one click
to mirror, extend, or show only one of the screens. A display plugged in for
the first time is mirrored automatically (change that under "Start new displays
with"), and after that CastME remembers what you picked for it.

Changes are runtime monitor rules sent through `hyprctl`, so your Hyprland
config files are never edited; `hyprctl reload` returns to them.

## Profiles

Every display you connect gets its own profile, made automatically: the
arrangement, the side it extends to, scaling, and cursor size. Change any of
them while it is connected and they come back the next time it is, on any port.
Unplug it and the laptop returns to its own scaling and cursor size. Two
displays connected together share a profile for that pair. Mouse buttons are the
same everywhere.

Displays are told apart by maker, model, and serial number, so two identical
TVs that report the same serial share a profile. **Forget** makes a display
start fresh the next time it is connected.

## Size

Under **Size**, pick each display's scaling (only scales that divide the
resolution cleanly are offered) and the cursor size. Both are remembered for
the connected display and put back at login.

## Mouse

The two side buttons switch workspaces by default, like a three-finger swipe:
the front one (nearer the tip) goes right, the back one goes left. Pick
another action for either under **Mouse**, or "Normal" for back/forward.

## Uninstalling

Removing the package undoes everything CastME changed: the displays, scaling,
cursor, and side buttons go back to your Hyprland config, and
`~/.config/castme` is deleted. **Reset everything** in the app does the same
without uninstalling.

## Shortcuts

| Key | Action |
| --- | --- |
| `1` / `Space` | Mirror |
| `2` | Extend (second screen) |
| `←` `→` `↑` `↓` | Extend to that side |
| `3` | External only (laptop screen off) |
| `4` | Laptop only (external display off) |
| `+` / `-` | Bigger or smaller cursor |
| `?` | Show or hide shortcuts |
| `Q` / `Esc` | Quit |

## Command line

```sh
castme mirror
castme extend [right|left|up|down]
castme external
castme laptop
castme scale <display> <scale>   # e.g. castme scale eDP-1 1.25
castme cursor <size|bigger|smaller>
castme cycle
castme button <front|back> <action>
castme profiles [forget <number>]
castme reset
castme status [--json]
castme daemon        # started at login; applies a display's profile when it connects
```

Handy for keybindings, e.g. bind `castme mirror` to a key.

## Safety

A screen is only turned off after the other one is confirmed on, and if the
external display is unplugged while the laptop screen is off, the laptop
screen comes back on by itself.

## Build

```sh
bin/build     # build/castme
bin/test      # unit tests, offscreen
bin/install   # makepkg -fsi: binary, launcher entry, icon, login autostart
```
