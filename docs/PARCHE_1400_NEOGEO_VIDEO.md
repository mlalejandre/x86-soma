# Parche 1400: la Neo Geo dibuja como la consola al reducir y al oscurecer

<!-- SOMA_1400_NEOGEO_VIDEO -->

Primer parche de la suite para crear juegos de Neo Geo (Neo Forge Studio, nombre provisional). Antes de construir encima del
emulador hay que quitar lo que SOMA hace distinto de la máquina: si no, un juego hecho aquí se vería bien en SOMA y mal en la
consola.

## Qué pasaba

- **Un sprite reducido en vertical dejaba hueco debajo.** La consola no lo deja: mientras dura la ventana del sprite, repite la
  última línea de su casilla 15. En SOMA no se veía, y tampoco contaba para el límite de 96 sprites por línea.
- **Las líneas que se saltan al reducir** se calculaban, aunque SOMA ya cargaba la tabla de la placa (`000-lo.lo`) si venía con la
  BIOS. No siempre salían las mismas que en la consola.
- **Los sprites de 33 casillas**, que se usan para los fondos, no se repetían en bucle al reducirlos.
- **El modo sombra** se guardaba y no se aplicaba.
- **Un `.neo` de más de 96 MiB** no se abría. El vídeo direcciona 128 MiB solo de sprites.
- **Un `.zip` grande** no tenía sitio para descomprimirse: el proceso recibía memoria para el `.zip` y 64 MiB más.

## Qué cambia

- `ng_encoge` (`src/apps/ng.c`) dice qué casilla y qué línea salen en cada línea de un sprite: con la tabla de la placa si la hay y,
  si no, con la cuenta. Sin la tabla el tamaño es exacto, pero alguna línea saltada puede no ser la misma.
- La tabla se comprueba al cargarla: sin reducir, cada línea tiene que ser la suya. Una dañada no se usa.
- La sombra se aplica línea a línea, así que vale para oscurecer solo una parte de la pantalla.
- `NG_ROM_MAX` pasa a 174 MiB, lo que suma el cartucho más grande posible (abajo). El proceso de la Neo Geo recibe el máximo de memoria
  (192 MiB), que solo gasta si la usa.

## El cartucho más grande

| Memoria | Máximo | Por qué |
|---|---|---|
| C, sprites | 128 MiB | 20 bits de casilla, a 128 bytes |
| V, muestras | 16 + 16 MiB | dos memorias separadas en el YM2610 (ADPCM-A y ADPCM-B), de 24 bits |
| P, programa | 9 MiB | 1 fijo y 8 bancos de 1 MiB |
| M, programa del Z80 | 4 MiB | bancos de 16 KB con número de 8 bits (SOMA admitía 1) |
| S, capa fija | 512 KiB | 128 KiB por 4 bancos |

Son 173,5 MiB, unos 1.390 megabits, iguales en la AES y en la MVS. El límite es para un `.neo`. Un `.zip` tiene que caber junto con el
juego ya descomprimido en los 192 MiB del proceso: vale para juegos de unos 100 MiB.

## De dónde sale cada dato

- La tabla, la segunda mitad al revés, la línea repetida, las 33 casillas y los 20 bits de casilla: la wiki de NeoGeo Development
  ([L0 ROM](https://wiki.neogeodev.org/index.php?title=L0_ROM),
  [Sprite shrinking](https://wiki.neogeodev.org/index.php?title=Sprite_shrinking),
  [Sprites](https://wiki.neogeodev.org/index.php?title=Sprites)).
- Los tamaños: la misma wiki ([especificaciones](https://wiki.neogeodev.org/index.php/General_specifications) y
  [bancos del Z80](https://wiki.neogeodev.org/index.php?title=Z80_bankswitching)). Los 8 bancos de programa son los que ya emulaba SOMA.
- La sombra: los valores de las resistencias son los que se han publicado (220, 470, 1000, 2200 y 3900 ohmios, y 150 la de sombra).
  Que la de sombra va a masa, y por tanto el 56 %, **es una deducción**: lo tiene que confirmar la ROM de calibración en una consola.

## Lo que falta

- **Los juegos con protección o cifrados.** Caber no basta: los `.zip` cifrados y los cartuchos con chips propios siguen sin funcionar.
- **Los bancos de la capa fija** (Garou, King of Fighters 2000, SVC...). La documentación de uno de los dos tipos está incompleta y
  no hay con qué comprobarlo aquí.
- **La consola de verdad.** Todo esto sigue la documentación; nada se ha comparado con una Neo Geo.

## Pruebas

`tests/test_ng_1400.c`, con la VRAM puesta a mano y sin BIOS: las líneas de la tabla que publica la wiki para el valor $1B, la línea
que se repite, el bucle de 33 casillas, el límite de 96 en las líneas repetidas, la sombra desde una línea concreta, la casilla
$FFFFF con 128 MiB de sprites y cualquier valor sin salirse de la casilla. `tests/ng_zip_694.py` lleva ahora una tabla válida.
