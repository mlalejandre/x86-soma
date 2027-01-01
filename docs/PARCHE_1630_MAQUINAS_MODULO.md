# Parche 1630: las máquinas, fuera del núcleo

<!-- SOMA_1630_MAQUINAS_MODULO -->

Va encima del 1629.

Los programas aislados de las consolas (`emusvc`), el Deconstructor (`decosvc`), SOMA PC (`pcsvc`) y SOMA Mac (`macsvc`) iban **sin comprimir dentro de la imagen del núcleo**: 4,4 MiB ocupados desde el arranque, se abrieran o no. Ahora van comprimidos en `programas.mod`, como el navegador, Python o el reproductor de vídeo desde el 643.

| | 1629 | 1630 |
|---|---|---|
| Datos del núcleo (`.data`) | 6,8 MiB | 2,4 MiB |
| `programas.mod` | 16,3 MiB | 18,5 MiB |
| Imagen ISO | 65,5 MB | 63,3 MB |

Son 2,2 MiB menos de memoria en total, y el núcleo mide 31,4 MiB de los 94 que tiene de límite.

## Cómo funciona

`sbx_lanza_mod()` descomprime el programa con el servicio aislado `zdec`, comprueba su huella, lo carga y suelta la copia antes de volver. Lo demás no cambia. Se hace una vez al abrir la máquina o la partida; con la partida en marcha no cuesta nada. Si falta `programas.mod`, la aplicación dice que no pudo arrancar, como ya hacía si faltaba memoria.

## Pruebas

- La autoprueba del sistema (`sbx-check`) descomprime ya los diez programas del módulo.
- `tests/prueba_consolas_577.py`, `tests/prueba_somapc_1203.py` y `tests/prueba_somamac_1224.py`, en QEMU.
