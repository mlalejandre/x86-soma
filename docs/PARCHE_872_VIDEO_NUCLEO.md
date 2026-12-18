# Parche 872 — El vídeo en su propio núcleo

<!-- SOMA_872_VIDEO_NUCLEO -->

El 871 dio un núcleo propio al navegador. Este se lo da al reproductor aislado (`vplay`): reproducir, las miniaturas y los
fotogramas del montaje, el sonido de los clips y el codificador de la exportación. Su hilo principal decodifica (el H.264 con un
solo hilo, el resto con sus hilos de cálculo del 864/865) y, hasta ahora, se turnaba el núcleo 0 con el escritorio.

## Qué cambia

- **`vplay_sys.c`** pide núcleo propio (`sp.nucleo_propio = 1`). Como en el 871, solo si sobran núcleos: 4 o más en marcha y 2
  núcleos físicos libres aparte. Con el navegador y un vídeo, en el T480s quedan el núcleo 0 y un núcleo físico para repartir;
  un tercer proceso ya no lo consigue y corre como antes.
- **La llamada 32 en el secundario**: el reproductor espera a sus hilos de cálculo preguntando sin parar (op 3, «¿ha terminado?»)
  y mira cuántos núcleos hay libres (op 0). Las dos solo leen el estado de los hilos, así que se contestan en el propio secundario
  (`smp_np_syscall`, lo mismo que `sys_soma_thr`). Si cada pregunta fuera al núcleo 0, cada espera costaría una ida y vuelta.
  Lanzar un hilo (op 1) y la espera bloqueante (op 2) siguen yendo al núcleo 0. Solo vale para los procesos con hilos de cálculo
  (`np_hilos`).
- **El intermediario, con prioridad interactiva** (`np_bucle`): su trabajo es corto (una llamada y vuelta a esperar) y el proceso
  está parado hasta que lo hace. Con prioridad normal, cada llamada esperaba a que el escritorio acabara su fotograma (el núcleo es
  cooperativo) y en QEMU el vídeo tardaba segundos en arrancar: la prueba del 579 lo vio («salta hacia atrás»: a los 5 s iba por
  0,9). Ahora el aviso del secundario pide turno y el escritorio cede en su siguiente punto de cesión. Vale también para el
  navegador.
- **`cpus`** dice «procesos con núcleo propio (navegador, vídeo)».

## Pruebas

- `tests/prueba_video_hilos_864.py` (QEMU con 4 núcleos, H.265 y VP9): el reproductor corre en el núcleo 1 con núcleo propio y
  sus hilos de cálculo en el 2 y el 3. Llega al final sin fotogramas malos y sin que caiga ningún hilo.
- `tests/prueba_montaje_631.py` (exportar a 1080p) pasado con 4 núcleos, con varios reproductores a la vez: 11 de 11. La prueba
  cancelaba la primera exportación a los 25 s, y desde el 870 la exportación entera ya tarda unos 27 s con 2 núcleos y 20 con 4:
  ahora cancela a los 12.
- `tests/prueba_media_579.py`: ver abajo.
- `make test`, `make ci-nucleo` y `github_check.py`.
