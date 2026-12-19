# Parche 905 — Un cuadro de la consola por cada retrazado de la pantalla

<!-- SOMA_905_ATAR_RETRAZADO -->

Tercero de la serie de fluidez. Con el barrido ya leído (904), `megadrive medir` en el ThinkPad dio **0 desgarros** en 9.049 copias:
lo que se ve no es un desgarro, es el **ritmo**. La consola emulaba cada cuadro por su reloj (Mega Drive: 59,92 Hz) y el panel
enseña los suyos a 60,02 Hz; los cuadros llegaban al volcado en una fase que se movía y que a ratos caía justo en el límite, con el
trabajo de cada cuadro (de 2 a 30 ms) decidiendo si salía en este retrazado o en el siguiente. Un cuadro repetido y el siguiente
perdido: en un scroll, la imagen se para y luego avanza el doble, como franjas a trompicones.

## Qué cambia

- **Atada al retrazado.** Si se puede leer el barrido y la consola va a menos de un 0,4 % del panel (`er_atable`, en `emu_ritmo.h`),
  el hilo de la partida empieza cada cuadro cuando el barrido pasa por la **fila de arriba de la imagen del juego**
  (`barrido_espera_cruce`). Así cada cuadro tiene casi un cuadro entero del panel (16,6 ms) para emularse, filtrarse, pintarse y
  copiarse, y siempre sale en el retrazado siguiente: uno por retrazado. La espera duerme mientras falta mucho y solo gira el último
  milisegundo y medio; nunca pasa de 1,5 cuadros.
- **El sonido absorbe la diferencia.** 59,92 frente a 60,02 Hz es un 0,17 % más de cuadros por segundo; el ajuste fino del 795
  remuestrea el sonido hasta un 0,5 %, así que se queda en su sitio sin que se oiga. El juego va un 0,17 % más rápido, que no se nota.
- **Lo que no se ata** sigue por su reloj, como antes: consolas PAL (50 Hz), la WonderSwan (75,5 Hz), un panel que no sea de 60 Hz o
  un equipo sin barrido (QEMU, gráficas que no son Intel).
- **`megadrive atar on|off`** para comparar (por defecto, `on`).
- **La medida de los retrazados estaba mal en parte (903).** Contaba la fase de cada copia desde la línea 0 de la pantalla; un cuadro
  copiado con el barrido por encima de la imagen (línea 50, la imagen empieza en la 120) sale en ese mismo barrido, pero parecía a dos
  retrazados del anterior y el siguiente a cero: repetidos y perdidos que no lo eran. Ahora se cuenta desde la fila de arriba de la
  imagen. Las cifras del 903 y el 904 (69 % bien) eran por eso peores de lo real; el problema existe igual (la simulación lo
  reproduce) pero no sé aún cuánto pesaba de verdad.
- **`megadrive medir`** dice cuántos cuadros fueron atados y cuánto esperó el hilo al barrido, y cada cuánto da una vuelta el
  escritorio mientras se juega (y cuántas de más de 25 ms): la medida del 903 vio cuadros que se quedaban hasta 13 retrazados en
  pantalla con el hilo de la partida a tiempo, así que algo para al escritorio.

## Comprobado

`tests/test_atar_905.c` (11 comprobaciones; panel simulado de 1112 líneas a 60,02 Hz con reloj virtual): el cruce vuelve justo después
de la línea pedida desde 200 sitios al azar y en menos de un cuadro, y no se cuelga con el panel parado; `er_atable`; y el camino entero
simulado con la imagen maximizada del T480s (filas 120 a 1027) y de 2 a 15 ms de trabajo por cuadro: **atada, 1.199 de 1.199 cuadros a
un retrazado cada uno**; por reloj a 59,92 Hz, con el mismo trabajo, 31 repetidos y 30 perdidos. Sin contar la fase desde la imagen
(mutación) falla 1; sin el cruce, 3; atando siempre, 1. `test_medida_903` (38) y `test_mdapp_372` comprueban el informe y la orden.
