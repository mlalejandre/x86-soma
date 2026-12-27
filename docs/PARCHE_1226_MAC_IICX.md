# Parche 1226: el primer Mac en color: Macintosh IIcx

<!-- SOMA_1226_MAC_IICX -->

Va encima del 1225. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué hace

SOMA MAC gana un cuarto ordenador, el **Macintosh IIcx** de 1989: 68030 a 16 MHz con coprocesador, 8 MB, sonido y pantalla en color.

- **Color**: de blanco y negro a 256 colores, que se eligen en el Mac (panel de control Monitores). El tamaño de la pantalla, apagado, con el botón **Monitor**: 640 x 480,
  832 x 624 o 1024 x 768.
- **Velocidad**: 16, 32, 64 o 128 MHz.
- **Se apaga solo**: «Apagar» en el menú Especial corta la corriente, como el de verdad.
- Los disquetes, los discos duros y Compartida son los mismos que en los demás.
- Su ROM es la de 256 KB del IIcx (la comparte con el IIx y el SE/30), en la misma carpeta.

**El informe es mucho más útil**, en los cuatro. `abrir somamac informe` guarda en `Mi unidad / SOMA MAC / informe.txt` por dónde iba el programa, las últimas llamadas al
sistema y lo que ha hablado con cada aparato. Con ese archivo se puede buscar un fallo sin tener la ROM delante.

## Cómo está hecho

- `src/apps/mac_ii.c`: la memoria, los dos VIA, el chip de sonido (ASC) y las ranuras. Lo que no está enchufado da un fallo de bus, que es como la ROM lo averigua.
- **La tarjeta de vídeo es nuestra**, en la ranura 9. Un Mac II no trae vídeo: lo pone una tarjeta con su propio controlador en una ROM. La nuestra se hace al encender
  (`declara`), con un controlador pequeño (`tests/asm/mac_ii_1226.s`) que pide lo demás a `mac_ii.c`.
- El controlador de discos es el mismo del Plus. Vive en la ROM de la tarjeta, que se ve igual con 24 y con 32 bits de dirección.
- `mac_rom.c` dice qué ordenador es de la familia II (`ii`).

## Comprobado

- `tests/test_mac_ii_1226.c`, con una ROM propia (`tests/asm/mac_rom_1226.c`) que hace de gestor de ranuras: qué hay enchufado, la suma y las tablas de la tarjeta, su controlador, los colores,
  el aviso de cada cuadro, los discos en 32 bits y en 24 con la MMU, una cuenta con el 68882, el sonido, el ADB y apagarse.
- `tests/prueba_somamac_color_1226.py`, en QEMU: lo mismo en su proceso aislado, y en la captura se ven los colores.
- **Sin probar: la ROM de Apple.** Es la parte con más incógnitas de SOMA MAC hasta ahora: la ROM comprueba muchas cosas al encender.

## Límites

- Hasta 256 colores. Los miles y millones pedirían otra tarjeta.
- Con esta ROM, System 7 va en 24 bits, como en el de verdad.

## Archivos protegidos

No toca ninguno.
