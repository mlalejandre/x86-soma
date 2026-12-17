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
- Lo usa el reproductor aislado `vplay.elf` (ring 3, `src/user/vplay/vp_vp9.c`). Ver `docs/PARCHE_583_MEDIA_WEBM.md`.
