# Parche 816: el puntero se mueve aunque el escritorio esté ocupado

Marca: `SOMA_816_RATON_PRIMERO`.

## El fallo

Al cargar una ROM (y en otras acciones), el ratón se frenaba o se quedaba quieto y daba sensación de pesadez. El puntero lo
dibuja el bucle del escritorio. Si ese hilo está ocupado (leyendo una ROM del pendrive, atendiendo un clic largo), el ratón sigue
llegando, pero nadie lo dibuja hasta que el escritorio da la vuelta.

Lo curioso es que mientras se lee del disco USB, el controlador USB sigue atendiendo al ratón: `wait_event` llama a `ev_pump`, que
entrega los informes del ratón (`mouse_inject`) aunque el que espera sea el hilo del escritorio. El movimiento llegaba y se
acumulaba; solo faltaba pintarlo.

## Qué cambia

- **Cada vuelta del escritorio apunta cuándo empezó** (`gui_vuelta_ms`).
- **Cuando llega movimiento del ratón** (USB o Bluetooth, `mouse_inject`) y el escritorio lleva más de **30 ms** sin dar la
  vuelta, `gui_raton_rescate` calcula dónde quedará el puntero (`mouse_sombra`: lo último que pintó el escritorio más lo
  pendiente, con la velocidad de Ajustes). Después lo mueve ya en la pantalla (`fb_cursor_rescate`):
  - repone lo que tapaba con el búfer de atrás, que es lo último que se volcó;
  - pinta el puntero en el sitio nuevo;
  - deja apuntado dónde está, para que el siguiente volcado lo trate como si lo hubiera pintado él.
- **Una llave para la pantalla**: el volcado (`fb_present`) la toma (es corto). El rescate solo la prueba: si el volcado está en
  marcha, no hace nada, porque ya pinta el puntero el volcado. Nunca espera, así que no puede atascar nada.
- **No se rescata** con un programa a pantalla completa, con la escala de resolución ni con el filtro o la lupa de accesibilidad.
  En esos modos lo volcado no es el búfer tal cual. En ellos el puntero espera al escritorio, como antes.
- Cuando el escritorio vuelve, lee lo pendiente y llega al mismo sitio: el puntero no salta.
- `escritorio rescate [on|off|prueba]`:
  - `prueba` deja el hilo del escritorio ocupado 120 ms sin ceder y, mientras, le llega el ratón (como al leer del USB);
  - `escritorio latencia` dice cuántas veces se movió el puntero sin el escritorio.

## Medido en QEMU

`escritorio rescate prueba`: «BIEN, con el escritorio ocupado el puntero se movió solo 64 px (8 veces)». Son los 8 movimientos de
8 px que llegaron mientras el escritorio estaba parado.

## Límites

- **El trackpad PS/2** (el del ThinkPad) no pasa por `mouse_inject`: sus bytes se leen y se interpretan en el bucle del escritorio.
  Para él hace falta interpretar el paquete en la interrupción. Queda para un parche siguiente.
- Si el escritorio se para a mitad de dibujar, lo que se repone bajo el puntero puede llevar algo de lo que está a medias, en un
  cuadro de 32×32. El volcado siguiente lo deja bien.
- Este parche hace que el puntero no espere. Las esperas en sí (la ROM leyéndose en el hilo del escritorio, el parón de 17 s del
  OptiPlex) se arreglan llevando ese trabajo a un hilo. El 815 dirá cuál fue.

## Prueba

- `tests/test_raton_primero_816.py` (en `make test`): la llave alrededor del volcado, que el rescate nunca espera y suelta la llave
  en sus dos salidas, los modos en que no se rescata, la posición con lo pendiente, la condición de los 30 ms y la orden.
- `escritorio rescate prueba` en QEMU.
