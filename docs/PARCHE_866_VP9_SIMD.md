# Parche 866 — El VP9 con SSE2, SSSE3 y AVX2

<!-- SOMA_866_VP9_SIMD -->

Hasta el 865, el VP9 (el formato de YouTube) era lo único del reproductor aislado (`vplay.elf`, ring 3) que seguía todo en C
genérico: libvpx estaba configurado para `generic-gnu`. Ahora, en x86_64, usa las rutinas SIMD de libvpx que están escritas con
intrínsecos de C. No hace falta ensamblador ni ninguna herramienta nueva para compilar.

## Cuánto se gana

Banco del anfitrión (`tests/test_vp9_simd_866.py`, un hilo; segundos para reproducir entero, mejor de dos pasadas; la imagen es
idéntica bit a bit en todos los niveles):

| Vídeo | C | Hasta SSE4.1 | AVX2 |
|---|---|---|---|
| VP9 1280×720 | 0,87 | 0,63 (×1,4) | 0,55 (×1,6) |
| VP9 1920×1080 | 1,61 | 1,27 (×1,3) | 0,98 (×1,6) |

Se suma a los hilos del 865. El T480s (i5/i7 de 8.ª generación) tiene AVX2.

## Qué rutinas son, y cuáles no

Con `--disable-x86-asm`, el `configure` de libvpx solo deja las rutinas escritas con intrínsecos, y para el decodificador son las
que más pesan después de la interpolación:

- la transformada inversa (`vpx_dsp/x86/inv_txfm_{sse2,ssse3,avx2}.c` y `vp9/common/x86/vp9_idct_intrin_sse2.c`);
- el filtro de bloques (`vpx_dsp/x86/loopfilter_{sse2,avx2}.c`).

La interpolación de la compensación de movimiento (`vpx_convolve8_*`) y la predicción intra siguen en C, porque sus versiones SIMD
están en ensamblador nasm (`vpx_subpixel_8t_ssse3.asm` y otros), y las de intrínsecos de SSSE3 y AVX2 llaman a esas. Medido con
`vpxdec` de la libvpx original, en el mismo anfitrión y con un hilo:

| Vídeo | C | Intrínsecos (como SOMA ahora) | Con nasm |
|---|---|---|---|
| VP9 1280×720 | 1,14 | 0,74 (×1,5) | 0,60 (×1,9) |
| VP9 1920×1080 | 1,86 | 1,17 (×1,6) | 0,90 (×2,1) |

Con nasm se ganaría alrededor de un 25 % más, pero la compilación de SOMA pasaría a necesitar nasm en el Mac, en el contenedor y en
GitHub. Eso queda como decisión aparte.

## Cómo está hecho

- **Otra configuración para x86_64** (`third_party/libvpx/config/x86_64/`): las 6 cabeceras y `vpx_config.c` que genera
  `configure --target=x86_64-linux-gcc --disable-x86-asm --enable-runtime-cpu-detect --disable-avx512 --disable-postproc`, con las
  demás opciones iguales que la genérica. Como en la genérica desde el 865, solo cambia `CONFIG_MULTITHREAD` a 1. `--disable-postproc`
  hace falta porque para x86 `configure` lo activa por su cuenta (la genérica no lo tenía).
- **Archivos copiados sin modificar**: los seis `.c` de las listas de arriba, `vpx_ports/emms_mmx.c` (el `vpx_clear_system_state`
  con intrínseco, el que usa libvpx con Visual Studio) y las cabeceras `vpx_dsp/x86/{inv_txfm_sse2,inv_txfm_ssse3,mem_sse2,transpose_sse2,txfm_common_sse2}.h`.
- **Makefile**: `vplay.elf` usa `config/x86_64` en lugar de `config/`. Los `_ssse3.c` se compilan con `-mssse3` y los `_avx2.c`
  con `-mavx2`, igual que en libvpx (`VP_VPX_SSSE3`, `VP_VPX_AVX2`). El resto del reproductor sigue en SSE2.
- **Elección al arrancar**: la hace libvpx (`vpx_ports/x86.h`, `x86_simd_caps`), que pregunta a la CPU con CPUID y mira en XCR0 si
  el sistema guarda los YMM antes de usar AVX2. Los núcleos secundarios copian CR4 y XCR0 del de arranque (`smp.c`), así que los
  hilos del 865 también pueden usar AVX2.
- **El mismo nivel que el resto del vídeo** (`vp_vpx_mascara`, en `vp_vp9.c`): libvpx deja acotar sus rutinas con la variable
  `VPX_SIMD_CAPS_MASK`. En ring 3 la lee el `getenv` de `vp_libc.c` (que antes no existía, igual que `strtoul` y `strtol`), y el
  banco del anfitrión la pone con `setenv`. Con el nivel forzado a C (`SOMA_VP_SIMD=0`) no usa ninguna; si el nivel de SOMA no
  llega a AVX2, usa hasta SSE4.1; si no, todas. Aunque la CPU no llegue a SSE4.2 (el mínimo de libavc y libhevc, por ejemplo QEMU
  con su CPU por defecto), el VP9 usa SSE2, que tiene cualquier x86_64. Por eso `media status` puede decir «rutinas de vídeo: C»
  mientras el VP9 usa SSE2: esa línea habla de H.264 y H.265.
- **Banco del anfitrión** (`tests/test_vplay_252.py`): en un x86_64 compila libvpx como en ring 3. En otro procesador (un Mac con
  ARM) usa la configuración genérica sin las carpetas x86. Los objetos de libvpx se recompilan si cambia la configuración.

No se toca el núcleo de SOMA.

## Pruebas

- `tests/test_vp9_simd_866.py` (en `make test`): VP9 de 720p y 1080p con `SOMA_VP_SIMD` 0, 2 y 3. Misma huella de todos los
  píxeles en los tres niveles, y los tiempos de arriba.
- `tests/test_video_hilos_864.py` y `tests/test_vplay_252.py`: siguen bien. Los hilos con AVX2 dan la misma imagen que con uno.
- `tests/prueba_video_hilos_864.py vp9` (QEMU, 4 núcleos): llega al final sin fotogramas malos y sin que caiga ningún hilo, con la
  CPU por defecto (SSE2) y con `SOMA_QEMU_CPU=max` (AVX2, también en los hilos de los núcleos secundarios).
- `tests/prueba_media_579.py webm` (9 de 9) y, con `SOMA_QEMU_CPU=max`, `webm mkv-hevc` (18 de 18).
