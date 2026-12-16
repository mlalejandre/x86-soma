# Parche 839: WebAssembly con SIMD

Marca: `SOMA_839_WASM_SIMD`.

## El problema

Un módulo con SIMD (`v128`, prefijo 0xFD) daba `CompileError`. Emscripten y Rust lo activan con `-msimd128`, y muchas
bibliotecas lo traen siempre: códecs de imagen y audio, físicas, compresión, inferencia de ML. Esas páginas no tenían plan B,
o caían a un JavaScript mucho más lento.

## Lo que cambia

- **Las 236 órdenes de SIMD fijo** (`simd()`):
  - cargas: entera, extendidas, con réplica (`splat`), con cero y por carril;
  - guardados: entero y por carril;
  - `v128.const`, `i8x16.shuffle` y `swizzle`;
  - `splat`, `extract_lane` y `replace_lane` de los seis tipos de carril;
  - comparaciones enteras y flotantes;
  - lógica de bits y `bitselect`;
  - `any_true`, `all_true` y `bitmask`;
  - aritmética entera de 8 a 64 bits: con saturación, mínimos y máximos, media, desplazamientos, valor absoluto, `popcnt`;
  - estrechar, extender, `extmul`, `extadd_pairwise`, `q15mulr_sat`, `dot`;
  - flotantes f32x4 y f64x2: las cuatro operaciones, raíz, min y max con sus NaN y sus -0, `pmin`/`pmax` y los cuatro
    redondeos;
  - conversiones con saturación, `demote` y `promote`.
- **Cómo se guarda un v128**:
  - ocupa una posición de la pila de valores, con la mitad baja donde siempre (`st`) y la alta en un arreglo paralelo (`hi`);
  - así no cambian las cuentas de posiciones de bloques, locales y llamadas;
  - todo lo que mueve valores lleva también la mitad alta: locales, globales (`vh`), resultados de bloques y saltos
    (`MUEVE`), `select`, llamadas y los valores de una excepción;
  - un escalar deja la mitad alta a cero.
- **Los flotantes**:
  - van por `web_f64.c`, como los escalares; f32 se calcula en f64 y se redondea, lo que es exacto para `+ - * /` y raíz;
  - un NaN que sale de una operación es el canónico: wasm deja libre su carga útil.
- **Al compilar** se comprueba:
  - los inmediatos (`simd_imm`): carril dentro de rango, `shuffle` con carriles < 32;
  - SIMD relajado (0x100 y siguientes) sigue dando `CompileError`, como en un navegador sin él;
  - `v128.const` vale como valor inicial de una global.
- **Con JavaScript**: un `v128` no cruza a JavaScript. Llamar desde JS a una función con `v128` en su firma, o leer una global
  `v128`, da `TypeError`, como en los navegadores.

## Pruebas

- **`tests/gen_wasm_839.py`**:
  - hace un módulo con una función por orden (y por carril en las que lo llevan): 255 funciones;
  - cada función lee sus operandos de la memoria y deja el resultado en ella;
  - Node (V8) las ejecuta con 48 entradas cada una: al azar y valores límite de cada tipo de carril (NaN, infinitos, -0,
    subnormales, desbordes de 8/16/32 bits);
  - se guarda un resumen (FNV-1a) por orden en `tests/web_wasm_839_casos.h`;
  - incluye un segundo módulo con `v128` en locales, globales, bloques, `select`, llamadas y una excepción.
- **`tests/test_web_wasm_839.c`** (anfitrión, ASan/UBSan):
  - el mismo JS en SOMA, comparado orden por orden: las 255 iguales que V8;
  - más 300 módulos SIMD estropeados.
  - La prueba detecta un fallo de un solo bit: sumar 1 a `i16x8.add` da «1 de 257 distintos de V8».
- **`tests/test_wasm_839.py`**: prueba de fuente. Comprueba también que el generador cubre las 236 órdenes.
- **QEMU**: `navegador wasm` ejecuta también un módulo con `i32x4.mul`, `f32x4.sqrt`, `extract_lane` e `i8x16.bitmask`
  (`…|S:161,5`).
- **`tests/test_wasm_833.py`**: su comprobación «SIMD es CompileError» pasa a «SIMD relajado es CompileError».

## Lo que queda

- **SIMD relajado** (`relaxed-simd`): sigue dando `CompileError`.
- **Hilos**: memoria compartida y atómicas, después de los Web Workers.
- **Velocidad**: SIMD es interpretado, así que no es más rápido que el código escalar. Lo que se gana es que esos módulos
  cargan y funcionan.
