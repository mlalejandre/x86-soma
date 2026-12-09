# Parche 659 — Barras de progreso y Ctrl+C en las órdenes largas

<!-- SOMA_659_PROGRESO -->

`comprimir` y `extraer` van ahora en segundo plano y la línea de estado (649) enseña cuánto llevan:

```
soma ~>  en marcha: comprimir g9.zip grande.bin -n 9   [#####---------------]  27 %  15,5 MB de 57,2 MB  quedan 8 s   (Ctrl+C para parar)
```

- **Ctrl+C las para** de verdad (`^C (parando...)` → `comprimir: Cancelado`); antes, una orden en segundo plano no se podía
  cortar.
- Cualquier orden puede dar su progreso con `shell_progreso_pon(&hecho, &total, &cancelar)` / `shell_progreso_quita()`
  (`shell.c`); la Terminal lo pinta con `tc_barra` (`terminal_core.c`, en `tests/test_terminal_649.c`). Lo que queda se calcula
  a partir de los 2 s.
- De paso, los errores de las órdenes en segundo plano también salen en rojo con «escribe ? y te explico qué ha pasado»
  (como las de primer plano desde el 655).
