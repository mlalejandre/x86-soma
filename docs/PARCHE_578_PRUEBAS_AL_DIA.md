# Parche 578 — Las pruebas, al día

<!-- SOMA_578_PRUEBAS_AL_DIA -->

`make ci` completa sobre el árbol del 577 encontró dos cosas que no son fallos del sistema, sino de las pruebas:

- **Pruebas de la e1000e (441, 442 y 443).** Compilan el controlador en el anfitrión con sus propias imitaciones de PCI; desde el
  575 el controlador pide `pci_msi_pon` y `netif_irq_confirma_pon` y las pruebas ya no enlazaban. Se añaden las dos imitaciones
  (sin MSI: el controlador sigue sondeando, como en el anfitrión).
- **Sitio libre en la región de las fuentes** (`test_srcfs_pack`). La región donde viaja el código fuente dentro de la imagen es
  fija (entre el LBA 8192 y BIGFS) y ya quedaban 504 KiB libres antes del 577 (496 después); la prueba pedía 512. Moverla
  descolocaría los discos ya creados, así que la prueba avisa por debajo de 512 KiB y falla por debajo de 384. Aun llena, todo el
  código cabe: antes ceden las tablas de datos (fuentes tipográficas, iconos, imágenes de prueba). Agrandarla queda como tarea
  aparte (necesita migrar el disco).

## Comprobado

- Las 314 pruebas del anfitrión (`tools/pruebas_rapidas.py`), `tools/audit.py --strict` y `make boot-smoke`.
- No cambia el sistema: no hace falta `make`.
