# Parche 837: el puntero del trackpad también se mueve con el escritorio ocupado

Marca: `SOMA_837_TRACKPAD_RESCATE`.

## El problema

El 816 hizo que el puntero se moviera aunque el hilo del escritorio estuviera ocupado (leyendo una ROM del pendrive, atendiendo
un clic largo), pero solo con ratones USB o Bluetooth: esos pasan por `mouse_inject`. El trackpad del ThinkPad (PS/2,
Synaptics) y cualquier ratón PS/2 dejan sus bytes en la cola del i8042, y esos bytes solo los interpreta el bucle del
escritorio. Con el escritorio ocupado, el puntero del trackpad se quedaba quieto.

## Lo que cambia

- **Cuando llegan bytes del ratón PS/2** (`i8042_service`, desde la interrupción o el reloj), se intenta el rescate del 816
  (`gui_raton_rescate`).
  - Si el escritorio está vivo (ha dado la vuelta hace menos de 30 ms), no hace nada.
  - Nunca espera. Si el volcado de pantalla está en marcha, lo deja. Se llama ya fuera del cerrojo del i8042.
- **Dónde quedará el puntero** (`mouse_sombra`): a lo inyectado por USB se suma ahora el movimiento de los paquetes PS/2 que
  esperan en la cola (`ps2_pendiente`).
  - **Se miran sin sacarlos** (`i8042_aux_peek`), repitiendo lo que hará el escritorio al leerlos, pero sobre **copias** de su
    estado.
  - En **modo relativo**: el marco de los paquetes (3 o 4 bytes, con la misma resincronización a los 50 ms) y la aceleración del
    trackpad.
  - En **modo absoluto** (gestos): `syn_process` sobre una copia de `g_syn`.
  - Cuando el escritorio vuelve y lee los paquetes de verdad, llega al mismo sitio y el puntero no salta.
- **Clics, toques y rueda** los sigue atendiendo el escritorio, como en el 816. El rescate solo mueve el puntero.

## Pruebas

- **En QEMU**, `escritorio rescate ps2`: igual que `escritorio rescate prueba` del 816, pero los 8 movimientos de 8 px llegan
  como paquetes PS/2 por la cola del i8042, como del trackpad en modo relativo. Con el trackpad en modo absoluto (gestos), la
  orden dice que no aplica.
- `tests/test_trackpad_rescate_837.py` (en `make test`, 7 comprobaciones de fuente). Comprueba:
  - que se intenta el rescate al llegar bytes del ratón PS/2, ya fuera del cerrojo;
  - que mirar la cola no saca nada;
  - que se trabaja sobre copias del estado, en los dos modos;
  - la suma en `mouse_sombra`.
- **Sin probar en el ThinkPad.** El modo absoluto usa el mismo `syn_process` que ya prueba `tests/test_syn_167.c`, pero el rescate
  con el trackpad de verdad queda por comprobar en el equipo.
