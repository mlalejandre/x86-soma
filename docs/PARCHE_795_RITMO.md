# Parche 795: el ritmo con sonido

Marcador: `SOMA_795_RITMO`. Primero de la tanda contra los tirones de Consolas (plan en el 759 y medidas del autor en el T480s).

## Qué pasaba

Medido con `megadrive medir` en el T480s, *Aero the Acrobat* (Mega Drive, imagen Suave, con sonido):

- emular y filtrar un cuadro cuesta unos 4 ms de los 16,7 que hay;
- aun así, **248 tirones por minuto** (cuadros que llegan con más de 25 ms de hueco: unos 4 por segundo);
- **6.616 esperas a la tarjeta** en un minuto: 13 segundos esperando a trozos de 2 ms;
- el sonido llegaba a ir **244 ms** por delante de la imagen.

Con sonido, el bucle de la partida (`emu_hilo` en `md_app.c`) no seguía al reloj, sino a la cola de sonido de la partida:
emulaba un cuadro cuando esa cola bajaba de 60 ms y, si la veía por debajo de 20 ms, dejaba el siguiente sin dibujar. Pero el
hilo `audiod` pasa esa cola a la tarjeta cada 4 ms, manteniendo hasta 200 ms colocados en ella. La cola casi siempre estaba vacía
o casi: los cuadros salían a 16, 18 o 20 ms según el último bombeo, y los «vamos tarde» no lo eran.

## Lo que cambia

- **Manda el reloj, también con sonido.** Cada cuadro sale a su hora, medida en microsegundos con el contador del procesador
  (antes, sin sonido, en milisegundos enteros). La partida no espera nunca a la tarjeta. Un cuadro se deja sin dibujar solo si el
  reloj va más de un cuadro por delante, como sin sonido.
- **Lo que dura un cuadro de cada consola** sale de las muestras de sonido que da por cuadro (la media de los últimos 64): la NES
  y la Super Nintendo van a 60,1 cuadros por segundo, la Mega Drive a 59,92, la WonderSwan a 75,5, un juego PAL a 50. Antes, sin
  sonido, todas iban a 59,94 (y la WonderSwan, a un 80 % de su velocidad). Por eso la consola da siempre su sonido, también con el
  sonido quitado: el 759 midió que emularlo cuesta lo mismo (solo se tiraban las muestras). Con el sonido quitado, no se escribe.
- **El ajuste fino del sonido.** El reloj de la tarjeta y el del procesador nunca van exactos. Lo que se escribe se remuestrea unas
  décimas por mil (como mucho un 0,5 %, que no se oye) para que lo que hay por delante de lo que suena se quede en unos 80 ms: lo
  que hacen RetroArch y bsnes. El remuestreo es lineal, con la última muestra del cuadro anterior para que no haya escalones.
- **Sin cortes seguidos.** Al abrir el sonido se ponen 80 ms de silencio; si tras una parada larga lo que hay por delante baja de
  10 ms, se rellena con silencio en vez de dejar que se corte cuadro a cuadro. Si hubiera de más (no debería), se tira el sonido de
  ese cuadro en vez de acumularlo.
- **Reiniciar ya no deja el juego mudo.** Reiniciar mandaba al proceso de la consola «sin sonido» y, como la tarjeta seguía
  abierta, no se volvía a pedir. Ahora, tras cualquier orden (cargar, reiniciar, cargar partida) se pide otra vez.
- **El informe de `megadrive medir`**: la media de lo que había por delante, y una línea nueva con el ajuste fino («ajuste fino
  del sonido: media +0,03 %, entre -0,10 % y +0,12 %»). Lo que «da la consola» sale ya del último cuadro: antes se leía de un
  sitio que pisa la memoria del cartucho (el «2048x0» de *Donkey Kong Country* eran sus 2 KB de memoria).

Lo que se espera ver en el T480s con el mismo juego: los tirones por minuto cerca de cero, «0 esperas a la tarjeta» y el sonido
con unos 80 ms por delante en vez de hasta 244. El CRT de la Super Nintendo sigue costando lo mismo: eso es el 797.

## Cómo funciona

`src/apps/emu_ritmo.h` (puro, solo enteros, para el núcleo de AArch64 también):

- `er_apunta`/`er_periodo_us`: las muestras por cuadro y lo que dura un cuadro (de 8 a 40 ms; fuera de eso, el de siempre).
- `er_ajusta`: lo que hay por delante, suavizado unos 16 cuadros (el bombeo de `audiod` va a saltos de 4 ms), y el ajuste:
  150 ppm por cada ms de diferencia con el objetivo, como mucho 5.000 ppm.
- `er_remuestrea`: interpolación lineal en 16.16; con el ajuste a cero sale lo mismo, un par más tarde.

En `emu_hilo` (md_app.c) desaparecen la espera a la cola y los saltos por cola baja; el resto del bucle (saltarse como mucho tres
dibujos seguidos, volver a ponerse en hora si va más de 100 ms tarde, la memoria del cartucho, el tiempo jugado) sigue igual.

## Pruebas

- `tests/test_emu_ritmo_795.c` (en `make test`):
  - la duración del cuadro de la NES, la Mega Drive, un juego PAL y la WonderSwan, y que los cuadros sin sonido o con una duración
    imposible no cuentan;
  - el ajuste: cero en el objetivo, con tope en los dos sentidos y la ganancia;
  - el remuestreo: con cero sale igual y el cuadro siguiente empieza por el último del anterior; con +0,5 % salen 804.000 pares de
    800.000 y con -0,5 %, 796.000, sin escalones; sin sitio no se sale;
  - el bucle entero contra una tarjeta de mentira, un minuto, con relojes que se desvían ±300 y ±2.000 ppm, `audiod` a saltos de
    4 ms y ±1 ms de error al dormir: ningún corte y entre 64 y 96 ms por delante; con el núcleo 0 parado 60 ms, tampoco hay corte.
- `tests/test_emu_medida_759.c`: la media y el ajuste en el informe.
- `test_mdapp_372`, `prueba_consolas_577` (QEMU) siguen igual.
