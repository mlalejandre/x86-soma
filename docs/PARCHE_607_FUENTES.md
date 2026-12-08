# Parche 607 — Fuentes del sistema sin límite de espacio

<!-- SOMA_607_FUENTES -->

Sugerencia 14 de la valoración. La región del disco con el código fuente de SOMA (SRCFS, la que leen `src_ls`, `src_cat`,
`src_grep` y el agente) tenía 4 MiB pegados a BIGFS y estaba al 88 %. Además el índice admitía 1023 archivos y ya había 937. En
el pendrive había otro problema: esa región está en la partición DATOS, que no se toca al actualizar, así que allí quedaba vacía.

## La solución

Agrandar la región habría obligado a mover BIGFS en todos los pendrives ya grabados. En vez de eso, las fuentes viajan con el
núcleo:

- **`tools/srcfs_modulo.py`** empaqueta `src/` en `build/<arch>/fuentes.srcfs`.
  - Formato `SRCFSv04`: el de v03 (bloques LZMA de unos 512 KiB con CRC-32), con el tamaño del índice en la cabecera.
  - Hoy son 895 fuentes, 17 MiB que quedan en 3,6 MiB.
  - Solo reescribe el archivo si cambia, así que `make` no rehace la ISO sin motivo.
- **GRUB lo carga como módulo**:
  - en `build/soma.iso` (Multiboot 1, `module`);
  - en la ISO del T480s y dentro de `BOOTX64.EFI` (Multiboot 2, `module2`), en todas las entradas del menú.

  Si el archivo no está, arranca igual que antes.
- **El núcleo**:
  - `bootinfo` lee ahora también los módulos de Multiboot 1 y admite 8 en vez de 4;
  - `srcfs.c` busca `fuentes.srcfs` y, si está, lo usa en su sitio, en memoria y sin copiarlo (el gestor de memoria ya reserva
    los módulos);
  - si no está, lee el disco como siempre: `SRCFSv01` a `v03` siguen funcionando.
  - Al arrancar dice `SRCFS: fuentes del modulo de arranque (N KiB)`.

Así no hay más límite que la RAM, con un tope de 256 bloques: 128 MiB de fuentes. Las fuentes coinciden siempre con el núcleo
que arranca, y el modo RAM (`soma.ram=1`) ya no tiene que copiarlas.

## Comprobado

- `tests/test_srcfs.c --modulo` (anfitrión, en `make test`):
  - el lector del núcleo lee el módulo real;
  - cada archivo coincide byte a byte con `src/`;
  - no se lee ni un sector del disco;
  - se rechaza una imagen que no sea v04.

  Las pruebas del disco (v03 y disco estropeado) siguen pasando.
- `tests/prueba_fuentes_607.py` (QEMU):
  - el núcleo usa el módulo y `src_ls` ve las 895 fuentes;
  - `src_grep` encuentra este parche, `src_cat` lee `core/thread.c` y `user/` está;
  - grabando un pendrive con `soma_disco.grabar` y arrancando con UEFI (OVMF), el núcleo también usa el módulo y `src_grep`
    funciona.
- `grub-script-check` acepta los dos menús. `tools/audit.py` dice "coherente". aarch64 compila.

Necesita `make`. Para el pendrive, `make t480s-usb` (o `construyeimagen.py`) y volver a grabar.
