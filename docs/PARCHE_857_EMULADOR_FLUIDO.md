# Parche 857 — La consola no se ralentiza al abrir una web

Marcador: `SOMA_857_EMULADOR_FLUIDO`.

## Lo que pasaba

Con un juego en marcha, abrir una página en el navegador hacía la emulación «muy evidente y dolorosamente» más lenta
(ThinkPad). Había dos causas:

1. **El hilo que lleva el ritmo de la consola (`consolas`) tenía prioridad normal.** Ese hilo despierta cada milisegundo para
   lanzar el cuadro siguiente, dar el sonido y presentar la imagen. Competía de igual a igual con lo que el navegador mueve en
   el núcleo: la entrada y salida del JavaScript, las imágenes, la red y el proceso de la página. Una página cargando son muchos
   despertares seguidos: el hilo de la consola llegaba tarde, se saltaban cuadros y el sonido se cortaba.
2. **Hyperthreading.** La consola emula en un núcleo reservado (449), pero el proceso del navegador podía ir a parar al otro
   hilo del *mismo* núcleo físico. Los dos se reparten ese núcleo, así que la consola perdía casi la mitad de su CPU.

## Qué cambia

- `consolas` pasa a prioridad **interactiva**, como el escritorio y la entrada. Desaloja a los procesos de usuario en cuanto
  despierta y gana a lo normal. Sus trabajos de fondo (`consolas-rom`, `consolas-caratulas`, `consolas-sram`, `juegoteca-*`) y
  las imágenes de la web (`web_img_io`) pasan a **fondo**. Con el envejecimiento del planificador, nadie se queda sin CPU.
- El núcleo reservado para la consola se elige primero entre los núcleos físicos **enteros** libres (sin hilos de usuario en el
  hermano). Al repartir hilos de usuario (el navegador y sus procesos), el hermano del núcleo de la consola queda como último
  recurso, igual que el del núcleo 0.

## Pruebas

`tests/test_sched.c` comprueba las prioridades nuevas por nombre. En QEMU no se puede medir: no tiene hyperthreading y va sin
aceleración. Lo que de verdad dice si va bien es probarlo en el ThinkPad: juego en marcha y una página cargando.
