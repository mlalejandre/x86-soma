# Parche 1220: los puertos de los discos y el ratón PS/2 de SOMA PC, el camino de Windows

<!-- SOMA_1220_PC_IDE -->

Va encima del 1219. El plan está en [SOMA_PC.md](SOMA_PC.md).

Hasta aquí los discos de SOMA PC iban solo por la BIOS, que es lo que usa DOS. Windows 95, Linux u OS/2 hablan con las controladoras directamente, y Windows 3.1 necesita un ratón de verdad: su controlador no usa el de DOS.

## Qué hace

- **Dos canales IDE** (del 286 en adelante): el disco duro en 1F0h con la IRQ 14 y el lector de CD, como unidad ATAPI, en 170h con la IRQ 15.
- **Controladora de disquetes** (3F0h, IRQ 6 y DMA 2): leer, grabar, dar formato, buscar pista y el aviso de disquete cambiado.
- **Ratón PS/2**: por el 8042 con la IRQ 12 y por la BIOS (INT 15h, AH=C2h), que es como lo encuentran Windows 3.1 y los controladores de DOS. El puntero de dentro sigue al de SOMA; si se separan, se juntan al tocar un borde de la pantalla.
- `abrir somapc informe` dice también qué están haciendo los discos y el ratón. Es lo que hay que mandar si Windows se queda parado.

La BIOS sigue por su camino, más rápido: DOS y sus juegos no notan nada.

## Cómo está hecho

- `src/apps/pc_ide.[ch]`: IDE, ATAPI y disquetes. Escrito a partir de ATA-2, SFF-8020i, MMC y la hoja del 82077AA.
- El ratón PS/2, en `src/apps/pc_raton.c`. Manda pasos de 5 puntos como mucho, por debajo del umbral a partir del cual Windows acelera el puntero.
- El temporizador admite la lectura de estado del 8254, y la memoria de la BIOS y la CMOS dicen que hay disco duro y ratón.

## Comprobado

- `tools/pc_prueba_ide.py` hace la misma lista de escrituras y lecturas en QEMU y en SOMA PC (`tests/asm/pc_ide_1220.asm`): 6498 respuestas, 6449 iguales, 49 distintas a sabiendas (el motivo de cada una está en el programa) y ninguna mal.
- El mismo programa de prueba, corriendo dentro de SOMA PC entero (con sus interrupciones y los discos pedidos a la ventana) como 386, 486 y Pentium MMX: lo mismo.
- `tests/test_pc_ide_1220.c`, en `make test`: esa lista, con lo de fuera contestando al momento y tardando; el ratón por el 8042 y por la BIOS, con las respuestas de SeaBIOS; y dos millones de accesos al azar.
- **Sin probar**: Windows 3.1 y Windows 95. No tengo copia y no se pueden descargar: la primera prueba será la del autor.

## Archivos protegidos

No toca ninguno.
