# Parche 863 — El vídeo con SSE4.2 y AVX2 (fase 2, primera parte)

<!-- SOMA_863_VIDEO_SIMD -->

Segunda fase del análisis de los núcleos (después del 862). El reproductor aislado (`vplay.elf`, ring 3) decodificaba H.264 y
H.265 solo con las rutas en C genérico de libavc y libhevc, y pasaba cada fotograma de YUV a XRGB píxel a píxel. Ahora usa las
rutinas SIMD de las dos bibliotecas y una conversión de color vectorial, según lo que tenga el procesador. El núcleo de SOMA no
cambia: todo es ring 3, más un dato nuevo en `media status`.

## Cuánto se gana

Banco del anfitrión (`tests/test_video_simd_863.py`; el mismo código que va en ring 3, 180 fotogramas cada vídeo, mejor de dos
pasadas, Xeon a 2,1 GHz):

| Vídeo | C (antes) | SSE4.2 | SSE4.2 + AVX2 |
|---|---|---|---|
| H.264 High 1280×720 | 1,87 s | 0,83 s (×2,3) | 0,83 s (×2,3) |
| H.264 Baseline 640×360 | 0,28 s | 0,18 s (×1,6) | 0,15 s (×1,9) |
| H.265 Main 1280×720 | 1,71 s | 0,79 s (×2,2) | 0,81 s (×2,1) |

**La imagen es idéntica, bit a bit, con los tres niveles**: la prueba calcula una huella de todos los píxeles de todos los
fotogramas y la compara.

De dónde sale: la conversión a XRGB se llevaba unos 0,56 s de cada vídeo de 720p (casi la mitad del tiempo una vez el
decodificador va con SSE4.2), y las rutinas SSE4.2 de las bibliotecas aceleran la decodificación aproximadamente 1,5 veces.

## Qué cambia

- **`third_party/libavc/x86/` y `third_party/libhevc/x86/`**: las rutinas x86 de las dos bibliotecas, de los mismos commits que
  el resto, sin modificar (ver sus `README_SOMA.md`). Se compilan con `-msse4.2`, como en Android y en sus CMake: las que se
  llaman «ssse3» usan también instrucciones SSE4.1. Los selectores y las tablas, sin banderas: solo rellenan punteros y datos.
  **El resto del reproductor sigue en SSE2** y corre en cualquier x86_64. Ninguna función de esos objetos la usa el código
  genérico (se ha mirado con `nm`).
- **`src/user/vplay/vp_simd.h`**: pregunta a la CPU desde ring 3 (CPUID) por SSE4.2 y AVX2. Para AVX2 mira además si el
  sistema guarda los registros YMM (XCR0, que pone `usermode.c` con XSAVE para todos los procesos). Sin SSE4.2 (QEMU con su CPU
  por defecto, `qemu64`), las rutas en C.
- **H.264** (`vp_vdec.c`): C y encima SSE4.2. **Las rutinas AVX2 de libavc no se usan ni se copian**: con ellas la imagen sale
  distinta de la de C en los dos vídeos H.264 de la prueba (las SSE4.2 dan la imagen exacta).
- **H.265** (`vp_hdec.c`): C y encima SSE4.2 (libhevc no tiene AVX2 para el decodificador).
- **Conversión a XRGB** (`vp_yuv_a_xrgb`, la usan H.264, H.265 y VP9): 8 píxeles por vuelta con AVX2 y 4 con SSE4.1, con las
  mismas cuentas en enteros de 32 bits que el bucle de C (mismo resultado). Cada función lleva su juego de instrucciones con el
  atributo `target`.
- **`media status`** dice qué rutinas usa el reproductor: `rutinas de video: C (el procesador no tiene SSE4.2)`, `SSE4.2` o
  `SSE4.2 + AVX2`. Va en un campo nuevo al final de `struct vp_ctrl` (`simd`; 0 = un `vplay` anterior que no lo dice).

## Pruebas

- `tests/test_video_simd_863.py` (en `make test`; fuera de x86_64 o sin ffmpeg con libx264 y libx265 se omite): los tres vídeos
  con los tres niveles (`SOMA_VP_SIMD=0|2|3`), huella de todos los píxeles y tiempos.
- `tests/test_vplay_252.py`: la reproducción, los saltos, los cortes, el audio y la comparación con ffmpeg, ahora con las rutinas
  SIMD (sin cambios en sus resultados).
- `tests/prueba_media_579.py` en QEMU: con su CPU por defecto, `mp4` y `hevc` por las rutas en C, 20 de 20. Con
  `SOMA_QEMU_CPU=max SOMA_SIMD_ESPERA="SSE4.2 + AVX2"`, `mp4`, `hevc` y `mp4-360` en ring 3 con SSE4.2 y AVX2, 30 de 30:
  reproduce, salta, suena, pantalla completa de borde a borde, y dice las rutinas que usa.

En el T480s (i5-8350U, con SSE4.2 y AVX2) `media status` debe decir `rutinas de video: SSE4.2 + AVX2`.

## Lo que sigue (fase 2, segunda parte)

Decodificar en varios núcleos: libavc y libhevc ya saben repartir un fotograma entre hilos (`ithread_*`, hoy vacíos en
`vp_libc.c`). En SOMA eso son hilos de cálculo en los núcleos secundarios (`SYS_SOMA_THR`, como la IA y los emuladores), que no
pueden hacer llamadas al sistema ni provocar fallos de página. Hace falta tocar antes la memoria del decodificador y unos
cerrojos de espera activa en ring 3.
