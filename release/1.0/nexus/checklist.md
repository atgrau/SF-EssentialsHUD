# Publicación 1.0 en Nexus (mod nuevo)

Textos para copiar en inglés. Pasos en orden.

## 0. Antes de publicar: pruebas en el juego

- [ ] Los tiempos se leen bien y nada pisa el HUD, ni a pie ni en la nave.
- [ ] Al conducir, dialogar y abrir el escáner, se oculta y luego vuelve.
- [ ] Peso: igual que en el inventario; naranja cerca del límite y rojo al pasarse.
- [ ] Nave: carga y capacidad iguales que en la bodega.
- [ ] Protección del traje: aparece en un ambiente hostil, baja y desaparece al recuperarse.
- [ ] Dolencias: un icono por cada una, con el color del menú de estado.
- [ ] Medicinas y drogas: nombre y tiempo correctos.
- [ ] Contrabando: el icono sale al llevarlo encima o en la bodega, y se va al soltarlo.
- [ ] `bShowEmpty = 1`: barras vacías e iconos rojos. Con Sustenance apagado, solo la del descanso.
- [ ] Cargar otra partida y volver al menú principal: sin cierres.
- [ ] Con el HUD original, sin StarUI HUD: también salen.
- [ ] Sin Meal Quality: comida, bebida y descanso funcionan.

## 1. GitHub (antes que Nexus: la GPL obliga a publicar el código)

- Hacer **público** el repositorio: Settings > General > Danger Zone > Change repository visibility.
- Activar la web: Settings > Pages > Deploy from a branch > `main`, carpeta `/docs`. Queda en https://atgrau.github.io/SF-EssentialsHUD/
- **About:** `Starfield HUD for food, drink, rest, afflictions, aid effects, weight, cargo, suit protection and contraband. SFSE plugin.`
- **Release:** etiqueta `v1.0`, título `Essentials HUD 1.0`, con `release/1.0/SF_EssentialsHUD_1.0.zip`.

## 2. Crear la página

- Nexus Mods > Starfield > Upload a mod.
- **Name:** `Essentials HUD` · **Version:** `1.0` · **Category:** User Interface
- **Brief overview** (máx. 350 caracteres):
  > Food, drink and rest left, afflictions, aid effects, weight, spacesuit protection and contraband, next to your watch. In your ship, its cargo too. Every part is configurable with the game open. Replaces no HUD file: works with StarUI HUD. Needs SFSE and Address Library.
- **Detailed description:** pega `description.bbcode` entero.

## 3. Files

- **Archivo:** `release/1.0/SF_EssentialsHUD_1.0.zip`
- **Name:** `Essentials HUD` · **Version:** `1.0` · **Category:** Main Files
- **Description:**
  > For Starfield 1.16.244 on Steam. Needs SFSE and Address Library for SFSE Plugins.

## 4. Requirements

- [SFSE](https://www.nexusmods.com/starfield/mods/106)
- [Address Library for SFSE Plugins](https://www.nexusmods.com/starfield/mods/3256)

## 5. Images

Capturas reales del juego, en inglés y 16:9:

- [ ] Principal: las tres barras en verde junto al reloj, con un fondo oscuro o liso.
- [ ] Las barras en naranja y rojo.
- [ ] `bShowEmpty = 1` con los iconos rojos.
- [ ] En la nave, con la barra de carga.
- [ ] Dolencias, medicinas y traje a la vez.
- [ ] Un recorte ampliado de las barras.

Si el mod, las imágenes o los textos se hicieron con ayuda de IA, márcalo en la casilla de contenido generado por IA.

## 6. Permissions

La GPL no permite las restricciones de los otros mods.

| Campo | Valor |
|---|---|
| Upload permission | Permitido, con crédito |
| Modification permission | Permitido, con crédito |
| Conversion permission | Permitido, con crédito |
| Asset use permission | Permitido, con crédito |
| Author notes | GPL-3.0-or-later with the CommonLibSF modding exceptions: modified versions must stay under the same license and publish their source. Source: https://github.com/atgrau/SF-EssentialsHUD. The icons belong to Bethesda. |

## 7. Changelog (versión 1.0)

```
Version 1.0
- First release.
```

## 8. Después de publicar

- Añadir el enlace de Nexus al README y a «My other mods» de Meal Quality, Fast Travel Restrictions y Out of Stock.
- Con cada actualización de Starfield, revisar la DLL: en una versión nueva del juego no hace nada.
