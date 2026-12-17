# Parche 864 — El H.265 en varios núcleos (fase 2, segunda parte)

<!-- SOMA_864_VIDEO_HILOS -->

El reproductor aislado (`vplay.elf`, ring 3) decodificaba siempre con un solo hilo: los `ithread_*` que libavc y libhevc usan para
repartir un fotograma eran vacíos. Ahora el **H.265** se decodifica con el hilo principal y hasta **dos hilos de cálculo en los
núcleos secundarios**. El **H.264 sigue con uno**: se midió y los hilos de libavc no aceleran.

## Lo que se midió antes de decidir

Banco del anfitrión con hilos POSIX de verdad (el anfitrión tenía 2 núcleos; segundos para reproducir entero, menos es mejor):

| Vídeo | 1 núcleo | 2 núcleos | 3 núcleos |
|---|---|---|---|
| H.264 High 1280×720 | 0,79 | 0,84 | 0,85 |
| H.264 High 1920×1080 | 1,01 | 1,10 | 1,17 |
| H.264 Baseline 640×360 | 0,13 | 0,17 | 0,20 |
| H.265 1280×720 | 0,86 | 0,57 | 0,50 |
| H.265 1920×1080 | 0,98 | 0,67 | 0,76 |

libavc reparte un fotograma entre «leer el flujo» y «reconstruir», y aquí lo que manda es leer el flujo (CABAC). Con hilos que se
quedan vivos entre fotogramas (`u4_keep_threads_active = 1`) tampoco ganaba. libhevc reparte por filas de bloques y sí gana. En
la prueba final (`tests/test_video_hilos_864.py`, con 2 núcleos) sale ×1,3-1,6; el anfitrión es una máquina virtual y las cifras
varían de una pasada a otra.

## Cómo funciona

- **`vp_libc.c`: los `ithread_*` sobre los hilos de cálculo de SOMA** (llamada 32, `SYS_SOMA_THR`: la misma que usan la voz, la
  IA y los emuladores). Un hilo así corre en ring 3 en otro núcleo y **no puede hacer llamadas al sistema ni provocar fallos de
  página**. Por eso:
  - las pilas (3 × 256 KiB) salen de un bloque reservado y tocado de antemano;
  - cuando el vídeo va con hilos, `vp_hdec.c` toca cada página de lo que reserva libhevc (toda su memoria pasa por su
    `pf_aligned_alloc`; libhevc no usa `malloc`) y de los búferes de salida (`vp_toca`);
  - los cerrojos son de espera activa; «ceder» es `pause` en un secundario y ceder al sistema en el hilo principal. Se sabe en
    qué hilo se está por la pila.
- **Un hilo por trabajo finito**: libhevc se usa con `u4_keep_threads_active = 0`, así que los hilos se crean al empezar cada
  fotograma y se recogen al acabarlo. Entre fotogramas los núcleos quedan libres para lo demás.
- **Sin núcleo libre** (la IA o una consola los ocupan), `ithread_create` falla y el hilo principal hace ese trabajo: libhevc
  también saca trabajos de su cola al acabar de leer el fotograma, y la cola (sin bloqueo) cabe un fotograma entero. La prueba lo
  comprueba con la misma imagen.
- **Si un hilo cae** (una excepción de la CPU: un vídeo corrupto, o memoria que se escapara a lo anterior), el hilo principal lo
  ve al esperar (consulta sin bloquear, `SYS_SOMA_THR` op 3, cada 256 cesiones y al recoger cada hilo). El reproductor dice
  «Fallo al decodificar con varios núcleos (excepción N)» y termina, en vez de quedarse esperando a los demás hilos para siempre.
  El sistema para sus hilos al acabar el proceso.
- **Cuántos**: `vp_nucleos_hevc()` (`vp_simd.h`): el principal más `min(núcleos libres, 2)`. Así siempre queda un núcleo físico
  del T480s para el pintado repartido (862), la consola o la IA. Los hilos del vídeo van primero a núcleos físicos distintos
  (`smp_user_start`, 361).
- **`vplay_sys.c`**: el proceso del reproductor tiene `may_thr = 2` (hilos de cálculo sin exigir AVX2: usan SSE, que cada núcleo
  deja listo al empezar un hilo). No se toca ningún archivo de `protected.txt`.

## Pruebas

- `tests/test_video_hilos_864.py` (en `make test`): H.265 a 720p y 1080p con un núcleo, con 3 pedidos sin que arranque ninguno
  (los hilos vacíos del banco) y con 2, 3 y 4 hilos POSIX (`tests/ithread_pthread_864.c`). La huella de todos los píxeles es la
  misma en todos los casos.
- `tests/prueba_video_hilos_864.py` (QEMU, a mano): SOMA con 4 núcleos reproduce un H.265 de 720p con sonido y salta atrás. Los
  núcleos 1 y 2 trabajan (unos 13 s cada uno durante el vídeo), ningún hilo cae y llega al final sin fotogramas malos, con la
  CPU por defecto (rutas en C) y con `SOMA_QEMU_CPU=max` (SSE4.2 + AVX2). En QEMU sin aceleración se salta muchos fotogramas
  para seguir al sonido; eso no cambia con el parche.
- `tests/prueba_media_579.py hevc mkv-hevc mp4` con `-cpu max`: 30 de 30.
- `tests/test_vplay_252.py` y `tests/test_video_simd_863.py`, sin cambios en sus resultados.

## En el ThinkPad

Para ver el efecto: un H.265 a 1080p en `media`. `media status` debe decir pocos o ningún fotograma saltado; `cpus` muestra a
los núcleos secundarios trabajando mientras se reproduce.

## Pendiente

- **VP9** (YouTube): libvpx sabe repartir por *tiles* con hilos; sería el mismo mecanismo.
- **H.264**: el reparto de libavc no sirve; habría que decodificar varios fotogramas a la vez, lo que libavc no hace.
