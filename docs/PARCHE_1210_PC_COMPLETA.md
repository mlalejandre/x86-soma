# Parche 1210: SOMA PC a pantalla completa

<!-- SOMA_1210_PC_COMPLETA -->

Va encima del 1209. El plan está en [SOMA_PC.md](SOMA_PC.md).

## Qué hace

- Con la máquina encendida, el botón **Pantalla completa**, **Alt+Intro** o `abrir somapc completa` dejan solo la pantalla del PC, a 4:3 y lo más grande que quepa.
- **Se sale con Alt+Intro**, y al entrar lo recuerda unos segundos. Todo lo demás es de DOS, también Esc y las teclas de función. Si la máquina se apaga, se vuelve a la ventana.
- El ratón sigue siendo el de DOS, en su sitio.
- Los toques de tecla muy cortos ya no se pierden (10 ms, los de la orden `sendkey` de QEMU, o con el equipo cargado): si DOS no llegó a ver la tecla apretada, se le da un toque. Solo con letras, números, Intro, Esc, Tab, borrar, espacio y flechas.

## Cómo funciona

- `src/ui/gui_pc_completa.c`, un bucle como el de las consolas (931). La máquina sigue en su hilo: ni el sonido ni el ritmo cambian.

## Comprobado

- `tests/test_pc_app_1203.c`: Alt+Intro la pide una vez y ese Intro no llega a DOS; el ratón va a su sitio con el dibujo grande.
- En SOMA entero con QEMU (`tests/prueba_somapc_completa_1210.py`): sin escritorio alrededor, se dibuja con el ratón y se vuelve a la ventana.
- **Sin probar**: el T480s.

## Archivos protegidos

No toca ninguno.
