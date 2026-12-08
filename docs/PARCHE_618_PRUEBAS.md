# Parche 618 — Pruebas al día

<!-- SOMA_618_PRUEBAS -->

Al pasar todas las pruebas rápidas después de los parches 599 a 617 (324 grupos), tres fallaban. No eran fallos del sistema: las
pruebas se habían quedado atrás.

- **`test_micrec_177`**: no enlazaba. Desde el 604 la grabadora pide permiso para usar el micrófono (`perm_ok`) y la prueba no lo
  tenía. Se añade un sustituto que concede el permiso.
- **`test_grub_492`**: buscaba el texto exacto de las entradas del menú de GRUB de QEMU. El 607 añadió dentro la carga del módulo
  de fuentes. Ahora acepta las dos formas, y sigue exigiendo que las tres entradas arranquen solo si el núcleo cargó.
- **`test_srcfs_pack`**: fallaba con menos de 384 KiB libres en la región de fuentes del disco. Desde el 607 las fuentes van como
  módulo de arranque, sin límite, y esa región es solo la copia de los discos antiguos. Ahora falla solo si no cabe, y por debajo
  de 512 KiB sigue avisando.

Con esto, las 324 pruebas rápidas pasan.
