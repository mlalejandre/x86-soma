# Parche 1248: el procesador 68040, para los Mac de 1993 a 1995

<!-- SOMA_1248_MAC_040 -->

Va encima del 1247. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué hace

SOMA MAC sabe ya imitar el **68040** y el **68LC040**, el que no lleva coma flotante. Los ordenadores que lo usan van en el parche siguiente; con este solo no se nota nada.

- Su MMU, que no se parece a la del 68030: tres niveles fijos, páginas de 4 u 8 KB, cuatro registros transparentes, PTEST y PFLUSH.
- Las instrucciones nuevas: MOVE16, las de la memoria rápida (CINV y CPUSH) y las de coma flotante que redondean a simple o a doble (FSADD, FDMUL y compañía).
- Sus fallos de acceso, con el marco de 60 bytes, y el aviso de «no hay coma flotante» del 68LC040, que es el que esperan los programas que la hacen por su cuenta.

## Cómo está hecho

`src/apps/mac_cpu_040.inc`, junto al 68030 de siempre, que no cambia. Las funciones matemáticas que el 68040 de verdad deja a un programa (senos, logaritmos) aquí las hace directamente: a los programas les da lo mismo.

## Comprobado

- 60.000 instrucciones al azar contra `qemu-m68k`, todas iguales (`MODELO=40 python3 tools/mac_prueba_cpu.py`), salvo las que QEMU ya hacía distinto con el 68030.
- La MMU contra `qemu-system-m68k`: 24.000 casos con tablas al azar, iguales (`tools/mac_prueba_mmu.py`). Es el mismo programa corriendo en los dos.
- `tests/test_mac_cpu_1225.c` se hace ahora dos veces en `make test`: con el 68030 y, como `test_mac_cpu_1248`, con el 68040.

## Archivos protegidos

No toca ninguno.
