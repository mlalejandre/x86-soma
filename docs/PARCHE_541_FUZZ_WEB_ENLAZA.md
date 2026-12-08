# Parche 541 — El fuzzing del motor web vuelve a funcionar y entra en `make ci`

<!-- SOMA_541_FUZZ_WEB_ENLAZA -->

## El problema

`make fuzz-web` (el fuzzing del HTML, el CSS, la maquetación y el pintado del navegador, parche 200) no enlazaba:

```
web_layout.c:2156: undefined reference to `fb_target_on'
web_layout.c:2158: undefined reference to `fb_target_begin'
web_layout.c:2161: undefined reference to `fb_target_end'
```

El parche 526 (canvas 2D) dibuja el texto del canvas en un búfer propio con `fb_target_begin`/`fb_target_end`. Las pruebas de la
maquetación (`test_web_layout_181` y las demás) se arreglaron entonces con `tests/layhost/fbtarget.c`, pero la receta de
`fuzz-web` no. Como `fuzz-web` no forma parte de `make ci`, el motor web llevaba doce parches (526-538) sin fuzzing y la CI no lo
detectó.

## El cambio

- **`Makefile`, `fuzz-web`:** enlaza también `tests/layhost/fbtarget.c`.
- **`Makefile`, `test`:** dos líneas nuevas al final, `fuzz_web_541` y `fuzz_js_541`, que compilan y pasan 400 casos de cada
  fuzzer con la semilla 541. Siguen la regla de las pruebas de la maquetación: en Linux x86_64 un fallo para la batería; en
  otro equipo (el Mac de la CI) si no compila o no pasa, se omite con un aviso. `fuzz-js` enlaza con
  `--unresolved-symbols=ignore-all`, que el enlazador de macOS no acepta.
- Las dos líneas llaman a `make` y no a `$(MAKE)`: `tools/pruebas_rapidas.py` lee la receta con `make -n test MAKE=true`, y con
  `$(MAKE)` la pasada se habría convertido en `true` y `make test-rapido` la daría por buena sin ejecutarla.

Con esto `make ci` tarda unos 2 minutos más en Linux.

## Comprobado

| Prueba | Resultado |
|---|---|
| `make fuzz-web FUZZ_ITERS=20000 FUZZ_SEED=20261206` | 20 000 casos sin fallos de memoria ni cuelgues |
| `make fuzz-js FUZZ_ITERS=400 FUZZ_SEED=541` | 400 programas sin fallos |
| `python3 tools/pruebas_rapidas.py --filtro _541` | 2 grupos, 0 fallos (los ejecuta de verdad) |
| `make test STRICT=1` y `tools/audit.py --strict` | correctos |

Aplicar sobre una copia limpia del 540, `--comprobar` y `--revertir` deja los archivos idénticos.

## Archivos

| Archivo | Cambio |
|---|---|
| `Makefile` | la receta de `fuzz-web` y dos líneas en `test` |
| `CHANGELOG.md`, `docs/INDICE.md` | el apartado y el índice |
