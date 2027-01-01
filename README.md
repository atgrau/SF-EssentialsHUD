# Essentials HUD

A small on-screen display for Starfield: local and universal time, food, drink and rest left, aid effects, addiction, weight, spacesuit protection, contraband, and your credits when they change, on foot and in your ship.

**[Nexus Mods](https://www.nexusmods.com/starfield/mods/19347)** · **[Download](https://github.com/atgrau/SF-EssentialsHUD/releases/latest)** · **[Website](https://atgrau.github.io/SF-EssentialsHUD/)**

![Essentials HUD on foot, on Mercury](docs/img/mercury.jpg)

| In motion | In the rain, on Jemison | In your ship |
|---|---|---|
| ![The suit protection drops and comes back, a medicine ends and the screen has some interference](docs/img/live.gif) | ![On foot, above the watch](docs/img/jemison.jpg) | ![In the ship, above the power panel](docs/img/ship.jpg) |

## New in 1.3: your credits, when they change

You get some:

![+100, and the total counts up](docs/img/credits_gain.gif)

You spend some:

![-100, and the total counts down](docs/img/credits_spend.gif)

## New in 1.1

![Addiction in red, or in orange with the time left while it is suppressed; the moon has a heart after sleeping with your partner](docs/img/new.jpg)

## Three designs

![The three designs: screen, visor and basic](docs/img/preview.png)

Choose one with `iStyle` in `EssentialsHUD.ini`, with the game open. The screen design is the default. How curved the display is, the interference, the lines and the transparency can be changed too.

## What it shows

| Status | From | Bar |
|---|---|---|
| Rest | Sleeping (Well Rested, or Emotional Security with your partner) | Thick, on top |
| Food | Eating (Fed, Well Fed, Very Well Fed) | Thin, below left |
| Drink | Drinking (Hydrated, Well Hydrated, Very Well Hydrated) | Thin, below right |

| Indicator | Shown |
|---|---|
| Clock | Local time of the planet and universal time (UT) |
| Aid effects | Medicines and chems that are working, with their time left |
| Addiction | Only while you have one: red, or orange with the time left while a medicine suppresses its symptoms |
| Weight | What you carry and your maximum. In the ship, its cargo and its capacity. Orange above 85%, red above the maximum |
| Spacesuit protection | What is left of it against the environment |
| Contraband | Only when you carry any. In the ship, also when its cargo has any |
| Credits | Only when you get or spend any: the change and your total counting to its new value, for a moment, in the middle of the screen and a little below. What you do in a shop is shown together when you leave it |

- Each bar empties as the time runs out, with the exact time next to its icon.
- It goes from green to orange below 50% and to red below 20%.
- The icons are the game's own, except the clock, rest, addiction and credits. Food and drink have one for each level of the status, and rest has a moon, with a heart for Emotional Security.
- On foot it is above the watch and hides together with it. In the ship it has its own position.
- Each indicator can be turned off, and what is not shown leaves no hole.

Food and drink need the Sustenance option turned on in Gameplay Options. Rest works without it.

It only displays: it changes no food, status or game rule, and saves nothing in your game.

## Requirements

- Starfield on Steam. After a game update the plugin does nothing until it is updated too.
- [SFSE](https://www.nexusmods.com/starfield/mods/106)
- [Address Library for SFSE Plugins](https://www.nexusmods.com/starfield/mods/3256)

## Installation

Install the [latest release](https://github.com/atgrau/SF-EssentialsHUD/releases/latest) with a mod manager, or copy its `SFSE` folder into the game's `Data` folder. Start the game through SFSE.

To uninstall it, remove `EssentialsHUD.dll` and the `EssentialsHUD` `.ini` files from `Data\SFSE\Plugins`, and the `essentialshud.json` files from `Data\SFSE\Plugins\OSF\Settings`.

## Settings

There are two ways to change them. In both, your settings survive the updates of the mod.

### With a menu, in the game

1. Install [OSF Settings](https://www.nexusmods.com/starfield/mods/18326). It is optional.
2. Press F10 in the game and choose Essentials HUD.

![The menu of Essentials HUD in OSF Settings](docs/img/menu.jpg)

Every option is there, in English, Spanish, French, German and Italian. The first time, the menu takes the values of your `.ini` files. From then on only the menu is used, and it keeps your settings in `Documents\My Games\Starfield\OSF\Settings\essentialshud.json`.

### With a file, without OSF Settings

1. Create `EssentialsHUD_custom.ini` in `Data\SFSE\Plugins`, next to `EssentialsHUD.ini`.
2. Write in it only the lines you want to change, for example:

```ini
fX = 100
bShowSuit = 0
```

It goes before `EssentialsHUD.ini`, which has every option with its default value. You can change that one too, but each update replaces it. Changes are applied about two seconds after saving the file, with the game open.

| Setting | Default | |
|---|---|---|
| `bEnabled` | 1 | 0 turns it off |
| `iStyle` | 3 | Design: 1 = basic, flat; 2 = visor, curved; 3 = screen, curved like a digital display with some interference |
| `fInterference` | 50 | Interference of the screen design; 0 = none, 100 = the most |
| `fLinesOpacity` | 22 | How dark the lines of the screen design are; 0 = none |
| `fX`, `fY` | 68, 770 | Bottom left corner: everything is stacked upwards from here, on a 1920x1080 grid whatever your resolution. On wide screens that is the middle part: go below 0 or above 1920 to reach the sides |
| `fScale` | 0.85 | Size of everything |
| `fWidth` | 300 | Length of the rest bar; food and drink take half each |
| `fRestBarHeight`, `fBarHeight` | 8, 4 | Thickness of the bars |
| `bShowRest` | 1 | Rest bar |
| `bShowContraband`, `fContrabandSize` | 1, 22 | Contraband icon |
| `bShowWeight` | 1 | Weight; in the ship, its cargo |
| `fShowWeightAbove` | 0 | Show the weight only from this % of the maximum; 0 = always |
| `fWeightOrangeAbove`, `fWeightRedAbove` | 85, 100 | When the weight changes color, in % of the maximum |
| `bShowSuit` | 1 | Spacesuit protection |
| `fShowSuitBelow` | 100 | Shown only from this percentage down; 100 = always, 99 = only when it is not full |
| `bShowLocalTime`, `bShowUniversalTime` | 1, 1 | Local time and UT |
| `b24HourClock` | 1 | 1 = 14:30, 0 = 2:30 PM |
| `bShowAid`, `fMaxAid` | 1, 4 | Aid effects, and the most lines at once (1 to 8) |
| `bShowAddiction` | 1 | Addiction to chems |
| `bShowCredits` | 1 | Your credits, when they change |
| `fCreditsX`, `fCreditsY`, `fCreditsSize` | 960, 760, 28 | Their position (the middle of the total) and size |
| `bShowTime`, `fTextSize` | 1, 16 | Times and numbers |
| `bShowIcons`, `fIconSize` | 1, 24 | Icons |
| `fShowBelowMinutes` | 0 | Show a bar only below these minutes; 0 = always |
| `bShowEmpty` | 1 | When you have no status, show its bar empty and its icon in red |
| `bShowInVehicle` | 1 | Also while driving a vehicle |
| `bShowInShip` | 1 | Also while flying your ship |
| `fShipX`, `fShipY` | 101, 740 | Position in the ship |
| `fOpacity` | 100 | 0 = invisible, 100 = solid |
| `fBackgroundOpacity` | 40 | Dark panel behind everything; 0 = none |
| `fCurve` | 50 | How curved the visor and the screen are; 0 = flat, 100 = the most, below 0 for the right side of the screen |
| `fOrangeBelow`, `fRedBelow` | 50, 20 | When the color changes, in % of the time left |
| `sGreen`, `sOrange`, `sRed` | 48FF95, FFB347, FC6270 | Colors |

## Compatibility

It adds its bars to the HUD you already have and replaces no interface file, so it works with HUD replacers that keep the structure of the original, such as StarUI HUD.

It reads the statuses of the base game. Mods that change their duration or their items work, such as [Meal Quality](https://www.nexusmods.com/starfield/mods/19318).

## Technical overview

- `Collect()` runs in the game's main thread five times per second and reads the player: active effects (statuses, aid items and addiction), weight, spacesuit protection, the two times and, every two seconds, the inventory for contraband. In the ship it reads the cargo too.
- `Draw()` runs inside the update of the two HUD movies, on foot and ship. It adds one object to each and draws the bars and icons there, only when something has changed. The interference of the screen design is a separate, small drawing on top.
- `layout.h` decides what to draw without depending on the game, so `test/` can check it and render it to `build/bars.svg`.
- The effect layout and the weight functions are not in CommonLibSF and are checked for one version of the game. That is why the plugin stays inactive on any other.

If something fails, the log is in `Documents\My Games\Starfield\SFSE\Logs\EssentialsHUD.log`.

## Building from source

Requires Git and Visual Studio with the C++ desktop tools. Run `build.cmd`. The first time it downloads [CommonLibSF](https://github.com/libxse/commonlibsf) and [spdlog](https://github.com/gabime/spdlog) and compiles them, and the header of [OSF Settings](https://github.com/ozooma10/osf-settings). Its menu is in `osf/`.

## License

Copyright (c) 2026 Artioner. [GPL-3.0-or-later](LICENSE), with the [modding exceptions](EXCEPTIONS) of CommonLibSF, which it uses.

The icon outlines in `src/icons.h` come from Starfield and belong to Bethesda Softworks / ZeniMax Media. They are not covered by this license.
