# Parche 560 — El escritorio espera a que pase algo

<!-- SOMA_560_ESCRITORIO_ESPERA -->

Primer parche de la fase 2 (reposo guiado por eventos). Con todo quieto, el bucle del escritorio dormía 1 ms por vuelta y en
cada vuelta sondeaba teclado, ratón y los tics de las aplicaciones: unos 990 despertares por segundo solo de ese hilo, de los
~1.180 de todo el sistema. Cada despertar saca a la CPU de su estado de reposo; en un portátil es consumo.

## El cambio

- **La espera** (`src/ui/gui.c`, al final de cada vuelta): si todo está quieto (el último latido fue solo de la barra, parche
  545), duerme hasta el siguiente latido, como mucho 8 ms. Si algo cambia en pantalla, si se arrastra una ventana, hay un botón
  pulsado o hay entrada pendiente, duerme 1 ms como antes: hay trabajo que avanza a cada vuelta (miniaturas, páginas) y no se
  ralentiza.
- **Los avisos** (`gui_despierta()`): despiertan al escritorio en cuanto llega algo. Lo llaman la entrada de teclas
  (`keyboard_inject_scancode`, PS/2 y USB), la del ratón (`mouse_inject`, USB, y la cola del ratón PS/2), el texto metido en la
  consola (`console_inject_text`), la tecla Windows, y las peticiones de turno de pantalla de otros hilos (`gui_enter`,
  `gui_turn_begin`: el agente, el motor de documentos, las órdenes lentas). Lo que no avisa (un tic de una aplicación, una orden
  lenta que termina) se ve como mucho 8 ms después.
- **Sin carreras** (`thread_sleep_aviso`, `src/core/thread.c`): el hilo se marca dormido y después mira el aviso; quien avisa lo
  pone y después mira si el hilo duerme para despertarlo. Con un núcleo, la interrupción cae antes (el hilo ve el aviso y no
  duerme) o después (lo encuentra dormido y lo despierta). El aviso se borra al principio de cada vuelta, antes de leer la
  entrada, así que lo que llegue durante la vuelta tampoco se pierde. No recorre la lista de hilos: se guarda el descriptor del
  hilo del escritorio.
- `escritorio espera on|off`: lo enciende o lo apaga (off = 1 ms, como antes).

## Medido (`tools/perfil_reposo.py`, QEMU TCG, quieto)

| | despertares/s, 559 | 560 | del escritorio, 559 | 560 |
|---|---|---|---|---|
| Escritorio vacío | 1.179 | ~410-590 | 991 | ~220-400 |
| Terminal | 1.171 | ~400-450 | 983 | ~210-260 |
| Navegador | 1.231 | ~500-535 | 956 | ~220-255 |
| Ajustes | 1.145 | ~415-450 | 957 | ~210-250 |

La CPU activa en QEMU baja menos (por ejemplo, del 10-13 % al 8-10 %), porque en QEMU domina la interrupción del reloj a
1 kHz, que es el siguiente paso de la fase 2 (reloj sin tic fijo). En un equipo real, menos despertares es más tiempo en los
estados de reposo profundo de la CPU (MWAIT, parche 166).

## Lo que se ve y cómo responde

| Prueba | Resultado |
|---|---|
| Interacción (544 frente a 560): Hoja, Terminal, Notas, Imágenes, PDF, Navegador, Maquetador, YouTube, Programar, Ajustes | idénticas salvo lo que cambia entre dos ejecuciones del 544: la posición exacta del puntero, el reloj de Fecha y hora, `uptime`, las cifras de Sistema y los milisegundos que tarda el PDF |
| Tiempo de dibujo del PDF, misma imagen, `escritorio espera off` frente a `on`, tres veces | 1.419, 933 y 990 ms frente a 1.216, 1.469 y 897 ms: la misma dispersión |
| `make ci` completo | ver «Comprobado» |

Las teclas y el ratón despiertan al escritorio al instante, así que no responden más tarde que antes.

## Archivos

| Archivo | Cambio |
|---|---|
| `src/core/thread.c`, `src/core/thread.h` | `thread_sleep_aviso()` |
| `src/ui/gui.c`, `src/ui/gui.h` | la espera y `gui_despierta()` |
| `src/ui/gui_latido.c` | recuerda si el último latido fue solo de la barra |
| `src/ui/console.c`, `src/drivers/mouse.c`, `src/arch/x86_64/i8042.c`, `src/ui/gui_agente.c` | los avisos |
| `src/agent/shell_apps.c` | `escritorio espera on|off` |
| `CHANGELOG.md`, `docs/INDICE.md` | el apartado y el índice |

## Comprobado

- `make WERROR=1` (x86_64) y `make ARCH=aarch64 WERROR=1` sin avisos.
- `make ci` completo (compilar, tamaño, arranque, matriz de CPU, aislamiento, reposo, fallos, resistencia, rendimiento,
  AArch64), salvo `fault-check pantalla`, que ya fallaba antes (`docs/PARCHE_538_*`).
- Aplicar sobre una copia limpia del 559, `--comprobar` y `--revertir` deja los archivos idénticos.
