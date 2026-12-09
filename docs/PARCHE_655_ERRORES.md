# Parche 655 — Los errores, en rojo y explicados: escribe `?`

<!-- SOMA_655_ERRORES -->

- **Todos los errores con el mismo aspecto**: si la primera línea de lo que contesta una orden dice que algo ha ido mal
  («Error...», «Uso:», «cat: no encontrado», «no se pudo», «no existe»...), sale en **rojo** y debajo, atenuado:
  `(escribe ? y te explico qué ha pasado)`. No hace falta cambiar cada orden: lo reconoce `ay_es_error`.
- **`?`** (o «por qué», «¿qué ha pasado?», «explica el error») tras un error:
  1. Sin modelo, si es un **nombre de archivo mal escrito**, lo corrige con los de la carpeta actual
     (`cat receta_paela.txt` → `cat receta_paella.txt`).
  2. Si no, se lo pregunta al **modelo** con la orden, lo que contestó, el uso real de la orden y los nombres que hay en la
     carpeta: explica en lenguaje llano qué ha pasado y propone la orden corregida (solo si existe).
  3. Sin modelo, enseña el uso de la orden.
- La orden propuesta queda atenuada en la línea: **Intro la ejecuta**, Tab la escribe para cambiarla.

`ay_es_error`/`ay_pide_explicacion` (`ayuda_core.c`) y `tc_corrige_args` (`terminal_core.c`) son puras
(`tests/test_ayuda_655.c`); `ayuda --error` (`ayuda.c`) explica; `gui.c` pinta el error y apunta el último.
