# Parche 651 — El historial de la Terminal: sugerencias, Ctrl+R y entre reinicios

<!-- SOMA_651_HISTORIAL -->

## Lo que cambia

- **Sugerencia del historial mientras se escribe** (como fish): al escribir `li`, aparece atenuada la orden más reciente que
  empieza igual (`li`*`star Documentos`*). **Tab** o la **flecha derecha** la escriben; si se sigue escribiendo, cambia o
  desaparece. Solo con el cursor al final de la línea.
- **Ctrl+R busca hacia atrás** en el historial: el indicador pasa a `(historial) busca:`, lo que se escribe filtra (sin
  distinguir mayúsculas) y a la derecha sale la coincidencia (`» cd Documentos`). Ctrl+R otra vez: una más antigua.
  **Intro** (o Tab, o una flecha) la deja escrita en la línea, sin ejecutarla; **Esc** o Ctrl+C vuelven a lo que había.
- **El historial se guarda** en `/etc/terminal_historial.txt` (64 órdenes, sin repetir la última) y se comparte entre
  terminales y reinicios. `history` en el escritorio enseña ese historial, numerado.
- **Las órdenes con claves no se guardan en el disco** (`wifi conectar`, `wpa psk`, `llm-config clave`, `correo clave`, o con
  «contraseña», «password», `clave=`, `token=`): siguen en la sesión para la flecha arriba, pero no se escriben.

## Dónde

- `terminal_core.c` (puro, `tests/test_terminal_651.c`): `tc_hist_cola`, `tc_hist_busca`, `tc_hist_secreta`,
  `tc_hist_texto`, `tc_hist_carga`.
- `term_ui.c`: la sugerencia atenuada tras el texto (`term_set_cola_fn`, `term_cola`) y el texto fijo de Ctrl+R.
- `gui_ventanas.c`: guardar y cargar, Ctrl+R (`term_busca_tecla`); `gui.c`: Tab y flecha derecha; `shell_apps.c`: `history`.

Probado en QEMU: tres órdenes, apagar, arrancar, `history` las enseña, `li` sugiere `listar Documentos`, Ctrl+R `doc` + Intro
deja `cd Documentos` escrito.
