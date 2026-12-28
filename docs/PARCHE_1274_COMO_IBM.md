# Parche 1274: Los PC de los 80, más fieles

<!-- SOMA_1274_COMO_IBM -->

Va encima del 1273. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué cambia

Salió arrancando en el PC Classic y en el 286 dos sistemas de los 80 que hoy son libres: CP/M-86 y MINIX 2. Van cinco arreglos:

- **Los programas que se enganchan al reloj ya no estropean a los demás.** La BIOS de IBM guardaba tres registros antes de avisarles, y muchos los gastaban contando con eso. La de SOMA PC no los guardaba: al que estuviera corriendo le cambiaban los datos, 18 veces por segundo. En CP/M-86 se veía como un 6 que se escribía solo cada segundo. En un juego podía ser cualquier cosa.
- **Lo mismo con los que se enganchan al teclado y a la alarma del reloj.**
- **Disquetes de arranque de los primeros años.** No llevan la firma que se puso después, y SOMA PC decía que no eran de arranque. Ahora vale cualquiera que no esté vacío.
- **El 286 se reconoce como 286.** Los programas lo distinguen de un 386 por un detalle de una instrucción (`SIDT`). MINIX lo tomaba por un 486 y se colgaba.
- La tabla de datos del monitor (INT 1Dh), que algunos programas antiguos leen.

## Cómo está hecho

- `RELOJ`, `TECL`, la IRQ 8, `CRTC` y `arranca` (`src/apps/pc_bios.c`).
- SGDT y SIDT (`src/apps/pc_cpu_op.inc`).

## Comprobado

- `test_pc_como_ibm_1274`, en los seis PC. Sin los arreglos falla.
- CP/M-86 1.1, con el disquete de 320 KB de 1983 y con el de 1,44 MB.
- MINIX 2.0.4 en el 286 (modo protegido de 16 bits), el 386 y el Pentium MMX: arranca, monta sus discos y se usa. En el 8086, la edición para XT (2.0.2). La 2.0.4 se para en el 8086 por un fallo suyo: no pone sus interrupciones en modo real.
- FreeDOS en los seis PC y FreeGEOS siguen bien.

## Archivos protegidos

No toca ninguno.
