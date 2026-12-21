# Parche 931: Consolas a pantalla completa de verdad (SOMA_931_CONSOLAS_COMPLETA)

Pendiente de la lista: jugar en Consolas a pantalla completa. Hasta ahora lo más parecido era maximizar la ventana (729), que
deja la barra de arriba, el dock, la barra de la ventana y la fila de interruptores.

## Lo que se ve

- **Entrar**: F11 jugando, el botón nuevo de la barra (dos flechas hacia las esquinas, «Pantalla completa (F11)»), doble clic en
  la imagen del juego, la orden `megadrive completa` o pedírselo al jugador («quiero jugar al Sonic en pantalla completa»; antes
  solo maximizaba).
- **Dentro**: solo el juego, sobre negro y ajustado a la pantalla como en la ventana (proporción de la tele, o píxeles exactos si
  está elegido), con el filtro de imagen elegido. El mando USB y el teclado del juego funcionan igual; también F5/F8 (guardar y
  cargar partida), F6/F7 (ranura) y Tab. Al entrar o mover el ratón se ve el puntero y un aviso arriba («Esc o F11: salir de la
  pantalla completa») durante 2,5 s.
- **Pausa**: un clic (o el botón de pausa del mando) pone el menú de pausa encima del juego, sin salir; se maneja con las flechas,
  Intro y Esc, o con el ratón.
- **Salir**: Esc (sin pausa), F11, doble clic, o elegir en el menú algo que deja el juego (Controles, Juegoteca, Cerrar). Se
  vuelve a la ventana como estaba, con el juego en marcha.

## Cómo está hecho

- `md_app.c`: `md_app_pide_completa()` apunta la petición (espera hasta 15 s a que haya juego en marcha, porque el jugador la
  pide antes de cargarlo) y `md_app_completa_pedida()` la entrega al escritorio. `md_app_pinta_completa(W, H)` llama a
  `pinta_juego` con toda la pantalla y sin la fila de interruptores (`g_completa`), así salen igual el menú de pausa y la guía.
- Doble clic: el primer clic pone la pausa y su menú, así que el segundo cae encima de una opción. `md_app_click` mira primero si
  es el segundo de un doble clic en el juego (500 ms): deshace la pausa y devuelve 2.
- `src/ui/gui_md_completa.c` (como el vídeo de Media, 579): la pantalla solo para él (`fb_pantalla_sola`), `md_app_tick` en cada
  vuelta (lee el mando y trae el cuadro), repinta solo con cuadro nuevo, aviso o pausa, y espera al retrazado como la ventana.
  Al salir, el escritorio se repinta entero.

## Pruebas

- `tests/test_consolas_931.py` (32 comprobaciones).
- QEMU con la ROM de prueba de Mega Drive: F11 entra y Esc sale; el botón de la barra con su globo; doble clic entra y otro
  doble clic sale con el juego sin pausa; `megadrive completa` y, dentro, un clic enseña el menú de pausa y Esc lo quita sin salir.
- `tests/test_fisico_835.py`: buscaba la lista de iconos terminada justo en `I_COLECCION, I_N`; ahora acepta los que se añaden
  detrás (aquí, `I_COMPLETA`).
