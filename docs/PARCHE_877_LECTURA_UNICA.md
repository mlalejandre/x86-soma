# Parche 877 — Una sola lectura de lo que escribe el proceso aislado

<!-- SOMA_877_LECTURA_UNICA -->

Revisión de los sitios donde el núcleo lee memoria compartida con un proceso de ring 3 (emuladores, IA, navegador, túneles TLS y
SSH, vídeo, servicios aislados). Desde el 867 y el 871 esos procesos tienen hilos en otros núcleos que escriben **mientras** el
núcleo lee, así que un valor que se comprueba y luego se vuelve a leer puede cambiar entre las dos lecturas ("doble lectura").

## Lo que se ha arreglado

- **Emuladores** (`md_app.c`, dos sitios): el tamaño de la partida guardada se acotaba así:
  `g_r_est_tam = ctl->estado_tam > EMU_EST_MAX ? EMU_EST_MAX : ctl->estado_tam`. Si el proceso cambiaba el valor entre la
  comprobación y la segunda lectura, el tope no servía. Ahora se lee una vez en una variable local y se acota la copia. (El daño
  era limitado: después `estado_guarda_en` vuelve a comprobar cada trozo contra el tamaño del búfer, pero el tope debe valer.)
- **IA** (`ia_sys.c`): el código de error de una orden (`cmd_res`) se leía dos veces; ahora una.

## Lo revisado que ya estaba bien

- `sandbox.c`: copia la respuesta entera al núcleo (`region_read`) y valida la copia.
- `web_r3.c`: copia la cabecera de estado, los metadatos del cuadro y las capas a búferes del núcleo y acota las copias.
- `vplay_sys.c`, `tun_tls.c`, `ssh_tun.c`: leen los índices de los anillos una vez, comprueban que lo pendiente no pasa del
  tamaño del anillo y trabajan con las copias.
- Las llamadas al sistema copian sus argumentos con `copy_from_user` antes de validarlos.

## Pruebas

- `tests/prueba_ia_329.py`: 14 de 14. `tests/prueba_nucleos_862.py`: bien.
- `make ci-nucleo`, `github_check.py` y `make test-rapido`.
