# Parche 840: Web Workers y clonado estructurado

Marca: `SOMA_840_WEB_WORKERS`.

## El problema

`new Worker(...)` lanzaba «Worker no está soportado en este navegador». Las páginas que pasan trabajo a un worker dejaban de
funcionar: editores, visores de PDF, compresores, juegos, Emscripten con `-sPROXY_TO_WORKER`. Además, `structuredClone` era
`JSON.parse(JSON.stringify(...))`, que pierde `Map`, `Set`, `Date`, ciclos, `undefined` y `BigInt`. `MessageChannel` ni
siquiera copiaba.

## Lo que cambia

- **Un worker es otro motor JS** (`src/apps/web_js_worker.c`), con su propio arena:
  - se crea con un documento vacío, pero `window` y `document` no existen;
  - `self` es el objeto global, y están `postMessage`, `onmessage`, `close`, `importScripts`, `name` y
    `WorkerGlobalScope`/`DedicatedWorkerGlobalScope`;
  - de la página solo ve la red: `fetch` e `importScripts` van por el anfitrión de la página. No tiene `localStorage` ni
    cookies.
- **Lo bombea la página**:
  - `wjs_pump`, al acabar su tarea y fuera de ella, entrega los mensajes en las dos direcciones y mueve los temporizadores y
    promesas de cada worker;
  - un worker puede tener sus propios workers.
  - Todo va en el mismo hilo: un worker que calcula mucho rato no congela la ventana (el intérprete cede con `web_yield`), pero
    sí retrasa el JS de la página hasta que acaba su tarea.
  - Una tarea de un worker puede durar hasta 60 s (la de una página, 12 s).
- **De dónde sale el código**:
  - de una URL (relativa a la página);
  - de un Blob (`URL.createObjectURL`), que es como lo hacen casi todas las bibliotecas;
  - de un `data:`.
  - Si no se puede cargar, hay evento `error` en el `Worker`.
- **Errores**: un error sin atrapar en el worker sale en la consola con `[worker]` y llega a la página como `ErrorEvent`
  (`onerror`).
- **Final de un worker**: `terminate()` lo para enseguida. Con `close()` acaba la tarea en curso (lo mandado en ella llega,
  como en Chromium y Firefox) y no atiende más mensajes.
- **Límites**:
  - 8 workers vivos por página; el noveno da `RangeError`;
  - 64 MiB en cola hacia un lado.
- **El clonado estructurado** (en el prelude), en `postMessage` de los dos lados, en `structuredClone` y en `MessageChannel`:
  - ciclos y referencias repetidas;
  - `Map`, `Set`, `Date`, `RegExp`, `BigInt`, `-0`, `NaN` y `undefined`;
  - arrays con huecos, números y textos envueltos;
  - `ArrayBuffer` y vistas: las que comparten buffer lo siguen compartiendo al otro lado;
  - `Blob`/`File`, `ImageData`, errores con su tipo, y módulos de WebAssembly (se rehacen desde sus bytes).
  - Funciones, `Symbol`, nodos del DOM, promesas y `WeakMap` dan `DataCloneError`.
  - Lo que va en la lista de transferencia queda separado en el origen (`byteLength` 0), como en un navegador.
  - Los bytes cruzan de un arena a otro copiados fuera de los dos (kmalloc).
- **Arreglo de paso (833)**: `new WebAssembly.Module(arrayBuffer)`, `WebAssembly.validate(arrayBuffer)` y
  `instantiate(arrayBuffer)` daban `TypeError`; solo iban con arrays tipados. En el ámbito del prelude, `ArrayBuffer` a secas es
  el disfraz de antes del 186. Ahora se usa `g.ArrayBuffer`.

## Pruebas

- **`tests/test_web_worker_840.c`** (anfitrión, ASan/UBSan): 18 casos.
  - El ámbito del worker, el eco con clonado y el clonado completo (ciclos, `Map`, `Set`, `Date`, `RegExp`, `BigInt`, -0,
    NaN, huecos).
  - Vistas que comparten buffer y la transferencia.
  - `importScripts`, errores como evento, Blob y `data:`, un worker dentro de otro, temporizadores y promesas en el worker.
  - `close` y `terminate`; varios mensajes en orden con `addEventListener`; un cálculo largo.
  - `DataCloneError` y el límite de 8 workers.
  - `structuredClone` con `transfer` y `MessageChannel`; un módulo de WebAssembly mandado a un worker.
  - `Module(arrayBuffer)`; `Worker` sin `new` y una URL que no existe.
- **`tests/test_worker_840.py`**: prueba de fuente.
- **QEMU**: `navegador worker` crea un worker desde un Blob y le transfiere un buffer. El worker suma, crea un nieto desde
  `data:` y contesta (`BIEN: W840:55,110,v,undefined,0`).

## Lo que queda

- **Paralelismo real**: los workers van en el mismo hilo que la página. Necesita que el motor JS sea seguro con varios hilos.
- **Workers de módulo** (`type: 'module'`): se intentan como clásicos. Un `import` da error.
- **Sin estos tipos de worker**: `SharedWorker`, `ServiceWorker` y `MessagePort` transferibles.
- **Siguiente**: `SharedArrayBuffer`, `Atomics` y memoria compartida de wasm (hilos).
