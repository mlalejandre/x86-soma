# Parche 1214: la SVGA de SOMA PC, con VESA 2.0

<!-- SOMA_1214_PC_SVGA -->

Va encima del 1213. El plan está en [SOMA_PC.md](SOMA_PC.md).

## Qué hace

- El 386, el 486 y el Pentium tienen **tarjeta SVGA**, con 1, 2 y 4 MB de memoria de vídeo: de 320x200 a **1280x1024**, con 16, 256, 32.768, 65.536 o 16 millones de colores.
- La usan los programas y juegos de DOS que piden VESA. Tienen lo de VBE 1.2 y 2.0: la ventana de 64 KB, la memoria entera seguida, páginas que cambian en el retrazo, líneas más anchas que la pantalla, paleta de 8 bits y las rutinas para modo protegido.
- La BIOS también escribe letras en esos modos.
- El 8086 sigue con su VGA de 256 KB.

## Cómo está hecho

- `src/apps/pc_svga.c`: la tarjeta (puertos 1CEh y 1CFh, con la numeración de los controladores «Bochs VBE», para que valgan los que ya existen) y la BIOS VESA (INT 10h, AH = 4Fh).
- La memoria de vídeo va detrás de la RAM que recibe la máquina, y es la misma de la VGA. Se ve entera desde E0000000h.
- La imagen compartida con la ventana pasa de 800x600 a 1280x1024 (`PC_VERSION` 5).

## Comprobado

- `tools/pc_prueba_vga.py svga`: 15 modos de 8 a 32 bits iguales punto por punto a los de QEMU. Los de 16 colores no se han podido comparar, porque QEMU los enseña en negro: se comprueban con la cuenta de cada punto.
- `tests/test_pc_svga_1214.c`, en `make test`: ocho modos punto por punto, las funciones VESA una a una y las rutinas de 32 bits llamadas desde modo protegido.
- En SOMA entero con QEMU (`tests/prueba_somapc_svga_1214.py`): un programa de DOS en 800x600 con 65.536 colores.

## Lo que falta

- No es una S3, ni una Cirrus, ni una Tseng: los programas que hablan con una tarjeta concreta sin pasar por VESA no la encuentran. Tampoco hay aceleración.
- Los modos de texto de 132 columnas, y el ratón de la INT 33h dibujado en modos VESA (los programas lo dibujan ellos).
- **Sin probar**: juegos comerciales y el T480s.

## Archivos protegidos

No toca ninguno.
