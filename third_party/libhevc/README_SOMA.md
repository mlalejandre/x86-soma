# libhevc en SOMA

Decodificador H.265 (HEVC) de Ittiam (el decodificador por software de Android). Licencia Apache 2.0 (ver `LICENSE` y `NOTICE`).

- Origen: https://github.com/ittiam-systems/libhevc, commit `34bc8b71debb6e1a6a333de9e47cc80792882ba2`.
- Copiado sin modificar: `common/*.c`, `common/*.h`, `decoder/*.c`, `decoder/*.h` y `common/x86/ihevc_platform_macros.h` (aquí en `common/`).
- No se incluyen: el codificador, las rutinas en ensamblador o con intrínsecos (ARM, SSSE3, SSE4.2, AVX2), `ithread.c`, las pruebas
  ni los ejemplos.
- Se compila con `-DX86 -DENABLE_MAIN_REXT_PROFILE -DDISABLE_AVX2 -DDISABLE_SEI`, como en Android. SOMA usa solo las rutas en C
  genérico, un único hilo y salida de 8 bits. La selección de funciones está en `src/user/vplay/vp_hdec.c` y los hilos vacíos en
  `src/user/vplay/vp_libc.c`.
- Lo usa el reproductor aislado `vplay.elf` (ring 3). Ver `docs/PARCHE_582_MEDIA_HEVC.md`.
