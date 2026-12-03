# Parche 449: las consolas emulan en su propio núcleo

El emulador de Consolas (Mega Drive, Master System, Game Gear, NES y Super Nintendo) se ralentizaba. La causa: SOMA ejecuta
todos sus hilos en el núcleo 0 (el escritorio, el orbe, la red, la WiFi, el agente...) y los demás núcleos solo hacen trabajos
de cálculo que el 0 les reparte (pintar por franjas, la IA). El hilo de la consola competía por el núcleo 0 con todo lo demás: en
cuanto el escritorio, la red o el navegador tenían trabajo, el juego perdía cuadros.

## Qué cambia

- Mientras se juega, cada cuadro se emula en un **núcleo secundario reservado** para la consola. El hilo de la consola le pasa
  el cuadro, duerme mientras se calcula (el núcleo 0 queda libre para el escritorio) y después saca la imagen y el sonido como
  antes. Las consolas solo calculan sobre su propio estado (sin memoria dinámica, ficheros, red ni consola), así que se pueden
  ejecutar en otro núcleo tal cual.
- Se reserva el núcleo de índice más alto que esté **en otro núcleo físico que el 0** (con Hyper-Threading, el hermano del 0
  comparte sus unidades) y que no tenga un hilo de cálculo de usuario. Mientras dura la reserva, el reparto de trabajos
  (`smp_parallel`) usa los demás; al pausar, al dejar la ventana o al parar el juego, el núcleo vuelve al reparto.
- Si no hay núcleo libre (un solo núcleo, `cpus 1`, o la IA usándolos todos), se emula en el hilo de siempre; se vuelve a
  intentar cada segundo.
- `megadrive` dice a cuántos cuadros por segundo va y en qué núcleo; `megadrive nucleo off` vuelve a emular en el núcleo 0 (para
  comparar) y `megadrive nucleo on` lo deshace.

## Núcleo (`src/arch/x86_64/smp.c`)

API nueva `smp_kjob_reserve / start / done / release` (en `src/core/smp.h`): un trabajo largo en un núcleo reservado, sin que el
núcleo 0 espere. `smp_parallel_n` lee cuántos núcleos hay **después** de tomar el reparto (así una reserva no puede colarse en
medio), y los hilos de usuario no usan el núcleo reservado. En aarch64 la reserva todavía no existe: el cuadro se calcula en el
momento, como antes.

## Cómo se ha probado

- `tests/test_mdapp_372.c`: la aplicación de verdad con un núcleo reservado simulado: cada cuadro pasa por él, se reserva una
  sola vez, `megadrive` lo dice, y `megadrive nucleo off` lo suelta y emula en el 0.
- QEMU con 4 núcleos (`-smp 4`): la ROM de prueba se juega en el núcleo 3 (48 cuadros por segundo en QEMU sin aceleración), la
  imagen es la de siempre, guardar partida funciona y el sistema responde. Con `megadrive nucleo off`, igual en el núcleo 0.
- En QEMU no se nota la diferencia (el escritorio apenas trabaja). En el T480s debería: el juego ya no comparte el núcleo con el
  escritorio, la red ni el navegador.
- Núcleo x86_64 y aarch64 con `-Werror`; comprobación con clang.

## Archivos

`src/arch/x86_64/smp.c`, `src/arch/aarch64/smp.c`, `src/core/smp.h`, `src/apps/md_app.c`, `tests/test_mdapp_372.c`.
