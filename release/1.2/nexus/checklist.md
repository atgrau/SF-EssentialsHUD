# Publicación 1.2 en Nexus (actualización)

## 0. Antes de publicar: pruebas en el juego

- [x] Con OSF Settings: Essentials HUD sale en su menú, en el idioma del juego, y sin avisos en Mod Issues.
- [x] Cambiar posición, tamaño, diseño y un color: se ve al cerrar el menú.
- [ ] Apagar y encender el HUD desde el menú.
- [x] Reiniciar el juego: los cambios siguen.
- [ ] Con un `.ini` cambiado y sin `Documents/My Games/Starfield/OSF/Settings/essentialshud.json`: el menú empieza con esos valores.
- [ ] Sin OSF Settings: el `.ini` funciona como antes, también con el juego abierto.
- [ ] Sin OSF Settings: `EssentialsHUD_custom.ini` con `fX = 300` mueve el HUD, y al borrarlo vuelve a su sitio.

## 1. GitHub

- Subir la etiqueta `v1.2`.
- Subir `main` a la vez que la etiqueta: la web ya dice «Download 1.2» y enseña el menú.

## 2. Nexus

- **Version:** `1.2` · **Archivo:** `release/1.2/SF_EssentialsHUD_1.2.zip`
- **Brief overview** (máx. 350 caracteres):
  > Local time and UT, food, drink and rest left, aid effects, addiction, weight, suit protection and contraband, above your watch. In your ship, its cargo too. Every option can be changed in the game, with a menu (OSF Settings, optional) or a file. Replaces no HUD file: works with StarUI HUD. Needs SFSE and Address Library.
- **Detailed description:** pega `description.bbcode` entero.
- **Images:** añade `images/6_menu.png` a la galería. La de la descripción sale de la web: súbela antes (paso 1).
- **Requirements:** añade OSF Settings (mod 18326) con la nota `Optional: in-game menu`.

## 3. Changelog (versión 1.2)

```
Added: a menu in the game with every option, in five languages. It needs OSF Settings, which is optional.
The first time, the menu takes the values of your .ini files. From then on only the menu is used.
Added: EssentialsHUD_custom.ini, for your own changes without the menu. Updates do not replace it.
If you changed EssentialsHUD.ini, copy your lines to EssentialsHUD_custom.ini before updating.
```
