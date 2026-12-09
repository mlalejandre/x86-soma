# Parche 682 — Arreglo: `make pruebas-lcm` no enlazaba (subida a GitHub)

<!-- SOMA_682_CI -->

El parche 678 hizo que el LCM (`lcm_soma.inc`) pusiera a 0 `shell_confirma_on` (de `shell.c`) mientras ejecutaba algo que el
usuario ya había confirmado, para que la Terminal no volviera a preguntarlo (671). En el kernel enlazaba, pero
`make pruebas-lcm` compila el LCM **sin** `shell.c`:

```
Undefined symbols for architecture arm64:
  "_shell_confirma_on", referenced from: _lcm_atiende in test_lcm_257-...o
```

y `subir_github.py` se paraba («fallan las pruebas rápidas: no se sube nada»).

Ahora la dependencia va al revés: el LCM marca su propia variable (`lcm_confirmado`, en `lcm_soma.inc`) y `shell.c`, que siempre
va con el LCM en el kernel, la mira en `dispatch_agent_command`. Mismo comportamiento; `make pruebas-lcm` vuelve a enlazar
(comprobado en Linux, con el mismo error reproducido antes del arreglo).
