# libopus en SOMA

Licencia BSD (ver `COPYING`).

- Origen: https://github.com/xiph/opus, commit `c9db67d656eb9ba303bfd7c42b7555a71c5cdbfe`.
- Copiados sin modificar: las fuentes de `celt_sources.mk`, `silk_sources.mk` (enteros y `float`) y `opus_sources.mk` (también
  las de coma flotante), sin las carpetas de cada procesador (x86, ARM, MIPS) ni DNN, con las cabeceras de esas carpetas.
- Se compila con `-DOPUS_BUILD -DUSE_ALLOCA` (rutas en C; el redondeo usa SSE).
- Lo usa el reproductor aislado `vplay.elf` (ring 3, `src/user/vplay/vp_opus.c`). Ver `docs/PARCHE_583_MEDIA_WEBM.md`.
