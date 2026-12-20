# CastME

![CastME](docs/screenshot.png)

Pick how a connected TV, monitor, or projector is used on Hyprland: one click
to mirror, extend, or show only one of the screens. When a display is plugged
in, CastME mirrors it automatically (change that under "When a display is
plugged in").

Changes are runtime monitor rules sent through `hyprctl`, so your Hyprland
config files are never edited; `hyprctl reload` returns to them.

## Size

Under **Size**, pick each display's scaling (only scales that divide the
resolution cleanly are offered) and the cursor size. Both are remembered and
put back at login.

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
castme reset
castme status [--json]
castme daemon        # started at login; applies the plug-in default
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
