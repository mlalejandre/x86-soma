# Parche 865 — El VP9 en varios núcleos

<!-- SOMA_865_VP9_HILOS -->

El VP9 es el formato de YouTube. El reproductor aislado (`vplay.elf`, ring 3) lo decodificaba con un solo hilo: libvpx estaba
configurado sin hilos (`CONFIG_MULTITHREAD = 0`). Ahora usa el mismo mecanismo que el H.265 del 864: el hilo principal y hasta
dos hilos de cálculo en los núcleos secundarios.

## Cuánto se gana

Banco del anfitrión con hilos POSIX (2 núcleos; segundos para reproducir entero; la imagen es idéntica bit a bit en todos los
casos):

| Vídeo | 1 núcleo | 2 núcleos |
|---|---|---|
| VP9 1280×720, 2 columnas de tiles | 0,94 | 0,74 (×1,3) |
| VP9 1920×1080, 4 columnas de tiles | 1,67 | 1,30 (×1,3) |
| VP9 640×360, 1 columna | 0,27 | 0,31 (sin ganancia: en SOMA, un hilo) |

YouTube codifica el VP9 con varias columnas de tiles a partir de 720p, que es lo que libvpx reparte entre hilos. Con 3 o 4 hilos
en un anfitrión de 2 núcleos sale peor (hay más hilos que núcleos). El T480s tiene 3 núcleos físicos libres para esto.

## Cómo funciona

- **libvpx con `CONFIG_MULTITHREAD = 1`**: es lo único cambiado de lo que generó su `configure` (`third_party/libvpx/config/vpx_config.h`).
  Sin eso, su código multihilo correría sin esperas entre hilos.
- **`<pthread.h>` de ring 3** (`src/user/vplay/pthread/pthread.h`, solo al compilar libvpx para `vplay.elf`): usa los tipos de
  las cabeceras del sistema. Los cerrojos son de espera activa y esperar una condición es soltar el cerrojo, ceder y volver a
  cogerlo (POSIX permite ese despertar espurio y libvpx siempre vuelve a mirar su condición). `pthread_create` no se usa.
- **Trabajadores propios** (`vp_vp9.c`, `vpx_set_worker_interface`): los de libvpx son hilos que se quedan esperando entre un
  trabajo y otro, y en SOMA un hilo de cálculo no puede esperar así. Cada encargo (`launch`) es un hilo de cálculo nuevo, que hace
  ese trabajo y termina, y `sync` lo recoge. Van sobre los `ithread_*` del 864 (pilas tocadas de antemano, fallos vigilados).
- **Memoria**: con hilos, `malloc` toca cada bloque al darlo (`vp_tocar_monton`), porque libvpx reserva por `vpx_malloc`. El montón
  tiene ahora un cerrojo de espera activa.
- **O todos o ninguno**: los trabajadores del filtro por filas se esperan unos a otros, así que no se puede hacer un encargo en el
  hilo principal en lugar de en otro núcleo (se queda esperando a un trabajador que aún no ha empezado; **la prueba lo encontró**).
  Por eso, antes de cada fotograma, `v9_decode` mira si hay núcleos libres para todos los trabajadores que reservó libvpx y, si
  no, ese fotograma va con un solo hilo (`max_threads` del decodificador). Tampoco reparte cuando el vídeo tiene una sola columna
  de tiles. Al abrir, igual. Si aun así otro proceso se lleva un núcleo en ese instante, se insiste 2 s; si sigue sin haberlo, el
  reproductor lo dice («No quedan núcleos libres para decodificar el vídeo») y termina, en vez de quedarse colgado.

No se toca el núcleo de SOMA (el proceso ya tenía los hilos de cálculo desde el 864).

## Pruebas

- `tests/test_video_hilos_864.py` (en `make test`) también con VP9 a 720p, 1080p y 360p de una sola columna: con un núcleo, con 3
  pedidos sin hilos disponibles y con 2, 3 y 4 hilos POSIX. Misma huella de todos los píxeles en todos los casos. El banco del 252
  ya acepta WebM en el guion `normal` (no exige el índice de un MP4).
- `tests/prueba_video_hilos_864.py vp9` (QEMU, 4 núcleos): un WebM VP9 de 720p con 2 columnas y sonido Opus. Los núcleos 1 y 2
  trabajan (unos 10 s cada uno), ningún hilo cae y llega al final sin fotogramas malos, con la CPU por defecto y con
  `SOMA_QEMU_CPU=max`.
- `tests/prueba_media_579.py webm mkv-hevc hevc`: 27 de 27.

## Pendiente

El VP9 de SOMA sigue en C genérico (libvpx se configuró sin rutinas SIMD). Sus rutinas SSE2/SSSE3/AVX2 serían la mejora más grande
que queda para YouTube, pero parte de ellas están en ensamblador (nasm) y la compilación de SOMA no lo usa: hay que estudiarlo
aparte.
