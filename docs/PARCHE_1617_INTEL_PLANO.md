# Parche 1617: el vídeo y los juegos a pantalla completa los estira la gráfica

<!-- SOMA_1617_INTEL_PLANO -->

Va encima del 1616. Es la fase F de [GRAFICA_PLAN.md](GRAFICA_PLAN.md). **No se ha probado en el T480s: viene apagado. `pantalla plano on` lo enciende y `off` lo quita.**

## Qué hace

Un vídeo de 1280x720 o un juego de 320x224 a pantalla completa obligaban al procesador a calcular los dos millones de puntos del resultado en cada fotograma. Con esto SOMA copia la imagen pequeña, y la gráfica la estira mientras la manda al panel. Lo hace con un plano propio, encima de la pantalla y debajo del puntero.

| | Lo que copia SOMA por fotograma |
|---|---|
| Juego de 320x224, antes | 8,3 MB, además de estirarlo |
| Juego de 320x224, ahora | 0,3 MB |
| Vídeo de 1280x720, ahora | 3,7 MB |

El cambio de un fotograma a otro lo hace la gráfica en el refresco del panel, sin cortes y sin esperas.

## Cuándo se usa

- En el reproductor a pantalla completa, mientras no haya nada encima. Al mover el ratón sale la barra y vuelve a pintarlo SOMA.
- En Consolas a pantalla completa, **con la imagen en Suave**. Los otros modos (Nítida, Líneas, CRT, LCD, Píxel art) los sigue haciendo SOMA: la gráfica solo sabe estirar suavizando.
- Nunca para encoger, ni con la escala de Ajustes, los filtros o la lupa.
- Mientras se graba la pantalla o se hace una captura, lo pinta SOMA: si no, saldría un fotograma viejo.

## Las precauciones

- El plano usa los bloques del búfer de la pantalla que el firmware dejó sin dueño (del 446 al 859). Los 32 últimos son del puntero.
- El escalador 1 está encendido estirando de 1920x1080 a 1920x1080, es decir, nada. Se suelta antes de usar el 2 y se deja como estaba si algo falla. Si de verdad estirara, SOMA no sigue.
- La memoria de las imágenes se pide al empezar y se devuelve al salir. Se comprueba que lo que se escribe por la ventana de la gráfica llega a esa memoria.
- La primera vez se prueba con un cuadradito negro en la esquina: el panel tiene que tomarlo y no puede quedarse sin datos.

## Para otras gráficas

`struct pantalla_plano` (`src/drivers/pantalla_ctl.h`): dos funciones, enseñar una imagen estirada y quitarla.

## Pruebas

- `tests/test_intel_plano_1617.c`, con la gráfica simulada: los casos en los que tiene que negarse, un panel que no obedece y 16 000 fotogramas de ocho tamaños, sin escribir nunca en el que se ve.
- `tests/prueba_intel_plano_1617.py`, en QEMU con un plano de mentira: un vídeo y un juego a pantalla completa. SOMA no vuelca ni un fotograma mientras los enseña el plano.
