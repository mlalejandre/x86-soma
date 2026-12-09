# Parche 666 — Recetas: lo que acabas de hacer, guardado como una orden

<!-- SOMA_666_RECETAS -->

```
cd Documentos
listar a*
alias rapido -u 2          -> rapido hace, una detrás de otra: cd Documentos ; listar a*
rapido                     -> las dos, paso a paso (cada paso se ve: "> cd Documentos", "> listar a*")
```

- `alias <nombre> -u N` guarda las **N últimas órdenes** del historial (sin contar los `alias`) como una orden nueva. Se
  guarda para siempre, como cualquier alias (657), y sale en verde al escribirla.
- Un alias con `;` (`alias limpia = papelera vacia ; df`) también funciona paso a paso: cada orden va como si se escribiera
  (con la carpeta actual al día: un `cd` vale para las siguientes).
- La ayuda lo sabe: «? cómo guardo las últimas órdenes como un atajo» → `alias limpieza -u 3`.

De paso: `listar a*` en una carpeta listaba todo Mi unidad; ahora lista la carpeta actual.

`tc_hist_ultimas`, `tc_receta_paso` (`terminal_core.c`, en `tests/test_terminal_657.c`); `alias -u` en `shell_listar.c`; los
pasos, en `dispatch_command_usuario` (`shell.c`).
