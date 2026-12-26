# Parche 1213: SOMA PC, un 486 con 16 MB y un Pentium con 32 MB

<!-- SOMA_1213_PC_PENTIUM -->

Va encima del 1212. El plan está en [SOMA_PC.md](SOMA_PC.md).

## Qué hace

- Con la máquina apagada se elige entre las cuatro: **8086 con 640 KB, 386 con 4 MB, 486 con 16 MB y Pentium con 32 MB**. En una ventana estrecha hay un solo botón, y cada clic pasa a la siguiente. En la Terminal: `abrir somapc modelo classic`, `386`, `486` o `pentium`.
- Hay dos velocidades más, **Pentium a 75 y a 133 MHz** (diez en total: `abrir somapc velocidad 1` a `10`).
- **Si el equipo no da para la velocidad elegida, SOMA PC la baja lo justo**, para que el reloj y la música vayan bien, y la sube cuando puede. `abrir somapc estado` dice a cuánto va.
- Los juegos de la lista también pueden usar el 486 y el Pentium.

## Cómo está hecho

- Procesador: CPUID, RDTSC, RDMSR y WRMSR, CMPXCHG8B, CR4, INVLPG de una página, los registros de prueba del 386 y el 486, y las banderas AC e ID, que es como los programas distinguen un 386 de un 486. CPUID solo dice lo que hay.
- El contador del Pentium va a 133 MHz según la hora de la máquina, porque los programas lo miden contra el reloj.
- Reloj CMOS con sus tres avisos por la IRQ 8 (periódico, de cada segundo y alarma), hora en BCD o binario y de 12 o 24 horas. En la BIOS: INT 15h 83h, INT 1Ah 6 y 7, y el mapa de memoria E820h.

## Comprobado

- `tools/pc_prueba_486.c`: 10 millones de CMPXCHG, XADD, BSWAP y CMPXCHG8B al azar, iguales que en un procesador de verdad, con sus banderas.
- `tests/test_pc_586_1213.c`, en `make test`: el mismo programa de DOS en las tres máquinas: qué procesador es, su memoria, el reloj CMOS, la excepción 16 y, en el Pentium, sus 133 MHz.
- Con FreeDOS y en SOMA entero con QEMU (`tests/prueba_somapc_586_1213.py`), con capturas.

## Lo que falta

- La excepción de alineación (AC) del 486, los puntos de parada por hardware (DR0 a DR3), el V86 mejorado (VME) y MMX. CPUID no anuncia ninguno.
- SVGA y Sound Blaster 16: por ahora el 486 y el Pentium llevan la VGA y la Sound Blaster 2.0.
- **Sin probar**: MS-DOS 6.22, juegos comerciales y el T480s. El ajuste de velocidad se ha probado solo en QEMU.

## Archivos protegidos

No toca ninguno.
