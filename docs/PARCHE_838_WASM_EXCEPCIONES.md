# Parche 838: WebAssembly con excepciones

Marca: `SOMA_838_WASM_EXCEPCIONES`.

## El problema

El 833 trajo WebAssembly al navegador, pero sin excepciones: un módulo con una sección de etiquetas o con `try` daba
`CompileError` y la página tenía que caer a su versión en JavaScript, si la tenía. Es lo que generan C++ con
`-fwasm-exceptions`, Emscripten con excepciones nativas y Rust con `panic=unwind`, así que muchos módulos reales no cargaban.

## Lo que cambia

- **El formato** (`decode`):
  - la sección 13 (etiquetas), que va entre memory y global en el orden de secciones;
  - las etiquetas importadas y exportadas (tipo 4);
  - `exnref` (0x69) como tipo de valor y de bloque.
- **Las órdenes**:
  - de la propuesta antigua, la que emiten hoy clang y Emscripten: `try`, `catch`, `catch_all`, `delegate`, `throw` y
    `rethrow`;
  - de la nueva: `try_table` (con `catch`, `catch_ref`, `catch_all` y `catch_all_ref`) y `throw_ref`.
- **El mapa de bloques** (`build_ctl`) guarda las cláusulas de cada `try`.
  - Los `catch` de un mismo `try` no son contiguos: un `try` dentro de un `catch` mete los suyos en medio. Por eso van
    encadenados (`sig`).
  - `delegate` queda anotado en el bloque.
- **Cómo se atrapa**:
  - El bucle del intérprete sale de `wcall` a `wrun`. Una función que tiene `try` corre bajo su propio `jtry`.
  - Si salta una excepción, `atrapa()` recorre las etiquetas de esa función de dentro afuera:
    - un `try` cuya cláusula casa (la misma etiqueta, por identidad) pasa a «catch»: la pila de valores vuelve a la altura del
      bloque y recibe los valores de la excepción;
    - `delegate l` sigue la búsqueda en el bloque `l` de fuera;
    - una cláusula de `try_table` salta a su etiqueta como un `br`: a un `loop`, a un bloque o al de la función (que es volver).
  - Si nada casa, la excepción sigue hacia quien llamó.
  - Al atrapar, la profundidad de llamadas vuelve a la de la función: las llamadas de dentro no acabaron.
- **Lo que no se atrapa**:
  - Las trampas (`RuntimeError`) no se atrapan, ni con `catch_all`: en wasm no son excepciones.
  - Las excepciones de JavaScript que cruzan una importación sí se atrapan, con `catch_all`.
- **En JavaScript**:
  - `WebAssembly.Tag` (`type()` incluido) y `WebAssembly.Exception` (`getArg`, `is`);
  - las excepciones que lanza wasm son `WebAssembly.Exception`, así que `instanceof` funciona;
  - una `WebAssembly.Exception` creada en JS y lanzada desde una importación la atrapa el `catch` de su etiqueta;
  - una etiqueta importada que no es la misma (otro tipo, o no es un `Tag`) da `LinkError`.
- **Arreglo de paso**: si un script se paró con wasm a medias, su pila de valores y de etiquetas quedaba ocupada. La siguiente
  llamada desde fuera (`run_export` sin nada en marcha) la vacía.

## Pruebas

- **`tests/gen_wasm_838.py`**:
  - ensambla dos módulos: A con try/catch/delegate/rethrow y la API de JS, y B con try_table/throw_ref;
  - los ejecuta en Node 22 (V8) y escribe `tests/web_wasm_838_casos.h` con lo que dio V8.
  - Se regenera con `python3 tests/gen_wasm_838.py`.
- **`tests/test_web_wasm_838.c`** (anfitrión, ASan/UBSan):
  - los 40 casos, iguales que V8: entre funciones, a 50 llamadas de profundidad, el `catch` de dos `try` intercalados, la
    excepción de JS, trampas, etiquetas importadas, `LinkError` y `CompileError`;
  - lo mismo 300 veces en la misma instancia;
  - 400 módulos estropeados.
- **`tests/test_wasm_838.py`**: prueba de fuente. Comprueba también que el `.h` está al día con el generador.
- **QEMU**: `navegador wasm` carga, además del módulo del 833, A y B en una página y comprueba 11 resultados
  (`BIEN: W833:17711,13,2|105,1003,2004,3006,55,508,4,103,18,12,5`).

## Lo que queda

- **SIMD** (v128) sigue dando `CompileError`.
- **Hilos**: tampoco hay memoria compartida ni atómicas.
- **`JSTag`**: no está. Las excepciones de JS solo se ven con `catch_all`, no con `catch` de una etiqueta.
- **Pila de las excepciones**: `WebAssembly.Exception` guarda `stack` solo si se pide con `traceStack`.
