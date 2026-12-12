# Parche 720 — La carpeta de ROM, con una subcarpeta por consola

Marcador: `SOMA_720_CARPETA_ROMS`

Las ROM van en la partición de SOMA, en `/usuario/roms`, con una subcarpeta por consola. Consolas las crea al buscar juegos (si ya
existen, no pasa nada) y permite abrirlas desde la Juegoteca.

| Consola | Carpeta | Consola | Carpeta |
|---|---|---|---|
| Mega Drive | `megadrive` | Game Boy | `gameboy` |
| Master System | `mastersystem` | Game Boy Color | `gameboycolor` |
| Game Gear | `gamegear` | Game Boy Advance | `gameboyadvance` |
| SG-1000 | `sg1000` | Atari 2600 | `atari2600` |
| 32X | `32x` | Atari 7800 | `atari7800` |
| Mega-CD | `megacd` | Lynx | `lynx` |
| NES | `nes` | Neo Geo | `neogeo` |
| Super Nintendo | `snes` | Neo Geo CD | `neogeocd` |
| PC Engine | `pcengine` | Neo Geo Pocket (Color) | `neogeopocket`, `neogeopocketcolor` |
| ColecoVision | `colecovision` | WonderSwan (Color) | `wonderswan`, `wonderswancolor` |
| MSX | `msx` | BIOS | `bios` |

Todos estos nombres ya los reconocía la Juegoteca (`jt_consola_por_carpeta`), así que lo que se deja en cada carpeta cuenta como de
esa consola. La lista está en `jt_carpeta_rom()` (`juegoteca.c`).

## En la Juegoteca

- **Carpeta ROM** (abajo, en la barra lateral) abre la carpeta en Archivos. Si hay una consola elegida, abre la suya; si no,
  `/usuario/roms`.
- **Ordenar:** si hay ROM en `/usuario/Descargas` (lo que bajas con el navegador de SOMA), aparece un aviso encima de las carátulas
  con el botón «Ordenar». Lleva cada ROM a la carpeta de su consola, que se reconoce por su cabecera, como al jugar. Los discos
  (`.cue` con sus `.bin`) no se mueven, porque son varios archivos. Si el archivo está en otra unidad, tampoco: eso se hace desde
  Archivos. Lo que ya está en `/usuario/roms` no se toca.
- El mensaje de «no hay ROM» explica dónde ponerlas.

## En el terminal

```
megadrive roms             las carpetas y cuántos juegos hay en cada una
megadrive roms abre        abre /usuario/roms en Archivos
megadrive roms ordena      lleva las ROM de /usuario/Descargas a la carpeta de su consola
```

## Pruebas

`test_mdapp_372` comprueba que:

- se crean las 23 carpetas y la de las BIOS;
- cada carpeta se reconoce como de su consola;
- una ROM de Game Boy en Descargas sale en la biblioteca, «Ordenar» la lleva a `/usuario/roms/gameboy` y no deja copia;
- con la Game Boy elegida, «Carpeta ROM» abre su carpeta;
- `megadrive roms` lista las carpetas.
