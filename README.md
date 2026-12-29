# Needs HUD

A small on-screen display for Starfield that shows how long your food, drink and rest bonuses have left.

**[Download](https://github.com/atgrau/SF-NeedsHUD/releases/latest)**

## What it shows

| Status | From | Bar |
|---|---|---|
| Rest | Sleeping (Well Rested) | Thick, on top |
| Food | Eating (Fed, Well Fed, Very Well Fed) | Thin, below left |
| Drink | Drinking (Hydrated, Well Hydrated, Very Well Hydrated) | Thin, below right |

- Each bar empties as the time runs out, with the exact time next to its icon.
- It goes from green to orange below 50% and to red below 20%.
- Food and drink use the game's own icons, one for each level of the status.
- It is shown on foot only, and hides together with the watch.

Food and drink need the Sustenance option turned on in Gameplay Options. Rest works without it.

It only displays: it changes no food, status or game rule, and saves nothing in your game.

## Requirements

- Starfield 1.16.244 on Steam. On any other version the plugin does nothing, until it is updated.
- [SFSE](https://www.nexusmods.com/starfield/mods/106)
- [Address Library for SFSE Plugins](https://www.nexusmods.com/starfield/mods/3256)

## Installation

Install the [latest release](https://github.com/atgrau/SF-NeedsHUD/releases/latest) with a mod manager, or copy its `SFSE` folder into the game's `Data` folder. Start the game through SFSE.

To uninstall it, remove `NeedsHUD.dll` and `NeedsHUD.ini` from `Data\SFSE\Plugins`.

## Settings

Edit `Data\SFSE\Plugins\NeedsHUD.ini`. Changes are applied about two seconds after saving it, with the game open.

| Setting | Default | |
|---|---|---|
| `bEnabled` | 1 | 0 turns it off |
| `fX`, `fY` | 325, 955 | Top left corner, on a 1920x1080 grid whatever your resolution |
| `fScale` | 0.85 | Size of everything |
| `fWidth` | 260 | Length of the rest bar; food and drink take half each |
| `fRestBarHeight`, `fBarHeight` | 8, 4 | Thickness of the bars |
| `bShowRest` | 1 | Rest bar |
| `bShowTime`, `fTextSize` | 1, 16 | Time left |
| `bShowIcons`, `fIconSize` | 1, 24 | Icons |
| `fShowBelowMinutes` | 0 | Show a bar only below these minutes; 0 = always |
| `bShowEmpty` | 0 | 1 = when you have no status, show its bar empty and its icon in red |
| `bShowInVehicle` | 0 | 1 = also while driving a vehicle |
| `fOpacity` | 100 | 0 = invisible, 100 = solid |
| `fBackgroundOpacity` | 0 | Dark panel behind the bars |
| `fOrangeBelow`, `fRedBelow` | 50, 20 | When the color changes, in % of the time left |
| `sGreen`, `sOrange`, `sRed` | 48FF95, FFB347, FC6270 | Colors |

## Compatibility

It adds its bars to the HUD you already have and replaces no interface file, so it works with HUD replacers that keep the structure of the original, such as StarUI HUD.

It reads the statuses of the base game. Mods that change their duration or their items work, such as [Meal Quality](https://www.nexusmods.com/starfield/mods/19318). Mods that replace the Sustenance system with their own hunger, thirst or sleep are not shown.

## Technical overview

- `Collect()` runs in the game's main thread five times per second and reads the player's active effects: the hidden effects that last as long as each food and drink status, and the one of Well Rested.
- `Draw()` runs inside the update of the HUD movie. It adds one object to it and draws the bars and icons there, only when something has changed.
- `layout.h` decides what to draw without depending on the game, so `test/` can check it and render it to `build/bars.svg`.
- The effect layout is not in CommonLibSF and was checked in 1.16.244 only. That is why the plugin stays inactive on other versions.

If something fails, the log is in `Documents\My Games\Starfield\SFSE\Logs\NeedsHUD.log`.

## Building from source

Requires Git and Visual Studio with the C++ desktop tools. Run `build.cmd`. The first time it downloads [CommonLibSF](https://github.com/libxse/commonlibsf) and [spdlog](https://github.com/gabime/spdlog) and compiles them.

## License

Copyright (c) 2026 Albert Grau. [GPL-3.0-or-later](LICENSE), with the [modding exceptions](EXCEPTIONS) of CommonLibSF, which it uses.

The food and drink icon outlines in `src/icons.h` come from Starfield and belong to Bethesda Softworks / ZeniMax Media. They are not covered by this license.
