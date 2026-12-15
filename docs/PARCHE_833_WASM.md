# Parche 833: WebAssembly en el navegador

Marca: `SOMA_833_WASM`.

## Lo que cambia

Hasta ahora `WebAssembly` no existía en las páginas, a propósito: las webs que lo comprueban caían a su versión en JavaScript, y
las que lo necesitan no funcionaban. Ahora el motor de JavaScript tiene WebAssembly de verdad: el formato binario 1.0 y lo que
generan hoy por defecto clang/LLVM, Emscripten y Rust.

**Lo que admite:**

- todas las instrucciones del MVP;
- varios valores de vuelta (*multi-value*);
- extensión de signo;
- conversión saturada (`0xFC 0-7`);
- memoria en bloque: `memory.copy`, `memory.fill`, `memory.init`, `data.drop`;
- tablas (`table.get/set/init/copy/fill/size`, `elem.drop`);
- globales mutables importadas y exportadas;
- los `i64` desde y hacia JavaScript como BigInt.

**La API de JavaScript:**

- `WebAssembly.validate`, `compile`, `instantiate`, `compileStreaming` e `instantiateStreaming`, con promesas;
- `Module`, con `Module.imports` y `Module.exports`;
- `Instance`;
- `Memory`, con `buffer` y `grow`: el buffer viejo queda separado, como en Chrome;
- `Table` y `Global`;
- y los errores `CompileError`, `LinkError` y `RuntimeError`.

**Lo que no hay:**

- SIMD (`v128`), hilos (memoria compartida y atómicas) ni excepciones de wasm. Un módulo que los use da `CompileError`, y la
  página puede caer a su alternativa, como en un navegador sin ellos;
- `table.grow` desde dentro del módulo (`Table.grow` desde JavaScript sí funciona);
- `externref` desde JavaScript.

La memoria lineal llega como mucho a 1024 páginas (64 MiB), y a lo que permita el tope de memoria del script.

`soma.wasm=off` (como `soma.jsbin=off`) lo quita y deja `WebAssembly` sin definir, como antes.

## Cómo

- **`src/apps/web_js_wasm.c`.** Decodifica el módulo y prepara, para cada función, un mapa de bloques: dónde acaba cada
  `block/loop/if` y dónde está su `else`. Una instrucción desconocida se rechaza aquí, al compilar.
- **El intérprete.** Usa una pila de valores de 64 bits y una pila de etiquetas, las dos crecientes y de cada instancia.
- **Flotantes.** Van por `web_f64.c`, porque el motor no usa la FPU (`-mgeneral-regs-only`). `f32` se calcula en `f64` y se
  redondea una sola vez, lo que da el mismo resultado que en `f32` para `+ - * / sqrt`. `nearest` redondea al par; `min` y
  `max` respetan NaN y -0.
- **Seguridad: todo se comprueba al ejecutar.** La pila, las etiquetas, los locales, las globales, los índices de función y de
  tabla, la firma de `call_indirect` y cada acceso a memoria. Un módulo mal hecho acaba en `RuntimeError`, nunca fuera de sus
  datos. Importa también fuera del proceso aislado: en aarch64 el motor corre en el núcleo.
- **Bucles y recursión.** Cada salto hacia atrás y cada llamada cuentan como un paso del script (`JS_STEP`): un bucle sin fin se
  corta igual que en JavaScript, y la página sigue respondiendo. La recursión tiene tope (400 llamadas) y vigila la pila de C
  (`js_check_stack`).
- **Memoria.** La memoria lineal es un `ArrayBuffer` del motor de bloque «atómico» (`js_bin_buffer_atomic`): el recolector no
  recorre sus 64 MiB buscando punteros.
- **Lado JavaScript.** Las clases de la API viven en el prelude, encima de un objeto nativo `__wasm`.
- Se llama `web_js_wasm.c` para entrar en todas las listas `web_js_*.c`: `websvc`, `jsrun` y las pruebas del anfitrión.

## Pruebas

- `tests/test_web_wasm_833.c` (en `make test`, ASan/UBSan):
  - 40 casos con un módulo hecho con clang: recursión, `f64`, `i64` con BigInt, memoria, `call_indirect`, `memory.grow`, `f32`,
    `memory.copy`, importaciones, globales, conversión saturada, trampas, `LinkError`, `CompileError`, promesas,
    `Memory/Table/Global` y `soma.wasm=off`;
  - un diferencial de 528 llamadas a funciones numéricas (división y resto de 64 bits, desplazamientos, conversiones, redondeos,
    `min`/`max` con NaN y -0, comparaciones, `f32`), con resultados **idénticos a los de V8** (Node 22);
  - 600 módulos estropeados a propósito: todos acaban en un resultado o una excepción, sin un solo fallo de memoria.
- `tests/test_wasm_833.py` (18 comprobaciones de fuente).
- `navegador wasm` en QEMU: una página carga un módulo con `WebAssembly.instantiate` y pone `fib(22)`, la hipotenusa y las
  páginas de memoria en el título: «BIEN: W833:17711,13,2».

## Las fuentes dentro de la imagen

La región antigua del disco que lleva el código fuente (SRCFS, 4 MiB, fija) ya no daba para todo: con el navegador de los
parches 818 a 833 le faltaban unos 55 KiB comprimidos. Por eso `apps/browser.c` y `apps/web_js_wasm.c` pasan a
`SRCFS_LOW_PRIORITY` (`ejecutar.py`), como el Deconstructor en el 779: en esa región ceden antes que el resto del código. El
módulo de arranque (607), que es el que se usa al arrancar, los lleva siempre. `test_srcfs_pack`: 38 comprobaciones bien.
