# Parche 1209: SOMA PC, un 386 con 4 MB, y la velocidad a gusto

<!-- SOMA_1209_PC_386 -->

Va encima del 1208. El plan está en [SOMA_PC.md](SOMA_PC.md).

## Qué hace

- Con la máquina apagada se elige cuál se enciende: **8086 con 640 KB** (SOMA PC Classic) o **386 con 4 MB** (SOMA PC VGA). Cada una recuerda su velocidad.
- **La velocidad se cambia con − y +**, también en marcha, en ocho pasos con nombre de ordenador: de un XT a 4,77 MHz a un 486 a 66, y la máxima. Los juegos que corren demasiado se arreglan así.
- El 386 tiene 3 MB de memoria extendida, que DOS ve por la BIOS (INT 15h). Ya se puede entrar en modo protegido desde DOS y volver, también por el camino del 286 (reiniciando el procesador).
- En la Terminal: `abrir somapc modelo 386` y `abrir somapc velocidad 1` a `8`.

## Comprobado

- `tests/test_pc_386_1209.c`, en `make test`: un programa propio que hace lo de un extensor de DOS: llena y comprueba los 3 MB desde modo protegido de 32 bits, atiende el reloj, mueve memoria con la BIOS y vuelve de las dos maneras.
- El mismo programa con FreeDOS, y en SOMA entero con QEMU (`tests/prueba_somapc_386_1209.py`).
- **Sin probar**: `HIMEM.SYS` y `EMM386` de MS-DOS 6.22, los extensores de los juegos (DOS/4GW), ningún juego y el T480s.

## Lo que falta

- Los nombres de velocidad son aproximados: cuentan instrucciones, no ciclos.
- La interrupción periódica del reloj CMOS (IRQ 8).

## Archivos protegidos

No toca ninguno.
