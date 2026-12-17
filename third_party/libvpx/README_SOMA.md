# libvpx en SOMA (solo el decodificador VP9)

Licencia BSD de 3 cláusulas (ver `LICENSE`) con la concesión de patentes de `PATENTS`.

- Origen: https://chromium.googlesource.com/webm/libvpx (espejo https://github.com/webmproject/libvpx), commit
  `7455465ef1632664cbf1cddb010af8fd59bb4f98`.
- Configurado con `--target=generic-gnu --disable-vp8 --disable-vp9-encoder --enable-vp9-decoder --disable-multithread
  --disable-runtime-cpu-detect --disable-vp9-highbitdepth` (sin ensamblador ni intrínsecos). Lo generado por `configure`
  (`vpx_config.h`, `vpx_config.c`, `vp9_rtcd.h`, `vpx_dsp_rtcd.h`, `vpx_scale_rtcd.h`, `vpx_version.h`) está en `config/`.
- Copiados sin modificar: solo los `.c` que compila esa configuración (sin el codificador ni `vpx_write_yuv_frame.c`) y las
  cabeceras de sus carpetas.
- SOMA_865_VP9_HILOS: en `config/vpx_config.h`, `CONFIG_MULTITHREAD` pasa a 1 (lo único cambiado de lo que generó `configure`).
  En el reproductor (ring 3) `<pthread.h>` es `src/user/vplay/pthread/pthread.h` (cerrojos de espera activa) y los trabajadores
  de libvpx los da `src/user/vplay/vp_vp9.c` (`vpx_set_worker_interface`) sobre los hilos de cálculo de SOMA. El banco del
  anfitrión usa los pthreads del sistema. Ver `docs/PARCHE_865_VP9_HILOS.md`.
- SOMA_866_VP9_SIMD: el reproductor (x86_64) usa otra configuracion, en `config/x86_64`, generada con
  `--target=x86_64-linux-gcc --disable-x86-asm --enable-runtime-cpu-detect --disable-avx512 --disable-postproc` y el resto de
  opciones iguales (la linea completa esta en `config/x86_64/vpx_config.c`); tambien ahi `CONFIG_MULTITHREAD` pasa a 1. Sin
  ensamblador, `configure` solo deja las rutinas de intrinsecos: copiados sin modificar `vpx_dsp/x86/inv_txfm_{sse2,ssse3,avx2}.c`,
  `vpx_dsp/x86/loopfilter_{sse2,avx2}.c`, `vp9/common/x86/vp9_idct_intrin_sse2.c`, `vpx_ports/emms_mmx.c` y las cabeceras que
  necesitan. Cada `_ssse3.c` se compila con `-mssse3` y cada `_avx2.c` con `-mavx2`, como hace libvpx; se eligen al arrancar
  (`vpx_ports/x86.h`). `config/` (generica) queda para el banco del anfitrion cuando no es x86. Ver `docs/PARCHE_866_VP9_SIMD.md`.
- Lo usa el reproductor aislado `vplay.elf` (ring 3, `src/user/vplay/vp_vp9.c`). Ver `docs/PARCHE_583_MEDIA_WEBM.md`.
