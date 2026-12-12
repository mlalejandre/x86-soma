# Parche 694 — Neo Geo (3): los `.zip` de MAME y `neogeo.zip`

<!-- SOMA_694_NEOGEO_ZIP -->

Casi nadie tiene sus juegos de Neo Geo en `.neo`: los tiene como los guarda MAME, un `.zip` con un archivo por chip, y la BIOS en
`neogeo.zip`. Desde este parche Consolas los abre tal cual.

## Cómo

- **Todo en el proceso de ring 3**: el `.zip` llega de fuera, así que se lee dentro de `emusvc`. El núcleo solo manda el archivo
  a trozos (como el `.neo`, parche 692) y, para reconocerlo, mira el nombre del primer chip en la cabecera local
  (`ngz_parece_juego`; en x86_64 el núcleo enlaza solo esa parte de `ng_zip.c`, compilada con `NGZ_FICHA`).
- **`src/apps/ng_zip.[ch]`**: el directorio central del `.zip` (sin ZIP64), cada archivo guardado o con DEFLATE (el inflado por
  trozos de `arc_inflate.c`, el del Compresor) y su **CRC-32 comprobado**. Luego se monta en memoria lo mismo que traería un
  `.neo`: P (`p1` al principio, `p2`/`sp2` en el mega siguiente), S (`s1`), M (`m1`), V1 (`v1`, `v2`...), V2 (`v21`...: el
  ADPCM-B de los juegos antiguos) y C (`c1` y `c2` entrelazados byte a byte, luego `c3` y `c4`...). El tipo de cada chip se
  saca de su nombre (`201-c1.c1`, `p1.bin`, `xxx-sp2.sp2`...). Un chip impar sin su par, o de distinto tamaño, y no hay juego.
- **`neogeo.zip`** es una alternativa más de la BIOS: dentro se busca la BIOS por sus nombres (las de recreativa, marcadas,
  arrancan la máquina como MVS), `sfix.sfix`, `sm1.sm1` y `000-lo.lo`. Las piezas sueltas, si están, mandan. La pieza de la
  BIOS puede pesar ahora hasta 8 MB (`EMU_PIEZA_MAX`).
- La memoria de lo montado la da quien enlaza `emu_sis.c` (`emu_reserva`/`emu_libera`: el proceso de las consolas, el núcleo de
  AArch64 o las pruebas); se suelta al cargar otro juego.
- De paso: el gestor de archivos abre en Consolas los `.a26` (690) y los `.neo` (692).

## Lo que todavía no

- **Los cartuchos cifrados (CMC42/CMC50 y los PCM2 de las ROM V)**: King of Fighters 99 en adelante, Metal Slug 3 y 4,
  Garou... necesitan descifrar los chips C y la capa fija. El `.zip` se lee, pero el juego no se verá bien. Es lo siguiente
  pendiente de la Neo Geo.
- Los `.zip` de los conjuntos «hijos» de MAME (los que solo traen los chips que cambian y toman el resto del padre).
- Juegos de más de unos 90 MB una vez montados (el montón del proceso es de 192 MB y hace falta el `.zip` y lo montado a la vez).

## Comprobado

- `tests/test_ngzip_694.c` (22) con `tests/ng_zip_694.py`, que parte la ROM de prueba del 692 en los chips de un conjunto de
  MAME (P con los bytes cambiados, C desentrelazada, V en dos) y hace un `neogeo.zip`: se listan 8 chips, la C vuelve a quedar
  igual byte a byte, y **jugar el `.zip` con `neogeo.zip` da la misma imagen y la misma RAM que el `.neo`** tras 60 cuadros. Un
  byte estropeado en `c1` no pasa (CRC), un `.zip` sin `c2` no es un juego (y lo dice), un `.zip` cortado no rompe nada.
- `make consolas-check` en QEMU: el `.zip` se juega en su proceso de ring 3 en el núcleo 1; 61 de 61 con las demás consolas.
- Núcleo x86_64 y AArch64 con `-Werror`; `test_mdapp_372`, `test_nes_379`, `test_snes_380`, `test_a26_690`, `test_ng_692` y
  `test_ngson_693` sin cambios.

## Archivos

`src/apps/ng_zip.[ch]`, `src/apps/emu_sis.[ch]`, `src/apps/md_app.c`, `src/apps/fm.c`, `src/core/emu_abi.h`,
`src/user/emusvc.c`, `tests/test_ngzip_694.c`, `tests/ng_zip_694.py`, `tests/prueba_consolas_577.py`, `Makefile`. Necesita
`make`.
