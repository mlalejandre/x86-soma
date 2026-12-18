# Parche 879 — Bandeja de eventos USB más grande y base de FS bien anotada

<!-- SOMA_879_ESTABILIDAD -->

Dos arreglos pequeños de estabilidad.

## La bandeja de eventos de xHCI (`xhci.c`)

`ev_pump` es el único que vacía el anillo de eventos del controlador USB. Los eventos de teclado, ratón, cámara y Bluetooth los
atiende ahí mismo; los demás (respuestas a órdenes y transferencias del pendrive, de la red USB…) van a una bandeja de la que los
recoge quien los espera. La bandeja tenía **32** huecos y, llena, echaba el evento más antiguo.

Desde el 868, quien espera una transferencia del pendrive cede la CPU mientras tanto, así que la bandeja pasa más tiempo con
eventos guardados. Con una ráfaga (la red USB, la cámara al pararse, o eventos de transferencias que ya nadie espera porque
vencieron), el más antiguo podía ser justo la respuesta que alguien esperaba. Entonces esa espera acababa en error de tiempo y la
escritura en el pendrive fallaba.

Ahora:

- La bandeja tiene **256** huecos, 4 KiB.
- Si aun así se llena, se sigue echando el más antiguo, que casi siempre es un evento que ya nadie espera. Se cuenta, y se avisa
  en el registro la primera vez: «USB: bandeja de eventos llena».

## La base de FS del núcleo 0 (`usermode.c`)

`arch_thread_switch` anota la base de FS cargada (`fs_actual`) para no reescribir el registro en cada cambio de hilo, pero
`SYS_SOMA_FS` escribía el registro **sin anotarlo**. El siguiente proceso cuya base coincidiera con la anotada se quedaba con la
del proceso que la cambió, y su almacenamiento por hilo apuntaba a otra dirección.

Desde el 873, el intermediario de la IA en su núcleo propio hace esa llamada en el núcleo 0, así que el caso dejó de ser teórico.
Ahora la anotación es del archivo (`g_fs_actual`) y la llamada la actualiza.

## Pruebas

`make ci-nucleo`, `github_check.py` y `make test-rapido`. `tests/prueba_ia_329.py` (IA con hilos y base de FS).
