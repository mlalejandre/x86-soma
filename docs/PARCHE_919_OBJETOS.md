# Parche 919 — Las pruebas rápidas ya no recompilan los emuladores en cada prueba

<!-- SOMA_919_OBJETOS -->

Tercero de la parte B de la lista de mejoras: «acelerar las comprobaciones; casi todo es recompilar los mismos emuladores con ASan
para cada prueba».

## El problema

52 pruebas (las de cada consola, las del Deconstructor, Consolas) compilan en una sola orden las ~55 fuentes de los emuladores con
ASan y UBSan, y 48 de ellas con las mismas banderas. La cache de `make test-rapido` (`tools/cc_cache.py`, 374) guardaba el
**ejecutable entero**: si se tocaba un núcleo (o una cabecera común), las 52 se recompilaban enteras, cada una por su cuenta.

## Qué cambia

`tools/cc_cache.py`, cuando una orden compila varias fuentes `.c`:

- compila **cada fuente a su objeto** (`build/tests/.cc_cache/obj`) y luego enlaza;
- la clave del objeto es el compilador, las banderas **sin los `-I`** y las cabeceras que de verdad usa esa fuente (rutas y
  contenido, con `-MM`; su lista también se guarda): el mismo objeto sirve a pruebas con otros `-I` si al final leen las mismas
  cabeceras, y cambiar una cabecera solo recompila las fuentes que la incluyen;
- los errores salen igual y la orden falla igual; si algo cambia mientras se compila, ese objeto se usa pero no se guarda;
- la cache se poda sola: pasados 4000 objetos, fuera la mitad que lleva más sin usarse;
- `SOMA_SIN_OBJETOS=1` vuelve a compilar como antes. La cache del ejecutable entero sigue delante: si nada cambió, se copia.

## Medido (2 núcleos)

- Seis pruebas de consolas, con un núcleo tocado (`gb.c`): **144 s → 3 s** de compilar. Con la cache de objetos vacía, 30 s (los
  objetos ya se comparten entre ellas).
- `make test-rapido` entero con un núcleo tocado: 1196 s, 521 grupos, 0 fallos. Ahora casi todo es lo que tardan las pruebas en
  ejecutarse (las del Deconstructor juegan minutos), no en compilar.

## Lo que no ha hecho falta

`tools/mac_check.py` (dentro de `github_check`) compila las pruebas con `zig cc` para el Mac, y zig ya guarda su propia cache por
objeto (`~/.cache/zig`): una orden ya vista tarda medio segundo. Lo que tarda `mac_check` en una sesión nueva es llenar esa cache
la primera vez.

## Pruebas

`tests/test_cc_objetos_919.py` (en `make test`): un programa de dos fuentes da lo que debe y deja dos objetos; otros `-I` con las
mismas cabeceras no compilan nada nuevo; tocar una fuente recompila solo esa; tocar la cabecera, las dos que la incluyen; un error
sigue saliendo; `SOMA_SIN_OBJETOS=1` compila como antes; la poda deja los usados más tarde.
