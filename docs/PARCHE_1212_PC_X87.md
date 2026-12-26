# Parche 1212: el coprocesador matemático de SOMA PC

<!-- SOMA_1212_PC_X87 -->

Va encima del 1211. El plan está en [SOMA_PC.md](SOMA_PC.md).

## Qué hace

- El 386 de SOMA PC tiene **coprocesador** (un 387), y con él lo tendrán el 486 y el Pentium. Lo usan los programas de dibujo y de cálculo, muchos juegos en 3D de mediados de los 90 y casi todo lo compilado para 486.
- Está entero: los ocho registros de 80 bits, las tres precisiones, los cuatro redondeos, los números BCD, senos, tangentes, logaritmos y potencias, y sus errores.
- Los programas lo encuentran como entonces: por la BIOS (INT 11h), por la CMOS o probando.
- El 8086 (SOMA PC Classic) sigue sin él, como casi todos.

## Cómo está hecho

- `src/apps/pc_fpu.[ch]`: las cuentas, solo con enteros. Las trascendentes van con números de 128 bits y tablas (`pc_fpu_tab.h`).
- `src/apps/pc_cpu_fpu.inc`: las instrucciones D8 a DF y WAIT, la pila y el estado (`FSAVE`, `FSTENV`, en sus cuatro formatos).
- Un error sin tapar llega por la IRQ 13, que la BIOS convierte en INT 2, como en el AT; con el bit NE de CR0 (486), por la excepción 16.

## Comprobado

- **Contra el x87 de un procesador Intel de verdad**, con casos al azar y los raros (ceros, infinitos, NaN, desnormales), todas las precisiones, redondeos y máscaras:
  - `tools/pc_prueba_x87.c`: 162 millones de cuentas. Las básicas, iguales bit a bit y con las mismas banderas; las trascendentes, a una unidad del último bit como mucho.
  - `tools/pc_prueba_x87i.c`: 80 millones de instrucciones enteras, comparando la pila, el estado y la memoria. Ninguna distinta.
- `tests/test_pc_x87_1212.c`, en `make test`: un programa de DOS que lo busca, calcula pi, guarda y recupera el estado y atiende un error; y 300.000 cuentas que tienen que salir iguales en cualquier equipo.
- El resto del procesador sigue igual: las mismas 1.758.557 capturas de un 386 real, test386 entero y la misma velocidad.

## Lo que falta

- `FCMOV` y `FCOMI` (son del Pentium Pro).
- **Sin probar**: ningún programa comercial, ni el T480s.

## Archivos protegidos

No toca ninguno.
