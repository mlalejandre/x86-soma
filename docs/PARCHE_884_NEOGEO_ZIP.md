# Parche 884 — Los juegos de Neo Geo en .zip ya no salen como de MSX

<!-- SOMA_884_NEOGEO_ZIP -->

Algunos juegos de Neo Geo en `.zip` (los juegos de MAME o FBNeo: un archivo por chip) no se abrían. Consolas decía que eran de
otra consola: de MSX, o de Mega Drive.

## Por qué

Para saber si un `.zip` es de Neo Geo se miraba **solo el primer archivo** que lleva dentro (`ngz_parece_juego`, con los primeros
512 bytes del `.zip`). Si ese primer archivo no tenía nombre de chip, el `.zip` no se reconocía como de Neo Geo. Pasa, por ejemplo,
con un texto, una PAL o un nombre como `kof98_p1.rom`, con `_` en vez de `-`.

Entonces entraba la regla del 738 para cualquier consola: la consola sale de la **extensión** del primer archivo de dentro que
encaje. Con `.rom` sale MSX; con `.bin`, Mega Drive. Se intentaba jugar un chip suelto en otra consola.

## El arreglo

- **`emu_zip_rom`** (`emu_sis.c`), antes de mirar extensiones, recorre los nombres de **todos** los archivos del `.zip` (su
  directorio central). Si hay programa (`p1`, `ep1`, `pg1`, `sp2`…) y gráficos (`c1`, `c2`…), es un juego de Neo Geo y va entero a
  la Neo Geo, a trozos, como los que ya se reconocían. Vale para abrirlo y para la biblioteca.
- **Los nombres de chip** (`ng_zip.c`) admiten `_` como separador, igual que `-`: `prueba_p1.rom` es el chip P1. Así el montaje del
  juego también los encuentra.
- Un `.zip` con una ROM de MSX de verdad (`juego.rom`, sin chips de Neo Geo) sigue siendo de MSX. `neogeo.zip` (la BIOS) no es un
  juego.

## Pruebas

`test_ngzip_694` (dentro de `make test`), con `tests/ng_zip_884.py`. Ese script hace, a partir del `.zip` de prueba del 694, una
variante con `leeme.txt` delante y los chips como `prueba_p1.rom`, y un `.zip` de MSX. Se comprueba que:

- la primera entrada sola no parece de Neo Geo, pero el `.zip` entero sí;
- el de MAME sigue igual;
- el de MSX sigue siendo de MSX y la BIOS no es un juego;
- la variante **se juega** y da la misma imagen que el `.neo` tras 60 cuadros.

Resultado: 34 comprobaciones, 0 fallos.
