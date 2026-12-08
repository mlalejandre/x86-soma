# Decodificadores de sonido en SOMA (SOMA_581_MEDIA_AUDIO)

Tres bibliotecas de un solo archivo, copiadas sin modificar. Las usa el reproductor aislado `vplay.elf` (ring 3,
`src/user/vplay/vp_aud.c` y `vp_ogg.c`).

| Archivo | Formato | Licencia | Origen |
|---|---|---|---|
| `minimp3.h`, `minimp3_ex.h` | MP3 | CC0 (`LICENSE.minimp3`) | https://github.com/lieff/minimp3, commit `48e3a085f0e1a99446b34614e1e7f17f09dc2e82` |
| `dr_flac.h` | FLAC | dominio público o MIT-0 (al final del archivo) | https://github.com/mackron/dr_libs, commit `dfbebc36e7a17a0f9511798c1bd77d96f0e74413` |
| `stb_vorbis.c` | Ogg Vorbis | dominio público o MIT (al final del archivo) | https://github.com/nothings/stb, commit `6b5799bae8a1fe3792691ef4b72ae26434c3e799` |
