# Parche 649 — Ctrl+C para parar y ver qué está haciendo SOMA

<!-- SOMA_649_TERMINAL_VIVA -->

Cuando se le pide algo a SOMA desde la Terminal («escribe un haiku sobre el invierno»), la respuesta puede tardar. Antes, la
línea se quedaba quieta y no había manera de pararla desde el teclado: Ctrl+C solo copiaba (y sin selección no hacía nada).

## Lo que cambia

- **Línea de estado en vivo.** Mientras SOMA trabaja en una misión pedida desde la Terminal, la línea vacía dice qué hace y
  cuánto lleva, y se actualiza cada segundo, en su sitio (sin llenar la pantalla):

  ```
  soma ~>  SOMA: pensando · 12 s   (Ctrl+C para parar)
  soma ~>  SOMA: ejecutando listar ~/Documentos a* · 3 s   (Ctrl+C para parar)
  ```

  Las fases salen de `gui_fase` / `gui_fase_orden` (las mismas que pinta la barra de fases del orbe): pensando, buscando,
  ejecutando + la orden, escribiendo, preparando el documento, programando, calculando, terminando. Las órdenes lentas que van
  en segundo plano (`tls`, `documento`, `imprimir usar`, `cam`...) dicen `en marcha: <orden> · N s`.
- **Ctrl+C**, como en cualquier terminal:
  - con texto seleccionado, copia (como antes);
  - con una misión de SOMA en marcha, la para (`^C` y «Misión detenida.»);
  - con `python` en vivo, lo corta (como Esc);
  - con una orden lenta, avisa de que no se puede cortar a medias y que su resultado saldrá ahí;
  - si no hay nada en marcha, deja la línea escrita con `^C` al final y abre una línea nueva (el texto queda en pantalla, no se
    ejecuta).
- **Cuánto ha tardado.** Al terminar una misión de 3 s o más se escribe `(N s)` atenuado bajo la respuesta.

## Dónde

- `terminal_core.c`: `tc_estado()` compone la línea (puro, con `tests/test_terminal_649.c`).
- `term_ui.c`: `term_set_estado()` y su dibujo (amarillo, en la línea vacía, antes que la sugerencia del 648); Ctrl+C sin
  selección ya no se consume ahí.
- `gui.c`: Ctrl+C en la Terminal y el refresco de la línea cada segundo; `gui_prompter.c` guarda la fase y la orden en curso;
  `gui_agente.c` mide la duración.

Probado en QEMU con el puente del modelo: el estado cuenta segundos, Ctrl+C para la misión y la Terminal sigue lista; Ctrl+C
con texto a medias lo descarta.
