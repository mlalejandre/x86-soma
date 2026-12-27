# Parche 1217: SOMA PC, un 286 y un Pentium MMX

<!-- SOMA_1217_PC_286_MMX -->

Va encima del 1216. El plan está en [SOMA_PC.md](SOMA_PC.md).

Los pidió el autor el 27-12, tras instalar MS-DOS 6.22 y ver que va en todas las máquinas.

## Qué hace

- Dos ordenadores más: **286 a 12 MHz con 2 MB** (Sound Blaster 2.0) y **Pentium MMX a 200 MHz con 64 MB** (SVGA de 4 MB, Sound Blaster 16). En la Terminal: `abrir somapc modelo 286` y `mmx`.
- La última velocidad es ahora «Pentium a 200 MHz», y la del 486 a 33 pasa a ser la de uno a 50.

## Cómo está hecho

- El 286: direcciones de 24 bits, los cuatro bits de arriba de las banderas a cero en modo real (así se le reconoce), los descriptores del 386 no valen y `LOADALL` (0F 05), el truco de HIMEM y RAMDRIVE para llegar a la memoria extendida.
- MMX: `src/apps/pc_cpu_mmx.inc`, las 57 instrucciones sobre los registros del coprocesador, con enteros. CPUID dice familia 5, modelo 4.
- El contador de ciclos va a la frecuencia de cada procesador (`khz` del perfil).

## Comprobado

- `tools/pc_prueba_mmx.c`: 20 millones de instrucciones MMX al azar, iguales que en un procesador Intel de verdad.
- `tests/test_pc_mmx_1217.c`, en `make test`: un programa para 286 (reconocerlo, LOADALL, modo protegido y vuelta reiniciando el procesador) y, en el Pentium MMX, el programa del Pentium y 400.000 cuentas MMX.
- El 386 sigue igual: las mismas 1.758.557 capturas de uno real y test386 entero.

## Lo que falta

- Para el 286 no hay capturas de uno de verdad con que comparar, como sí las hay del 386.
- **Sin probar**: programas comerciales que pidan MMX, y si el T480s llega a 200 MHz.

## Archivos protegidos

No toca ninguno.
