# Parche 650 — La CI de macOS, en verde y vigilada desde Linux

<!-- SOMA_650_CI_MAC -->

La CI de GitHub ejecuta `make ci` en Ubuntu y en un Mac con Apple Silicon (`macos-26`, Apple clang, AArch64). En el Mac
fallaba con pruebas que en Linux pasan sin aviso, y cada fallo tapaba el siguiente (`make test` se para en el primero).

## Qué fallaba

Para verlo todo de una vez sin un Mac, cada prueba de `make ci` se compiló además contra las cabeceras de macOS para Apple
Silicon (zig cc, `aarch64-macos`) y, aparte, se ejecutó compilada para AArch64 con qemu-aarch64 (con `char` con signo y sin
`__builtin_setjmp`, como en el Mac). De lo que no compila en el Mac, casi todo ya se omite diciéndolo (ensamblador x86,
secciones ELF: `SE OMITE`). Lo que hacía fallar la CI:

| Qué | Dónde | Por qué |
|---|---|---|
| `sprintf` | `test_sesion_394`, `test_noticias_433`, `test_llm_vivo_364`, `test_pres_632` | El SDK de macOS la marca obsoleta; con ASan no hay `_FORTIFY_SOURCE`, el aviso sale y `-Werror` lo hace error. |
| `__builtin_setjmp` / `__builtin_longjmp` | `src/apps/mate.c`: `test_mate_373`, `test_mate_hoja_373`, `test_matematico_373`, `test_mate_tiempo_374`, `test_graf_agente_376`, `test_problema_464`, `test_problema_465`, `test_unidades_466` | Clang no los tiene en AArch64 («not supported for the current target»). |
| `"texto" + 2` | `test_codeedit_599` (`make pruebas-lang`, fuera de `make ci`) | Clang avisa (`-Wstring-plus-int`). |

## Arreglos

- `snprintf` en todas las pruebas (también en las que hoy no fallan: `m68k_cli_372`, `z80_cli_372`, `test_md_372`,
  `test_arc_gui_460`, `test_codeedit_599`, `test_coder_grande_599`).
- `src/core/salto.h`: `soma_salto_t`, `SALTO_PON(b)` y `SALTO_VE(b)`. En AArch64 con libc (las pruebas en el Mac) son
  `setjmp`/`longjmp` de `<setjmp.h>`; en el resto, y siempre en el núcleo (sin libc), los builtins de siempre: el sistema
  compilado no cambia. `mate.c` lo usa (y `rc` de `mate_muestrea` pasa a `volatile`, como pide `setjmp`).
  `tests/test_salto_650.c` comprueba que salta igual en los dos casos.

## Dos fallos de memoria de verdad (en x86 pasaban de casualidad)

Al ejecutar las pruebas en AArch64 salieron dos fallos que no son del Mac sino del código, y que en x86 no se veían porque la
memoria de al lado estaba a cero:

- `hoja_ia_separa` (`src/apps/hoja_ia.c`, la IA de la Hoja de cálculo): al limpiar la tabla, el `'\n'` que añade tras la última
  línea pisaba el 0 final y el bucle seguía leyendo lo que hubiera detrás (en la prueba, restos del caso anterior: la tabla
  salía con una fila de más). Ahora mira si es la última línea antes de copiar. `test_hoja_ia_360` llena el búfer de basura
  antes de cada caso: con el código viejo, ASan lo da por desbordamiento también en x86.
- `doc_gui.c`: «Nota 1: escribe aquí» y la barra de estado de las notas usaban `num()`, que **añade** a la cadena, sobre un
  búfer sin inicializar: podía salir «Nota X<basura>1». Ahora el búfer empieza vacío.

## Para que no vuelva a pasar

- **`tools/audit.py --strict`** (lo ejecuta `make ci`, primero en Linux) busca:
  `sprintf`/`vsprintf`/`gets`/`tmpnam`/`tempnam`/`mktemp`/`vfork` en las pruebas, `"texto" + n` en las pruebas y
  `__builtin_setjmp`/`__builtin_longjmp` nuevos en `src/` (los que ya estaban, del navegador y la GUI, se omiten en el Mac).
- **Red de seguridad en el Mac**: el `Makefile`, en macOS, exporta `CCC_OVERRIDE_OPTIONS="# +-Wno-deprecated-declarations"`.
  Clang lo lee en cada compilación (también en las que lanzan los scripts de prueba): una función que Apple marque obsoleta
  mañana no rompe la CI.
- **`make comprueba-mac`**: `make test` con un compilador «espía» (`tools/ci_mac/mac/cc`) que, además de compilar de verdad,
  compila cada `.c` contra las cabeceras de macOS. Al final, `tools/ci_mac/resumen.py` separa lo que el Mac omite
  diciéndolo de lo que haría fallar la CI. Necesita `pip install ziglang`.
- **`make comprueba-arm`**: `make test` compilado para AArch64 (`tools/ci_mac/arm/cc`), con un `uname` y un
  `sitecustomize.py` que dicen «Darwin arm64» y sin torch (como la CI del Mac). Cada programa se ejecuta con
  `qemu-aarch64`. Necesita `qemu-user` y `gcc-aarch64-linux-gnu`. Sin ASan (no funciona bajo qemu-user).

Ninguna de las dos va en `make ci` (tardan casi una hora); son para cuando la CI del Mac falle o antes de un cambio grande en
las pruebas.

## Visto de paso (no es de la CI)

Compilado con gcc para AArch64 y ejecutado con qemu-aarch64, `test_jsrun_274` falla en el caso de los generadores de
JavaScript (`yield fuera de un generador`). En el Mac esa prueba se omite (necesita `__builtin_setjmp`). Puede ser un fallo del
motor de JavaScript en AArch64 o de la emulación; queda apuntado para mirarlo en SOMA para ARM.
