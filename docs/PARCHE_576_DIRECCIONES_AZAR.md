# Parche 576 — Los programas de ring 3, en direcciones al azar

<!-- SOMA_576_DIRECCIONES_AZAR -->

Hallazgo S2 del informe: los procesos de ring 3 se cargaban siempre en `USER_BASE` y su pila siempre en `USER_STACK_VA`. Un fallo
de memoria en un servicio que lee datos de Internet (el motor web, los decodificadores de imágenes, el PDF, el correo) se podía
explotar con direcciones conocidas de antemano.

## El cambio

- **Enlazado PIE.** Los programas de usuario se compilaban ya con `-fPIE`; ahora se enlazan con `-static-pie` y un guion propio
  (`src/user/user_pie.ld`: empiezan en 0, mismos dos segmentos R+X y R+W, nunca W+X; `.rela.dyn` con el código, `.dynamic`,
  `.data.rel.ro` y `.got` con los datos). 24 de los 26 programas: todos menos `voz` e `ia` (C++ con su propio guion; se cargan en
  su sitio fijo como antes). Lo que compila el propio SOMA (`cc -run`) sigue siendo ET_EXEC en sitio fijo.
- **Validador ELF** (`src/core/elf.c`, sin cambios para ET_EXEC): acepta ET_DYN con un `PT_DYNAMIC`, sin intérprete ni bibliotecas
  (`DT_NEEDED`, `DT_REL`, `DT_RELR`, `DT_JMPREL` con tamaño se rechazan) y con reubicaciones solo `R_X86_64_RELATIVE` sin símbolo,
  todas dentro de los segmentos. Devuelve `pie`, `span` y dónde están; `elf_reubica` las aplica.
- **Cargador** (`usermode.c`): un PIE se carga en `USER_BASE` + un número de páginas al azar (de `rng_bytes`) entre 0 y lo que sobra
  del área de 12 MiB (para un programa pequeño, ~3.000 sitios; para el motor web, menos). La pila de cualquier proceso va a una
  página al azar entre el final del área de código y su sitio de siempre (1.025 sitios); las regiones prestadas (servicios, voz)
  siguen en sus direcciones, que son parte de su contrato y no son ejecutables.
- **Informes de fallo**: «programa cargado en 0x… : en el ELF, 0x…» (para `addr2line`).
- `soma.aslr=off` en la línea del arranque: todo en su sitio fijo, como antes.

Lo que queda: el núcleo (montículo, pilas) sigue en direcciones fijas, y `voz` e `ia`.

## Comprobado

- Dos arranques, `exec /bin/fault.elf` dos veces en cada uno: cuatro direcciones de carga distintas
  (`0x80009BB000`, `0x80009FC000`, `0x8000666000`, `0x8000B9F000`); el fallo sale en el mismo sitio del ELF (`0x23`).
- `make sbx-check` (servicios aislados, navegador, imágenes, PDF, correo, TLS, red, fuentes): todo bien. `usfuzz`: limpio.
  Python y el compilador de C (`test_cc_265`: 52/52). `boot-smoke`, `cpu-matrix`, `perf-check`.
- `test_elf`: el validador con los 26 programas reales y su fuzz (204.874 comprobaciones).
- `soak-check`: falló 2 de 3 veces por la caché de 4,4 MiB del navegador que va y viene entre rondas (ya conocida en el 542); no es
  de este parche.
- Necesita `make` (cambian el núcleo y todos los programas).
