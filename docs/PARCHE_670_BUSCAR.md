# Parche 670 — Ctrl+F: buscar en lo que hay en la Terminal

<!-- SOMA_670_BUSCAR -->

**Ctrl+F** y se escribe lo que se busca: mientras se escribe, la última vez que sale queda **resaltada y a la vista**, y una barra
abajo dice cuál es: `Buscar: papelera  2 de 2   (Intro: la anterior, Esc: salir)`. **Intro** (o Ctrl+F otra vez) va a la
anterior (y al llegar arriba vuelve a empezar); **Esc** vuelve abajo con la línea como estaba. Sin distinguir mayúsculas; los
colores no cuentan.

Ctrl+F y la flecha derecha llegan con el mismo código (6): se distinguen por el Ctrl que el teclado guarda con cada tecla
(`keyboard_last_mods`). `help` lo cuenta junto a Ctrl+R (que busca en lo que se ha escrito, 651).

`tc_busca` y `tc_cuenta` (`term_core.c`, en `tests/test_termcore.c`); `term_busca`/`term_busca_barra` (`term_ui.c`);
`term_busca_pantalla` (`gui_ventanas.c`).
