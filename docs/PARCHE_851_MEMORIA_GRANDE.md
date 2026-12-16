# Parche 851: el navegador usa la memoria del equipo (YouTube en un portátil de 16 GiB)

Marcas: `SOMA_851_MEMORIA_GRANDE` y `SOMA_851_PUERTOS`.

## Qué pasaba (ThinkPad con 16 GiB)

1. YouTube: `RangeError: script demasiado grande para la memoria del navegador (9565 KiB de fuente, 209 MiB libres)`.
2. Otras veces «La página se ha cerrado» sin fallo registrado: el proceso del navegador moría por falta de memoria (el -7000 de antes).
3. `Uncaught (in promise) DOMException: Solo se pueden transferir ArrayBuffer` (DataCloneError).

Las dos primeras tenían la misma raíz. El montón del proceso del navegador:

- se reservaba con marcos de la **reserva baja** del PMM, los primeros **512 MiB** de memoria física, que además usa todo el núcleo
  (tablas, DMA…). En un equipo con 16 GiB el navegador se quedaba sin marcos mucho antes de su tope y moría con -7000;
- tenía un tope de **768 MiB** (lo que cabía antes de la superficie, en `USER_BASE + 1 GiB`), del que el JavaScript solo podía usar
  un tercio: 256 MiB, y el módulo de YouTube de 9,5 MiB pide unos 230.

## Qué cambia

- `web_r3.c`: el montón del navegador sale de la **reserva alta** (`demand = 2`, como la voz y la IA). El núcleo lo lee (estado guardado
  y bloques de respuesta, como los PDF) con `usermode_lee_proc`: por cada trozo, sin interrupciones, carga el CR3 del proceso, copia con
  SMAP abierto y vuelve a su CR3. La superficie sigue en la reserva baja.
- `web_r3_abi.h`: la superficie pasa a `USER_BASE + 4 GiB` y el montón puede llegar a **3 GiB** (sigue siendo la mitad de lo libre al
  arrancar: con poca memoria nada cambia).
- `web_util.h`: con un montón de 1,5 GiB o más, la mitad es para JavaScript (antes un tercio). En el ThinkPad: 1,5 GiB.
- Prelude (`SOMA_851_PUERTOS`): `postMessage` y `structuredClone` aceptan `MessagePort` en la lista de transferencia. En la misma página
  llega el mismo objeto (y en `event.ports`); a un worker llega un puerto sin otro extremo (no pueden cruzar). Un puerto en los datos que
  no esté en la lista da DataCloneError, como en Chrome. Los puertos de `MessageChannel` tienen `start` y `close`.

## Comprobación

- `navegador memoria` (nueva orden; QEMU con 4 GiB): la página reserva y escribe 640 MiB en bloques de 8 MiB. Con el parche: **BIEN, 640
  MiB**. Con la reserva y el tope de antes: falla a los **248 MiB**.
- `navegador pdf` (lee bloques del montón a través de `usermode_lee_proc`), `worker`, `hilos`, `velocidad`: BIEN.
- `test_web_worker_840` (en `make test`) con tres casos nuevos de puertos: transferir con `structuredClone`, a un worker y con
  `window.postMessage` (`event.ports`).
- `tests/test_memoria_851.py` (en `make test`): la distribución de memoria (el montón no pisa la superficie, cabe en 32 bits, sale de la
  reserva alta).

No está probado en hardware real: en el ThinkPad, YouTube debería pasar del error del script.
