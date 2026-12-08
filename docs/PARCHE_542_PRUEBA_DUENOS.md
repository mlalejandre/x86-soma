# Parche 542 — Las pruebas de memoria ya no culpan a quien no es

<!-- SOMA_542_PRUEBA_DUENOS -->

## Lo que parecía una fuga

En la auditoría de diciembre, `escritorio prueba todas` marcó «Imágenes: memoria al cerrar +3981280 B <- NO VUELVE». Al buscarla
con gdb (recorriendo el montón antes y después) no había ninguna fuga en el visor:

- en un sistema recién arrancado, dos rondas seguidas de la prueba dejan Imágenes en −4160 B y +0 B;
- repitiendo exactamente la sesión en la que apareció, tampoco sale;
- el bloque de 3.985.368 bytes que sí queda vivo es del **navegador** (dueño 19 = 16 + `APP_WEB_BROWSER`).

En la prueba el navegador va justo antes de Archivos e Imágenes. Su trabajo en segundo plano termina después de cerrar su ventana
y reserva entonces ese búfer. Las tres pruebas de ventanas (`escritorio prueba [n]`, `escritorio prueba todas` y la matriz
`escritorio prueba horizonte`) comparan el montón **entero** antes y después de cada aplicación, así que se lo apuntaban a la
que se estuviera probando en ese momento.

Con `soak-check` pasaba lo mismo al revés: ese búfer va y viene entre rondas (22.195 ↔ 26.601 KiB) y la prueba, que compara
la primera y la última ronda de la segunda mitad, daba «hay una fuga» si la última caía en el lado alto.

## El cambio

| Dónde | Qué |
|---|---|
| `src/ui/gui_prueba.c` | `her_duenos_antes()` y `her_duenos_ajeno(app)`: con `kheap_owner_usage` (cada bloque lleva su dueño desde el parche 089) se calcula cuánto han cambiado la memoria de las **otras** aplicaciones y de las descargas del navegador durante la medida, y se resta. Lo del sistema y del escritorio se sigue contando, porque una aplicación puede reservar a su nombre. |
| `src/ui/gui_prueba.c`, `src/ui/gui_horizonte.c` | las tres pruebas restan esa cantidad. Si pasa de 64 KiB, la línea lo dice: «(otras aplicaciones −4406 KiB, no cuenta)». El resto del texto no cambia (`hz_recorrido.py` busca «NO VUELVE»). |
| `tools/soak_check.py` | la fuga se mide con el mínimo de dos rondas seguidas al principio y al final de la segunda mitad: lo que va y viene no cuenta y una fuga, que crece en todas las rondas, sigue viéndose. Y si en la segunda mitad la prueba de ventanas de una ronda marca una aplicación («NO VUELVE» o «NO SE ABRIO»), `soak-check` falla y dice cuál. Mínimo, 6 rondas. |
| `tests/test_soak_393.py` | cuatro casos nuevos: la caché que va y viene (bien), una fuga mezclada con ella (fallo), una marca en la segunda mitad (fallo) y en la primera (bien). |

Nada de esto cambia el sistema fuera de las órdenes de prueba.

## Lo que sí queda pendiente

El navegador conserva unos 4,4 MiB después de cerrar su ventana (y el Procesador de textos, Contactos, Ajustes y Noticias, otros
cachés). No es una fuga: la segunda apertura no crece. Liberarlos al cerrar es el parche 560 del plan.

## Comprobado

- `python3 tests/test_soak_393.py`: 14 comprobaciones.
- `make WERROR=1` (x86_64) y `make ARCH=aarch64 WERROR=1` sin avisos.
- `make soak-check` (12 rondas) y `escritorio prueba todas`: ver la tabla del final.
- Aplicar sobre una copia limpia del 541, `--comprobar` y `--revertir` deja los archivos idénticos.

| Prueba | Antes (541) | Después |
|---|---|---|
| `soak-check --rondas 8` (con el código nuevo de las ventanas y el criterio viejo) | FALLO «hay una fuga»: +1469 KiB/ronda, era el búfer de 4,4 MiB del navegador cayendo en la última ronda | — |
| `soak-check` (12 rondas) | — | OK: 22.195 → 22.195 KiB, el búfer aparece en las rondas 0, 4 y 9 y no cuenta; las 12 pruebas de ventanas, limpias |
| `escritorio prueba todas` | Imágenes +3.981.280 B «NO VUELVE» (en una de cuatro sesiones) | correcto en las sesiones repetidas |
| `escritorio prueba horizonte` | — | RESULTADO: correcto |
| `escritorio prueba 2` dentro de la prueba larga | — | Imágenes +0 B «(otras aplicaciones −4406 KiB, no cuenta)» cuando el navegador suelta su búfer a la vez |
