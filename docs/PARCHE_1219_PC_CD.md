# Parche 1219: SOMA PC tiene lector de CD-ROM

<!-- SOMA_1219_PC_CD -->

Va encima del 1218. El plan está en [SOMA_PC.md](SOMA_PC.md).

## Qué hace

- **Una unidad más, D:**, con su icono, su luz y su botón de sacar. Vale con imágenes **.iso**, **.cue** (con sus .bin o .wav, en la misma carpeta) y .bin sueltos de 2352 bytes por sector. Se pone pulsando la unidad o soltando el archivo encima, y se puede cambiar con la máquina encendida. En la Terminal, `abrir somapc disco d RUTA` y `disco d fuera`.
- **DOS lo ve sin instalar nada**: ni controlador ni MSCDEX. Lo pone S.COM, el mismo programa de la unidad S:, que SOMA actualiza solo en `C:\SOMA`. Coge la primera letra libre desde D:.
- **Los juegos lo encuentran** como siempre: por MSCDEX (INT 2Fh, AH=15h, versión 2.23) o hablando directamente con el controlador.
- **Música del CD**: las pistas de audio suenan mezcladas con la Sound Blaster, con su propio volumen en el mezclador de la SB16.

## Cómo está hecho

- `src/apps/pc_cd.[ch]`, dentro de la máquina aislada: lee ISO 9660, contesta a MSCDEX y al controlador, y mezcla la música (de 44100 a 49716 muestras por segundo).
- `src/apps/pc_cdimg.[ch]`, en la ventana: abre la imagen y da sectores. El .cue lo entiende `disco.c`, el de las consolas con CD, que ahora admite 40 archivos por disco (antes 8).
- `tests/asm/pc_s_1205.asm`: S.COM lleva ahora la cabecera de un controlador de CD (`SOMACD01`). Mide 744 bytes.

## Qué falta

- Los programas que hablan con el lector por sus puertos (IDE/ATAPI), como Windows 95 o los que traen su propio controlador: va en el parche siguiente.
- Los discos con Joliet o Rock Ridge se leen por sus nombres cortos. Los nombres de más de 8 y 3 letras se recortan, y si dos quedan iguales solo se abre el primero.

## Comprobado

- `tests/test_pc_cd_1219.c`, en `make test`, con un CD hecho por `tests/pc_cd_1219.py`: las cuatro formas de imagen sector a sector, los archivos, MSCDEX, el controlador, la música muestra a muestra, cambiar de disco y 3000 discos estropeados al azar.
- Con FreeDOS (`PC_DOS`): `dir`, `type`, `copy` y entrar en carpetas de D:, y un reproductor pequeño que busca el controlador y toca una pista.
- Con un disco hecho por otro programa (xorriso, con Joliet y Rock Ridge): un archivo de 3 MB, igual.
- En SOMA entero con QEMU (`tests/prueba_somapc_cd_1219.py`): un .iso, cambiarlo por un .cue con la máquina encendida y sacarlo.
- Las consolas con CD (`test_ngcd_715` y `test_mcd_716`), igual que antes.
- **Sin probar**: juegos comerciales en CD y el T480s.

## Archivos protegidos

No toca ninguno.
