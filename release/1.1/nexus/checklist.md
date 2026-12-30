# Publicación 1.1 en Nexus (actualización)

Textos para copiar en inglés. Pasos en orden.

## 0. Antes de publicar: pruebas en el juego

- [x] Dormir con la pareja (Emotional Security, +15 %): la barra de descanso se llena, con 24:00 y la luna con un corazón.
- [ ] Dormir solo (Well Rested, +10 %): sigue igual que en la 1.0.
- [x] Adicción: aparece la línea roja, con su nombre en el idioma del juego. Forzarla en la consola con `player.cf "ObjectReference.AddSpell" 00268D35 1`.
- [ ] Tomar AddiJack: la línea pasa a naranja con el tiempo, y vuelve a rojo al acabar.
- [ ] Curarla con un médico: la línea se va y no deja hueco.
- [x] En la nave también sale.
- [ ] `bShowAddiction = 0`: no sale.

## 1. GitHub

- Al subir la etiqueta `v1.1` se crea la release sola, con el zip y `release/1.1/notes.md`.

## 2. Nexus

- **Version** de la página: `1.1`
- **Brief overview** (máx. 350 caracteres):
  > Local time and UT, food, drink and rest left, aid effects, addiction, weight, spacesuit protection and contraband, above your watch. In your ship, its cargo too. Every part is configurable with the game open. Replaces no HUD file: works with StarUI HUD. Needs SFSE and Address Library.
- **Detailed description:** pega `description.bbcode` entero.
- **Archivo:** `release/1.1/SF_EssentialsHUD_1.1.zip`, como versión nueva del archivo principal.
- **Description:**
  > For Starfield 1.16.244 on Steam. Needs SFSE and Address Library for SFSE Plugins.

- **Images:** añade `images/5_new_in_1.1.png` a la galería. La cabecera, la miniatura y las demás de la 1.0 siguen valiendo.

## 3. Changelog (versión 1.1)

```
Version 1.1
- Added: addiction to chems, with the time left while a medicine suppresses it (bShowAddiction).
- Fixed: rest is now shown after sleeping with a companion you are in a relationship with (Emotional Security, +15% XP), with its own icon.
```

## 4. Después de publicar

- Responder a quien avisó del descanso con la pareja.
