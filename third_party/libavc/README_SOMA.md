# libavc en SOMA

Decodificador H.264 de Ittiam (el decodificador por software de Android). Licencia Apache 2.0 (ver `LICENSE` y `NOTICE`).

- Origen: https://github.com/ittiam-systems/libavc, commit `e4fb9e993f2b25d3a9cdbf8e3fff1c3a65e4489a`.
- Copiado sin modificar: `common/*.c`, `common/*.h`, `decoder/*.c`, `decoder/*.h` y `common/x86/ih264_platform_macros.h` (aquí en `common/`).
- No se incluyen: el codificador, MVC/SVC, las rutinas en ensamblador o con intrínsecos de ARM, las de AVX2, `ithread.c` ni los ejemplos.
- SOMA_863_VIDEO_SIMD: `x86/` = `common/x86/*_ssse3.c`, `*_sse42.c` y `decoder/x86/ih264d_function_selector_{ssse3,sse42}.c`, sin
  modificar. Se compilan con `-msse4.2` (como en Android: las "ssse3" usan SSE4.1) y se eligen según la CPU en
  `src/user/vplay/vp_vdec.c` (`vp_simd.h`). Las de AVX2 no se copian: con ellas la imagen no sale igual que con las de C
  (`tests/test_video_simd_863.py`).
- Un único hilo; los hilos vacíos están en `src/user/vplay/vp_libc.c`.
- Lo usa el reproductor nativo `vplay.elf` (ring 3). Ver `docs/PARCHE_252_VIDEO_NATIVO.md`.
