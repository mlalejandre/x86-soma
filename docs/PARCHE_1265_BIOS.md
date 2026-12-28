# Parche 1265: Lo que le faltaba a la BIOS de SOMA PC

<!-- SOMA_1265_BIOS -->

Va encima del 1264. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

Dos cosas que han salido probando unos veinte programas libres del CD de FreeDOS 1.4.

## El joystick que no hay

Un programa pregunta a la BIOS por el joystick (INT 15h, 84h). SOMA PC contestaba «no conozco esa orden» y dejaba los registros como estaban, así que algún juego lo daba por puesto y se quedaba calibrándolo sin fin, con la pantalla lisa. Ahora contesta lo que contesta un PC sin joystick: los ejes a cero y los botones sin apretar.

## Los programas que avisan de que están parados

Los escritorios y muchos programas de los 90 avisan cuando no tienen nada que hacer (INT 2Fh, 1680h, o INT 28h). Desde el [1264](PARCHE_1264_SIESTA.md) se deja descansar al equipo cuando el programa solo pregunta por una tecla, pero GEM usa además interrupciones propias y no se le reconocía: parado, ocupaba un tercio de un núcleo. Ahora se le hace caso y ocupa un 1 %.

## Cómo está hecho

- `int15` y `pregunta`, en `src/apps/pc_bios.c`.

## Comprobado

- `test_pc_bios_1265`.
- Arrancan y responden en el 486, el Pentium o el Pentium MMX (no se ha jugado ninguno entero): OpenGEM 6, SEAL 2, KolibriOS, Freedoom, Liquid War, Kraptor, Dungeons of Noudar, Vertigo, The Mistral Report, Wing, Mirror Magic, IVAN, Tetris Queen, FancyMiner, NGE Nibbles, Block Drop, EV4DE, Zmiy, DOS Navigator, Doszip y MPlayer (con las notas en su sitio: 440 y 660 Hz).
- KolibriOS no ve el disco duro ni el CD: solo los busca por el bus PCI, y la placa de SOMA PC aún no los anuncia ahí.

## Archivos protegidos

No toca ninguno.
