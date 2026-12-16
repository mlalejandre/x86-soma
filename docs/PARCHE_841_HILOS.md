# Parche 841: SharedArrayBuffer, Atomics e hilos de WebAssembly

Marca: `SOMA_841_HILOS`.

## El problema

Con los workers del 840 faltaba la otra mitad de los hilos de la web: memoria que se ve a la vez desde varios sitios.

- `SharedArrayBuffer` era un `ArrayBuffer` más: al mandarlo a un worker se copiaba.
- `Atomics` era un apaño en JS: `wait` siempre decía `timed-out` y `notify` no despertaba a nadie.
- WebAssembly rechazaba la memoria compartida y las órdenes atómicas (0xFE). Eso es lo que usa un programa de C o C++ con
  hilos compilado con Emscripten (`-pthread`).

## Lo que cambia

- **`SharedArrayBuffer` de verdad**:
  - su memoria es un bloque fuera de los arenas (`struct wshared`, kmalloc) con cuenta de referencias: una por cada motor
    (página o worker) al que ha llegado, más una por cada mensaje en vuelo;
  - `postMessage` y `structuredClone` lo comparten en vez de copiarlo;
  - el bloque se libera cuando lo suelta el último.
- **`Atomics` nativo** (`src/apps/web_js_atomics.c`) sobre arrays tipados enteros:
  - `load`, `store`, `add`, `sub`, `and`, `or`, `xor`, `exchange`, `compareExchange`, `isLockFree`, `wait`, `notify`,
    `waitAsync` y `pause`;
  - con las comprobaciones de la especificación: tipo de array, índice, buffer compartido para `wait`.
- **Esperar sin un segundo hilo**. Todos los motores van en el mismo hilo del sistema:
  - **`Atomics.wait` en un worker** no puede parar el hilo. Mientras duerme mueve a los demás motores del árbol
    (`js_wk_sched`): la página y los otros workers que no están a mitad de una tarea. Así sigue hasta que alguien hace
    `notify` o vence el plazo. Si nadie lo despierta en 60 s, da error en vez de colgar.
  - **En la página**, `Atomics.wait` da `TypeError`, como en los navegadores (el hilo principal no puede bloquearse).
  - **`waitAsync`** devuelve una promesa que se resuelve al bombear la página.
  - **Espera activa de la página**: un bucle de `Atomics.load` o `compareExchange` deja avanzar a los workers cada
    milisegundo (`js_wk_asiste`). Es lo que hace Emscripten en el hilo principal. Solo actúa si la tarea ya lleva 3 ms:
    desde una tarea corta, un worker que se pusiera a esperarla no podría volver hasta que ella acabara.
  - **Un worker de un Blob o de un `data:`** arranca enseguida, sin esperar a una promesa. Así una página que lo crea y se
    pone a esperar en la misma tarea no se queda sin él.
- **WebAssembly**:
  - **Memoria compartida**:
    - límites con la marca 3 (`shared` exige máximo);
    - `new WebAssembly.Memory({shared: true})`;
    - importar una memoria compartida o no tiene que casar (`LinkError`);
    - se reserva hasta el máximo (como mucho 64 MiB) para crecer sin moverse. Si crece en un motor, los demás la ven más
      grande (`mem_al_dia`).
  - **Las órdenes atómicas (0xFE)**:
    - cargas y guardados de 8 a 64 bits;
    - `add`/`sub`/`and`/`or`/`xor`/`xchg`/`cmpxchg`;
    - `memory.atomic.notify`, `wait32`, `wait64` y `atomic.fence`;
    - trampa si el acceso está desalineado, si se hace `wait` en una memoria no compartida o si se hace `wait` en la página.
  - **Entre motores**: una `WebAssembly.Memory` compartida se puede mandar a un worker (clonado `'Y'`).
- **`crossOriginIsolated`** es `false`, como una página sin COOP/COEP. `SharedArrayBuffer` está igualmente, como en Chrome
  antes de la versión 92.

## Pruebas

- **`tests/gen_wasm_841.py`**:
  - hace un módulo con las 63 órdenes atómicas de memoria, `notify` y `fence` sobre una memoria compartida importada;
  - Node (V8) lo ejecuta con 64 entradas por orden: direcciones alineadas, desalineadas y fuera de la memoria;
  - guarda un resumen por orden en `tests/web_wasm_841_casos.h`.
- **`tests/test_web_hilos_841.c`** (anfitrión, ASan/UBSan):
  - las 65 iguales que V8 (resultados, memoria y trampas).
  - 11 casos con workers:
    - `Atomics.wait` despertado por la página, y con plazo vencido y valor distinto;
    - `waitAsync` despertado por un worker y con plazo;
    - espera activa de la página, también en la misma tarea que crea el worker;
    - dos workers que suman con `i32.atomic.rmw.add` en una memoria compartida;
    - una memoria que crece en un worker;
    - `wait32`/`wait64` de wasm en un worker (distinto, vencido, despertado);
    - lo que no se puede (`TypeError`, `RangeError`, `DataCloneError`, trampa de `wait` en la página).
- **`tests/test_hilos_841.py`**: prueba de fuente.
- **QEMU**: `navegador hilos`. Un worker espera con `Atomics.wait` hasta que la página hace `notify`, y dos workers suman 500
  cada uno con atómicas de wasm (`BIEN: W841:ok:77,function,1000`).

## Limitaciones

- **No hay paralelismo**: es concurrencia cooperativa en un solo hilo. Un programa con hilos funciona, pero no va más rápido.
- **Las esperas se anidan en la pila de C**. Un worker que espera solo puede volver cuando han vuelto los que empezaron a
  esperar después de él. Si el que debe despertarlo está debajo en la pila, la espera llega al tope de 60 s y da error.
  - Ejemplo: la tarea de la página que lo hizo correr con `js_wk_asiste`.
  - Los patrones normales (el worker espera trabajo de la página o de otro worker) funcionan.
- **Para quitarlas**: cada worker en su propia pila con cambio de contexto (como las corrutinas del 183, que solo hay en
  x86_64), o un motor JS seguro con varios hilos del sistema.
- **Sin `BigInt64Array`** en el motor, así que no hay `Atomics` de 64 bits desde JS. En wasm sí los hay.
